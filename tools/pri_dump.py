#!/usr/bin/env python3
"""Minimal reader for Windows PRI (mrm_pri2) resource index files.

Layout follows chausner/PriTools (tools/PriTools/PriFormat). Outputs every
resource map item with its candidate values and qualifiers.
"""
import json
import struct
import sys

QUALIFIER_TYPES = ["Language", "Contrast", "Scale", "HomeRegion", "TargetSize",
                   "LayoutDirection", "Theme", "AlternateForm", "DXFeatureLevel",
                   "Configuration", "DeviceFamily", "Custom"]
VALUE_TYPES = ["String", "Path", "EmbeddedData", "AsciiString", "Utf8String",
               "AsciiPath", "Utf8Path"]


class R:
    def __init__(self, data, pos=0, end=None):
        self.d = data
        self.p = pos
        self.end = len(data) if end is None else end

    def u8(self):
        v = self.d[self.p]
        self.p += 1
        return v

    def u16(self):
        v = struct.unpack_from("<H", self.d, self.p)[0]
        self.p += 2
        return v

    def u32(self):
        v = struct.unpack_from("<I", self.d, self.p)[0]
        self.p += 4
        return v

    def raw(self, n):
        v = self.d[self.p:self.p + n]
        if len(v) != n:
            raise ValueError("short read")
        self.p += n
        return v

    def expect(self, fmt, val):
        v = struct.unpack_from(fmt, self.d, self.p)[0]
        self.p += struct.calcsize(fmt)
        if v != val:
            raise ValueError("expected %r got %r at %d" % (val, v, self.p))
        return v

    def seek(self, p):
        self.p = p

    def cstr(self, enc):
        out = bytearray()
        while True:
            if enc == "utf-16-le":
                c = self.d[self.p:self.p + 2]
                self.p += 2
                if c == b"\x00\x00" or len(c) < 2:
                    break
                out += c
            else:
                c = self.d[self.p:self.p + 1]
                self.p += 1
                if c == b"\x00" or not c:
                    break
                out += c
        return out.decode(enc, errors="replace")

    def fixed_cstr(self, enc, nbytes):
        v = self.raw(nbytes).decode(enc, errors="replace")
        i = v.find("\0")
        return v if i < 0 else v[:i]


def align(v, a):
    return (v + a - 1) // a * a


def parse_header(data):
    magic = data[:8].decode("ascii")
    if magic not in ("mrm_pri0", "mrm_pri1", "mrm_pri2", "mrm_pri3", "mrm_prif"):
        raise ValueError("not a PRI file: %r" % magic)
    r = R(data, 8)
    r.u16(); r.u16()
    total = r.u32()
    toc_off = r.u32()
    sec_start = r.u32()
    nsec = r.u16()
    r.u16()
    r.u32()
    toc = []
    r.seek(toc_off)
    for _ in range(nsec):
        ident = r.raw(16).decode("ascii", errors="replace")
        flags = r.u16(); sflags = r.u16(); qual = r.u32(); off = r.u32(); length = r.u32()
        toc.append(dict(ident=ident, flags=flags, sflags=sflags, qual=qual, off=off, length=length))
    return dict(magic=magic, total=total, toc=toc, sec_start=sec_start)


class Section:
    def __init__(self, data, entry, sec_start):
        r = R(data, sec_start + entry["off"])
        self.ident = r.raw(16).decode("ascii", errors="replace")
        self.qual = r.u32(); self.flags = r.u16(); self.sflags = r.u16()
        self.length = r.u32(); r.u32()
        self.content_start = r.p
        self.content_end = self.content_start + self.length - 24 - 8
        self.r = R(data, self.content_start, self.content_end)
        self.entry = entry


class PriFile:
    def __init__(self, data):
        self.data = data
        self.hdr = parse_header(data)
        self.sections = [Section(data, e, self.hdr["sec_start"]) for e in self.hdr["toc"]]
        self.parsed = {}
        for kind in ("descriptor", "dataitem", "schema", "decision", "resmap"):
            for i, s in enumerate(self.sections):
                if i in self.parsed:
                    continue
                try:
                    self.parse_section(i, kind)
                except Exception:
                    pass

    def parse_section(self, i, kind):
        s = self.sections[i]
        ident = s.ident
        if kind == "descriptor" and ident == "[mrm_pridescex]\0":
            self.parsed[i] = self._descriptor(s)
        elif kind == "dataitem" and ident == "[mrm_dataitem] \0":
            self.parsed[i] = self._dataitem(s)
        elif kind == "schema" and ident in ("[mrm_hschema]  \0", "[mrm_hschemaex] "):
            self.parsed[i] = self._schema(s, ident == "[mrm_hschemaex] ")
        elif kind == "decision" and ident == "[mrm_decn_info]\0":
            self.parsed[i] = self._decision(s)
        elif kind == "resmap" and ident in ("[mrm_res_map__]\0", "[mrm_res_map2_]\0"):
            out = self._resmap(s, ident == "[mrm_res_map2_]\0")
            if out is not None:
                self.parsed[i] = out
        else:
            return False
        return True

    def _descriptor(self, s):
        r = s.r
        r.u16(); r.u16(); r.u16()
        schemas = r.u16(); decisions = r.u16(); resmaps = r.u16(); primary = r.u16()
        reffiles = r.u16(); dataitems = r.u16(); r.u16()
        read = lambda n: [r.u16() for _ in range(n)]
        return dict(primary=None if primary == 0xFFFF else primary,
                    schemas=read(schemas), decisions=read(decisions),
                    resmaps=read(resmaps), reffiles=read(reffiles),
                    dataitems=read(dataitems))

    def _dataitem(self, s):
        r = s.r
        r.u32(); ns = r.u16(); nb = r.u16(); total = r.u32()
        start = r.p + ns * 4 + nb * 8
        items = []
        for _ in range(ns):
            off = r.u16(); ln = r.u16()
            items.append((start + off, ln))
        for _ in range(nb):
            off = r.u32(); ln = r.u32()
            items.append((start + off, ln))
        return dict(items=items, num_strings=ns, num_blobs=nb)

    def _schema(self, s, extended):
        r = s.r
        if s.content_end <= s.content_start:
            return dict(scopes=[], items=[])
        r.u16()
        uname_len = r.u16(); name_len = r.u16(); r.u16()
        ext_names = False
        if extended:
            tag = r.raw(16).decode("ascii", errors="replace")
            ext_names = tag.startswith("[def_hnamesx]")
        major = r.u16(); minor = r.u16(); r.u32(); checksum = r.u32()
        num_scopes = r.u32(); num_items = r.u32()
        uname = r.fixed_cstr("utf-16-le", uname_len * 2)
        name = r.fixed_cstr("utf-16-le", name_len * 2)
        r.u16()
        hnames_off = r.p
        max_len = r.u16(); r.u16(); r.u32(); r.u32(); r.u32()
        ulen = r.u32(); total_hlen = r.u32()
        alen = r.u32() if ext_names else 0
        infos = []
        for _ in range(num_scopes + num_items):
            parent = r.u16(); full_len = r.u16(); r.u16(); r.u8(); flags = r.u8()
            name_off = r.u16() | ((flags & 0xF) << 16)
            index = r.u16()
            infos.append(dict(parent=parent, full_len=full_len, flags=flags,
                              name_off=name_off, index=index))
        ex = []
        for _ in range(num_scopes):
            ex.append(dict(scope_index=r.u16(), child_count=r.u16(), first_child=r.u16(), pad=r.u16()))
        idx_prop = [r.u16() for _ in range(num_items)]
        unicode_off = r.p
        ascii_off = unicode_off + ulen * 2
        nodes = []
        for info in infos:
            is_scope = (info["flags"] & 0x10) != 0
            in_ascii = (info["flags"] & 0x20) != 0
            if info["full_len"] == 0:
                nm = ""
            else:
                pos = (ascii_off + info["name_off"]) if in_ascii else (unicode_off + info["name_off"] * 2)
                rr = R(self.data, pos)
                nm = rr.cstr("ascii" if in_ascii else "utf-16-le")
            nodes.append(dict(name=nm, is_scope=is_scope, parent_node=info["parent"],
                              index=info["index"]))
        for n in nodes:
            pn = n["parent_node"]
            n["parent_node"] = pn if (pn != 0xFFFF and pn < len(nodes)) else -1
        # keyed lookups (scope indices and item indices are separate namespaces)
        scopes_by_index = {n["index"]: n for n in nodes if n["is_scope"]}
        items_by_index = {n["index"]: n for n in nodes if not n["is_scope"]}

        def full(n):
            parts = []
            cur = n
            seen = set()
            while cur is not None and id(cur) not in seen:
                seen.add(id(cur))
                if cur["name"]:
                    parts.append(cur["name"])
                pn = cur["parent_node"]
                cur = nodes[pn] if 0 <= pn < len(nodes) else None
            return "\\".join(reversed(parts))

        for n in nodes:
            n["full"] = full(n)
        scopes = list(scopes_by_index.values())
        items = list(items_by_index.values())
        return dict(unique_name=uname, name=name, scopes=scopes, items=items,
                    item_by_index=items_by_index, scope_by_index=scopes_by_index)

    def _decision(self, s):
        r = s.r
        nd = r.u16(); nq = r.u16(); nqs = r.u16(); ndec = r.u16(); nidx = r.u16(); total = r.u16()
        d_infos = [(r.u16(), r.u16()) for _ in range(ndec)]
        qs_infos = [(r.u16(), r.u16()) for _ in range(nqs)]
        q_infos = [(r.u16(), r.u16(), r.u16(), r.u16()) for _ in range(nq)]
        dq_infos = []
        for _ in range(nd):
            dq_infos.append((r.u16(), r.u16(), r.u16(), r.u16(), r.u32()))
        index_table = [r.u16() for _ in range(nidx)]
        data_start = r.p
        qualifiers = []
        for i in range(nq):
            qidx, prio, fb, _ = q_infos[i]
            attr, qtype, cond, vtype, operand = dq_infos[qidx]
            rr = R(self.data, data_start + operand * 2)
            val = rr.cstr("utf-16-le")
            qualifiers.append(dict(type=QUALIFIER_TYPES[qtype] if qtype < len(QUALIFIER_TYPES) else str(qtype),
                                   value=val, priority=prio))
        qsets = []
        for i in range(nqs):
            first, n = qs_infos[i]
            qsets.append([qualifiers[index_table[first + j]] for j in range(n)])
        decisions = []
        for i in range(ndec):
            first, n = d_infos[i]
            decisions.append([qsets[index_table[first + j]] for j in range(n)])
        return dict(decisions=decisions, qualifiers=qualifiers)

    def _resmap(self, s, v2):
        r = s.r
        r.u16(); r.u16()
        schema_sec = r.u16(); href_len = r.u16(); dec_sec = r.u16()
        vtt_size = r.u16(); itig_count = r.u16(); iig_count = r.u16()
        ii_count = r.u32(); cand_count = r.u32(); data_len = r.u32(); large_len = r.u32()
        dec = self.parsed.get(dec_sec)
        if dec is None:
            for i, sec2 in enumerate(self.sections):
                if sec2.ident == "[mrm_decn_info]\0" and i == dec_sec:
                    dec = self._decision(sec2)
                    self.parsed[i] = dec
        if dec is None:
            return None
        env = r.raw(0)
        schema_ref = r.raw(href_len)
        vtt = []
        for _ in range(vtt_size):
            r.u32(); vtt.append(r.u32())
        itigs = [(r.u16(), r.u16()) for _ in range(itig_count)]
        iigs = [(r.u16(), r.u16()) for _ in range(iig_count)]
        iis = [(r.u16(), r.u16()) for _ in range(ii_count)]
        r.raw(large_len)
        cands = []
        for _ in range(cand_count):
            t = r.u8()
            if t == 1:
                vtype = vtt[r.u8()]
                src = r.u16(); loc = r.u16(); sec = r.u16()
                cands.append(dict(t=1, vtype=vtype, src=src, loc=loc, sec=sec))
            elif t == 0:
                vtype = vtt[r.u8()]
                ln = r.u16(); off = r.u32()
                cands.append(dict(t=0, vtype=vtype, len=ln, off=off))
            else:
                raise ValueError("bad candidate type")
        string_data_start = r.p
        out = {}
        for itig in itigs:
            first_item, gidx = itig
            if gidx < len(iigs):
                gsize, first_ii = iigs[gidx]
            else:
                gsize, first_ii = 1, gidx - len(iigs)
            for k in range(gsize):
                ii = iis[first_ii + k]
                decision = dec["decisions"][ii[0]]
                item_index = first_item + k
                cl = []
                for i, qs in enumerate(decision):
                    ci = cands[ii[1] + i]
                    qt = vtt[ci["vtype"]] if ci["vtype"] < len(vtt) else ci["vtype"]
                    qvals = {q["type"]: q["value"] for q in qs}
                    if ci["t"] == 1:
                        val = dict(data_item=ci["loc"], data_section=ci["sec"])
                    else:
                        abspos = s.content_start + string_data_start + ci["off"]
                        val = dict(inline=(abspos, ci["len"]))
                    cl.append(dict(qualifiers=qvals, qtype=qt, value=val))
                out[item_index] = dict(schema=schema_sec, decision=ii[0], candidates=cl)
        return dict(schema=schema_sec, decision=dec_sec, items=out)

    def dump_resources(self):
        desc = None
        for i, p in self.parsed.items():
            if isinstance(p, dict) and "primary" in p:
                desc = p
                break
        if desc is None:
            raise ValueError("no descriptor")
        # primary resource map
        rm = self.parsed.get(desc["primary"])
        if rm is None:
            for idx in desc["resmaps"]:
                if idx in self.parsed:
                    rm = self.parsed[idx]
                    break
        schema = self.parsed.get(rm["schema"])
        result = []
        for item_index, entry in sorted(rm["items"].items()):
            it = schema["item_by_index"].get(item_index)
            name = it["full"] if it else "<item %d>" % item_index
            cl = []
            for c in entry["candidates"]:
                v = c["value"]
                text = None
                raw = None
                if "data_item" in v:
                    ds = self.parsed.get(v["data_section"])
                    if ds is not None and v["data_item"] < len(ds["items"]):
                        pos, ln = ds["items"][v["data_item"]]
                        raw = self.data[pos:pos + ln]
                else:
                    pos, ln = v["inline"]
                    raw = self.data[pos:pos + ln]
                if raw is not None:
                    vt = c["qtype"]
                    if vt in (0, 1):
                        text = raw.decode("utf-16-le", errors="replace").rstrip("\0")
                    elif vt in (3, 5):
                        text = raw.decode("ascii", errors="replace").rstrip("\0")
                    elif vt in (4, 6):
                        text = raw.decode("utf-8", errors="replace").rstrip("\0")
                    else:
                        text = "<blob %d bytes>" % len(raw)
                cl.append(dict(qualifiers=c["qualifiers"], type=VALUE_TYPES[c["qtype"]] if c["qtype"] < 7 else str(c["qtype"]), value=text))
            result.append(dict(name=name, candidates=cl))
        return result


def main():
    if len(sys.argv) < 3:
        print("usage: pri_dump.py <resources.pri> <out.json>", file=sys.stderr)
        return 2
    data = open(sys.argv[1], "rb").read()
    pri = PriFile(data)
    res = pri.dump_resources()
    with open(sys.argv[2], "w", encoding="utf-8") as f:
        json.dump(res, f, ensure_ascii=False, indent=1)
    print("sections:", len(pri.sections), "parsed:", len(pri.parsed), "items:", len(res))
    return 0


if __name__ == "__main__":
    sys.exit(main())
