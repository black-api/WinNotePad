# Extraction and provenance

Source artifact: `Microsoft.WindowsNotepad_11.2609.11.0_neutral_~_8wekyb3d8bbwe.Msixbundle`
(Identity `Microsoft.WindowsNotepad`, version `11.2609.11.0`, x64 package).

Extracted with `unzip` into `extracted/bundle`, `extracted/x64` and
`extracted/lang-de`. The neutral x64 package contains the English resources
(`extracted/x64/resources.pri`, 80,640 bytes); there is no `en-us` language
pack in the bundle. German is in `extracted/lang-de/resources.pri` and was used
to validate that the PRI reader handles language candidates.

## Strings

`tools/pri_dump.py` is a Python reader for the PRI format (descriptor,
hierarchical schema, decision info, resource map, data items). It produced
`extracted/parsed/neutral_pri.json` (594 resources) and
`extracted/parsed/notepad_en.json` (496 `Notepad\*` string resources).

`data/notepad_en.json` is that EN-US table plus the 12 `Resources\*` values
(app description, display name, file-type descriptions, shell verbs), embedded
in the executable. Every label in the UI is read with `Str::get("key")`; no menu
label or dialog title is typed twice. Examples:

| UI element | Key | EN-US value |
|---|---|---|
| File menu | `MenuFile` | `File` |
| Edit menu | `MenuEdit` | `Edit` |
| View menu | `MenuView` | `View` |
| New tab | `MenuItemFileNewTab` | `New tab` |
| Save as | `MenuItemFileSaveAs` | `Save as` |
| Recent | `MenuItemFileRecent` | `Recent` |
| Word wrap | `MenuItemFormatWordWrap` | `Word wrap` |
| Status bar | `MenuItemViewStatusBar` | `Status bar` |
| Find | `MenuItemEditFind` | `Find` |
| Replace | `MenuItemEditReplace` | `Replace` |
| Go to | `MenuItemEditGoTo` | `Go to` |
| Settings | `SettingHeader` | `Settings` |
| App theme | `SettingThemeHeader` | `App theme` |
| Font sample | `SettingFontSampleText` | `The sound of ocean waves calms my soul.` |
| Unsaved prompt | `SaveChangesPrompt` | `Do you want to save changes to %1?` |
| Status line/col | `StatusBarLineColumn` | ` Ln %d, Col %d` |
| CRLF label | `StatusBarLineEndingsCRLF` | ` Windows (CRLF)` |
| UTF-8 label | `FileTypeUTF8` | `UTF-8` |
| Zoom in shortcut | `ZoomInShortcutKey` | `Ctrl+Plus` |
| Zoom out shortcut | `ZoomOutShortcutKey` | `Ctrl+Minus` |

The full 496-key Notepad table plus the 12 `Resources\*` values is in
`data/notepad_en.json`.

## Window chrome and actions

`AppxManifest.xml` provides:

- Executable `Notepad\Notepad.exe`, entry point `Windows.FullTrustApplication`
- Protocol `ms-notepad`
- File associations for `.inf`, `.ini`, `.ps1`, `.psd1`, `.psm1`, `.scp`,
  `.log`, `.wtx`, `.txt`, `*`
- Verbs Edit / Print / PrintTo for the printable associations
- Explorer context menu verb `OpenInNotepad`
- Shell new file `Assets\NewTextDocument.txt`
- App identity `Microsoft.WindowsNotepad`, version `11.2609.11.0`

`NotepadXamlUI.dll` and the compiled XAML files contain the action keys used by
the Windows app. The keys relevant to this rebuild are:

`MenuItemFileNewTab`, `MenuItemFileNewWindow`, `MenuItemFileOpen`,
`MenuItemFileSave`, `MenuItemFileSaveAs`, `MenuItemFileSaveAll`,
`MenuItemFilePageSetup`, `MenuItemFilePrint`, `MenuItemFileRecent`,
`MenuItemFileNoRecentFiles`, `MenuItemFileClearRecent`,
`MenuItemFileCloseTab`, `MenuItemFileCloseWindow`, `MenuItemFileExit`,
`MenuItemEditUndo`, `MenuItemEditCut`, `MenuItemEditCopy`,
`MenuItemEditPaste`, `MenuItemEditDelete`, `MenuItemEditSelectAll`,
`MenuItemEditTimeAndDate`, `MenuItemEditFind`, `MenuItemEditFindNext`,
`MenuItemEditFindPrevious`, `MenuItemEditReplace`, `MenuItemEditGoTo`,
`MenuItemFormatFont`, `MenuItemFormatWordWrap`, `MenuItemViewStatusBar`,
`MenuZoom`, `MenuItemZoomIn`, `MenuItemZoomOut`, `MenuItemZoomRestore`.

The Win11 Notepad top-level menus are File / Edit / View (confirmed by the
redesign documentation and by the package's action keys); there is no Format
or Help top-level menu. Settings opens as a page that replaces the editor and
is closed with a back arrow. The gear is placed at the right end of the menu
bar, matching the redesigned app.

### Shortcuts: what is extracted and what is not

`ZoomInShortcutKey` and `ZoomOutShortcutKey` are real resource values
(`Ctrl+Plus`, `Ctrl+Minus`). `AcceleratorDel` is `Del`. The DLL also references
`NewTabShortcutKey` and `CloseTabShortcutKey`, but **their values are not
present in the neutral resources.pri** (nor in NotepadXamlUI.pri). Those two
values are therefore unknown and are not claimed as extracted.

The shortcuts implemented for common commands (Ctrl+N, Ctrl+Shift+N, Ctrl+O,
Ctrl+S, Ctrl+Shift+S, Ctrl+W, Ctrl+Z/Y, Ctrl+X/C/V, Ctrl+A, Ctrl+F, Ctrl+H,
Ctrl+G, F3, Shift+F3, F5, Ctrl+0, Ctrl+Plus/Minus) are the conventional
Windows Notepad bindings, used when the package gives no explicit string.
Save all, Page setup, Close window and Exit show no invented shortcut labels.

## Icons

`extracted/x64/Notepad/Assets/NotepadIcons.ttf` is "Notepad Fluent Icons",
Version 2.32 (Microsoft), with 67 mapped glyphs. Glyph codepoints were read from
the font cmap. Used glyphs:

| Codepoint | Use |
|---|---|
| U+E713 | settings gear |
| U+E711 | close (tab / find panel) |
| U+E70D / U+E70E | chevron down / up |
| U+E76B / U+E76C | back / submenu arrow |
| U+E77F | paste |
| U+E8C6 / U+E8C8 | cut / copy |
| U+E74D | delete |
| U+E917 | time/date |
| U+E8B7 | folder/recent |
| U+E8DD / U+E8DB | bold / italic |
| U+EDE0 | strikethrough |
| U+EA9E | table |
| U+EAB1 | link |
| U+E91B | image |
| U+F1C5 | Markdown |
| U+F87B | spell check |

`NotepadColorfulIcons.ttf` has 8 COLR/CPAL glyphs (U+E600–U+E607); it is not
used. The window/tab icon, settings About icon and app icon are extracted PNGs:

- `Assets/NotepadAppList.targetsize-32.png`
- `Assets/NotepadAppList.targetsize-48.png`
- `Assets/NotepadAppList.targetsize-256.png`

They are embedded via `resources.qrc`.

## Rounded corners

Reference: `../WinTerminal/converter/build/wt_corner_frame.cpp` (GTK3/Cairo)
and `../WinTerminal/converter/build/CORNER_HELPER_README.txt`.

The reference uses:

- `RADIUS = 8.0`
- frameless, undecorated window
- clear to transparent with Cairo `CAIRO_OPERATOR_SOURCE`
- rounded rectangle at `0.5, 0.5, w - 1, h - 1`
- fill `#1c1c1c` with alpha `0.96`
- 1 px white border with alpha `0.08`

This Qt port keeps the same geometry and construction: a frameless,
translucent window paints a 0.5 px-inset rounded rectangle with radius `8.0`,
a 1 px border, transparent corners and a `QRegion` mask (maximized windows use
radius 0 and clear the mask). Dark-theme border is white with alpha 20/255
(0.078, the reference 0.08 value); the light theme uses black alpha 20/255 so
the same border is visible on a light surface. The window fill is the WinUI
approximation described below, not the dark helper's `#1c1c1c`, because the
Notepad clone must switch between light and dark themes.

## Colors, fonts and metrics: approximate / marked

The package does not store literal light/dark chrome colors or the tab/metric
sizes as plain strings; WinUI system theme brushes are resolved at runtime on
Windows. The following are deliberate visual approximations of Windows 11
Notepad and are **not** claimed to be extracted literals:

- Light: chrome `#F3F3F3`, editor `#FFFFFF`, text `#1A1A1A`, accent `#005FB8`
- Dark: chrome `#202020`, editor `#272727`, text `#FFFFFF`, accent `#60CDFF`
- Title bar 40 px, menu bar 36 px, status bar 28 px, tab max width 200 px
- UI font preference: Segoe UI Variable Text → Segoe UI → Noto Sans → DejaVu Sans
- Default editor font preference: Consolas → Cascadia Mono → DejaVu Sans Mono →
  Liberation Mono → Noto Sans Mono, 11 pt (the package's default font is a
  Windows-side setting; it is not bundled with Notepad)

These values can be changed in `src/theme.cpp`, `src/notepadwindow.cpp` and
`src/chrome.cpp` without touching any extracted string or icon.

## Missing / unknown inputs

1. `NewTabShortcutKey` and `CloseTabShortcutKey` values (keys exist, values do
   not) — the clone uses conventional Ctrl+N / Ctrl+W.
2. Numeric XAML layout values inside the `.xbf` files. The XBF string tables were
   read, but no generic XBF numeric deserializer was implemented; pixel metrics
   are marked approximations.
3. Exact WinUI theme brush values and the user's Windows font defaults (runtime
   system settings, not package data).
4. Windows runtime behavior (native menus, Mica, shell integration). This could
   not be executed in this Linux environment; GUI rendering was verified with
   Qt's offscreen platform and Qt Test, not on a live Windows session.
5. AI/Markdown/spell-check/account features require external services or a
   different editor architecture; they are excluded rather than stubbed.

## Verification performed here

- Configured with CMake 4.3.4, built with Qt 6.11.2, C++20, `-Wall -Wextra`.
- `wnotepad` Release build succeeded (Qt 6.11.2, Linux).
- `wnotepadTests` (Qt 6.11.2 QtTest, offscreen platform): **11 passed, 0
  failed** — initial state, typing/modified title, open/save round-trip,
  UTF-8 BOM + CRLF preservation, Ctrl+N new tab, replace all, settings
  open/back, File menu popup + New tab action, About ContentDialog, Go to line.
- Rendered light, dark, settings, find/replace, file-open, menu, About and Go
  to-line screenshots with the real extracted assets; corner pixels are
  transparent and the rounded frame renders as intended.
- Not verified: a live Windows Notepad side-by-side, real desktop compositor
  behavior on every Linux WM, printers, and Windows-specific features.