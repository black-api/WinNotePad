#pragma once

#include <QColor>
#include <QFont>
#include <QRectF>
#include <QString>

class QPainter;

// Glyph codepoints read from the cmap table of the extracted NotepadIcons.ttf
// (Notepad Fluent Icons, Version 2.32, assets/NotepadIcons.ttf).
namespace IconGlyph {
inline constexpr char16_t ImageBlock = 0xE3F7;
inline constexpr char16_t Paste = 0xE77F;
inline constexpr char16_t Info = 0xE946;
inline constexpr char16_t Settings = 0xE713;
inline constexpr char16_t More = 0xE712;
inline constexpr char16_t Close = 0xE711;
inline constexpr char16_t ChevronUp = 0xE70E;
inline constexpr char16_t ChevronDown = 0xE70D;
inline constexpr char16_t Undo = 0xE7A6;
inline constexpr char16_t Redo = 0xE7A7;
inline constexpr char16_t Back = 0xE76B;
inline constexpr char16_t Forward = 0xE76C;
inline constexpr char16_t Cut = 0xE8C6;
inline constexpr char16_t Copy = 0xE8C8;
inline constexpr char16_t Delete = 0xE74D;
inline constexpr char16_t Clock = 0xE917;
inline constexpr char16_t Folder = 0xE8B7;
inline constexpr char16_t Bold = 0xE8DD;
inline constexpr char16_t Italic = 0xE8DB;
inline constexpr char16_t Strikethrough = 0xEDE0;
inline constexpr char16_t List = 0xE8FD;
inline constexpr char16_t Table = 0xEA9E;
inline constexpr char16_t Link = 0xEAB1;
inline constexpr char16_t Image = 0xE91B;
inline constexpr char16_t Markdown = 0xF1C5;
inline constexpr char16_t SpellCheck = 0xF87B;
} // namespace IconGlyph

void loadIconFont();
QFont iconFont(int pixelSize);
void drawIconGlyph(QPainter* painter, const QRectF& rect, char16_t codepoint, int pixelSize,
                   const QColor& color);
