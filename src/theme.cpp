#include "theme.h"

#include <QGuiApplication>
#include <QStyleHints>

// WinUI 3 theme brushes are resolved by Windows at runtime and are not stored
// as literals in resources.pri. The values below are a Windows 11 Notepad
// visual approximation; see docs/EXTRACTION.md for the provenance.

namespace {

QColor rgba(int r, int g, int b, int a) {
    return QColor(r, g, b, a);
}

} // namespace

ThemeColors makeTheme(ThemeMode mode) {
    ThemeColors c;
    bool dark = false;
    if (mode == ThemeMode::Dark) {
        dark = true;
    } else if (mode == ThemeMode::System) {
        dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    }
    c.dark = dark;

    if (dark) {
        c.chrome = QColor("#202020");
        c.editor = QColor("#272727");
        c.card = QColor("#2C2C2C");
        c.cardBorder = rgba(255, 255, 255, 20);
        c.text = QColor("#FFFFFF");
        c.textSecondary = QColor("#C9C9C9");
        c.textDisabled = QColor("#797979");
        c.windowBorder = rgba(255, 255, 255, 20);
        c.hover = rgba(255, 255, 255, 18);
        c.pressed = rgba(255, 255, 255, 30);
        c.accent = QColor("#60CDFF");
        c.accentHover = QColor("#7AD7FF");
        c.accentPressed = QColor("#4FBBEA");
        c.accentText = QColor("#000000");
        c.selection = QColor("#0078D4");
        c.selectionText = QColor("#FFFFFF");
        c.tabActive = QColor("#272727");
        c.tabBorder = rgba(255, 255, 255, 16);
        c.popup = QColor("#2C2C2C");
        c.popupBorder = rgba(255, 255, 255, 24);
        c.input = QColor("#2D2D2D");
        c.inputBorder = rgba(255, 255, 255, 30);
        c.scrollbar = rgba(255, 255, 255, 110);
        c.buttonBg = rgba(255, 255, 255, 16);
        c.buttonHover = rgba(255, 255, 255, 26);
        c.buttonBorder = rgba(255, 255, 255, 24);
        c.scrim = rgba(0, 0, 0, 110);
        c.closeHover = QColor("#C42B1C");
        c.closePressed = QColor("#B22A1C");
        c.previewBg = rgba(255, 255, 255, 8);
    } else {
        c.chrome = QColor("#F3F3F3");
        c.editor = QColor("#FFFFFF");
        c.card = QColor("#FFFFFF");
        c.cardBorder = rgba(0, 0, 0, 16);
        c.text = QColor("#1A1A1A");
        c.textSecondary = QColor("#5D5D5D");
        c.textDisabled = QColor("#9A9A9A");
        c.windowBorder = rgba(0, 0, 0, 20);
        c.hover = rgba(0, 0, 0, 13);
        c.pressed = rgba(0, 0, 0, 22);
        c.accent = QColor("#005FB8");
        c.accentHover = QColor("#1A6FC2");
        c.accentPressed = QColor("#0055A6");
        c.accentText = QColor("#FFFFFF");
        c.selection = QColor("#0078D4");
        c.selectionText = QColor("#FFFFFF");
        c.tabActive = QColor("#FFFFFF");
        c.tabBorder = rgba(0, 0, 0, 18);
        c.popup = QColor("#F9F9F9");
        c.popupBorder = rgba(0, 0, 0, 28);
        c.input = QColor("#FFFFFF");
        c.inputBorder = rgba(0, 0, 0, 36);
        c.scrollbar = rgba(0, 0, 0, 100);
        c.buttonBg = rgba(255, 255, 255, 180);
        c.buttonHover = rgba(249, 249, 249, 255);
        c.buttonBorder = rgba(0, 0, 0, 28);
        c.scrim = rgba(0, 0, 0, 80);
        c.closeHover = QColor("#C42B1C");
        c.closePressed = QColor("#B22A1C");
        c.previewBg = rgba(0, 0, 0, 6);
    }
    return c;
}

QString themeName(ThemeMode mode) {
    switch (mode) {
    case ThemeMode::Light:
        return QStringLiteral("Light");
    case ThemeMode::Dark:
        return QStringLiteral("Dark");
    case ThemeMode::System:
    default:
        return QStringLiteral("Use system setting");
    }
}

QString colorCss(const QColor& c) {
    if (c.alpha() == 255) {
        return c.name(QColor::HexRgb);
    }
    return QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(c.red())
        .arg(c.green())
        .arg(c.blue())
        .arg(c.alphaF(), 0, 'f', 3);
}

QString buildStyleSheet(const ThemeColors& c) {
    QString sheet;
    sheet += QStringLiteral(
        "QLabel { color: %1; background: transparent; }\n"
        "QLabel#secondary { color: %2; }\n"
        "QLabel#dialogTitle { font-size: 20px; font-weight: 600; }\n"
        "QLabel#cardTitle { font-size: 16px; font-weight: 600; }\n"
        "QLabel#sectionTitle { font-size: 14px; font-weight: 600; }\n"
        "QLabel#fieldLabel { font-size: 12px; color: %2; }\n"
        "QLabel#errorLabel { color: #D13438; font-size: 12px; }\n")
        .arg(colorCss(c.text), colorCss(c.textSecondary));

    sheet += QStringLiteral(
        "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: 4px; "
        "padding: 6px 16px; min-height: 20px; font-size: 13px; }\n"
        "QPushButton:hover { background: %4; }\n"
        "QPushButton:pressed { background: %5; }\n"
        "QPushButton:disabled { color: %6; }\n"
        "QPushButton#primaryButton { background: %7; color: %8; border: 1px solid transparent; }\n"
        "QPushButton#primaryButton:hover { background: %9; }\n"
        "QPushButton#primaryButton:pressed { background: %10; }\n")
        .arg(colorCss(c.buttonBg), colorCss(c.text), colorCss(c.buttonBorder),
             colorCss(c.buttonHover), colorCss(c.pressed), colorCss(c.textDisabled),
             colorCss(c.accent), colorCss(c.accentText), colorCss(c.accentHover),
             colorCss(c.accentPressed));

    sheet += QStringLiteral(
        "QLineEdit { background: %1; color: %2; border: 1px solid %3; border-radius: 4px; "
        "padding: 5px 8px; font-size: 13px; selection-background-color: %4; selection-color: %5; }\n"
        "QLineEdit:focus { border: 1px solid %6; border-bottom: 2px solid %6; padding-bottom: 4px; }\n"
        "QLineEdit#findField { border: 1px solid transparent; border-bottom: 1px solid %3; border-radius: 3px; padding: 4px 6px; }\n"
        "QLineEdit#findField:focus { border-bottom: 2px solid %6; padding-bottom: 3px; }\n"
        "QPlainTextEdit#editor { background: %7; color: %2; border: none; selection-background-color: %4; selection-color: %5; }\n")
        .arg(colorCss(c.input), colorCss(c.text), colorCss(c.inputBorder),
             colorCss(c.selection), colorCss(c.selectionText), colorCss(c.accent),
             colorCss(c.editor));

    sheet += QStringLiteral(
        "QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }\n"
        "QScrollBar::handle:vertical { background: %1; min-height: 24px; border-radius: 4px; margin: 2px; }\n"
        "QScrollBar::handle:vertical:hover { background: %2; }\n"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; background: none; }\n"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }\n"
        "QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }\n"
        "QScrollBar::handle:horizontal { background: %1; min-width: 24px; border-radius: 4px; margin: 2px; }\n"
        "QScrollBar::handle:horizontal:hover { background: %2; }\n"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; background: none; }\n"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }\n"
        "QScrollBar::corner { background: transparent; }\n"
        "QScrollArea { background: transparent; border: none; }\n"
        "QScrollArea > QWidget > QWidget { background: transparent; }\n")
        .arg(colorCss(c.scrollbar), colorCss(c.textSecondary));

    return sheet;
}
