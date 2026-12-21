#pragma once

#include "theme.h"

#include <QWidget>

class QScrollArea;
class SelectButton;
class ToggleSwitch;
class FontPreview;

enum FontStyleIndex {
    StyleRegular = 0,
    StyleItalic = 1,
    StyleBold = 2,
    StyleBoldItalic = 3,
};

class SettingsPage : public QWidget {
    Q_OBJECT
public:
    SettingsPage(const ThemeColors* colors, ThemeMode themeMode, const QString& fontFamily,
                 int fontStyle, int fontPointSize, bool wordWrap, QWidget* parent = nullptr);
    void scrollToFont();
    void setWordWrap(bool on);
    void refreshTheme();

signals:
    void themeModeChanged(int mode);
    void fontChanged(const QString& family, int style, int pointSize);
    void wordWrapChanged(bool on);
    void aboutRequested();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void loadFontFamilies();
    void emitFontChanged();

    const ThemeColors* m_colors = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_fontCard = nullptr;
    SelectButton* m_themeSelect = nullptr;
    SelectButton* m_familySelect = nullptr;
    SelectButton* m_styleSelect = nullptr;
    SelectButton* m_sizeSelect = nullptr;
    ToggleSwitch* m_wrapToggle = nullptr;
    FontPreview* m_preview = nullptr;
    bool m_familiesLoaded = false;
    bool m_suppress = false;
};
