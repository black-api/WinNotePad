#pragma once

#include <QString>

// All UI labels come from data/notepad_en.json, generated from the EN-US
// candidates in extracted/x64/resources.pri (schema Microsoft.WindowsNotepad).
namespace Str {
QString get(const QString& key);
}
