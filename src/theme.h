#pragma once

#include <QColor>
#include <QString>

enum class ThemeMode { System, Light, Dark };

struct ThemeColors {
    bool dark = false;

    QColor chrome;
    QColor editor;
    QColor card;
    QColor cardBorder;
    QColor text;
    QColor textSecondary;
    QColor textDisabled;
    QColor windowBorder;
    QColor hover;
    QColor pressed;
    QColor accent;
    QColor accentHover;
    QColor accentPressed;
    QColor accentText;
    QColor selection;
    QColor selectionText;
    QColor tabActive;
    QColor tabBorder;
    QColor popup;
    QColor popupBorder;
    QColor input;
    QColor inputBorder;
    QColor scrollbar;
    QColor buttonBg;
    QColor buttonHover;
    QColor buttonBorder;
    QColor scrim;
    QColor closeHover;
    QColor closePressed;
    QColor previewBg;
};

ThemeColors makeTheme(ThemeMode mode);
QString themeName(ThemeMode mode);
QString colorCss(const QColor& c);
QString buildStyleSheet(const ThemeColors& c);
