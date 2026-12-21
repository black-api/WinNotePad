#pragma once

#include "theme.h"

#include <QPoint>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QWidget>

#include <functional>
#include <vector>

class QPainter;

struct MenuEntry {
    enum class Kind { Action, Separator, SubMenu };
    Kind kind = Kind::Action;
    QString text;
    QString shortcut;
    bool enabled = true;
    bool checkable = false;
    bool checked = false;
    std::function<void()> trigger;
    std::vector<MenuEntry> children;
};

MenuEntry menuAction(const QString& text, const QString& shortcut, std::function<void()> fn,
                     bool enabled = true);
MenuEntry menuCheck(const QString& text, bool checked, std::function<void()> fn,
                    bool enabled = true);
MenuEntry menuSubmenu(const QString& text, std::vector<MenuEntry> children);
MenuEntry menuSeparator();

class MenuPopup : public QWidget {
    Q_OBJECT
public:
    MenuPopup(std::vector<MenuEntry> entries, const ThemeColors* colors, QWidget* parent = nullptr,
              MenuPopup* root = nullptr);
    void popupAt(const QPoint& globalPos);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void relayout();
    int itemAt(const QPoint& pos) const;
    void trigger(int index);
    void openSubmenu(int index);
    void closeSubmenu();
    void setHover(int index);
    void moveSelection(int delta);
    void ensureVisible(int index);
    int firstEnabledFrom(int start, int delta) const;

    std::vector<MenuEntry> m_entries;
    std::vector<int> m_tops;
    std::vector<int> m_heights;
    const ThemeColors* m_colors = nullptr;
    MenuPopup* m_root = nullptr;
    QPointer<MenuPopup> m_submenu;
    int m_submenuIndex = -1;
    int m_hover = -1;
    int m_width = 180;
    int m_totalHeight = 0;
    int m_visibleHeight = 0;
    int m_maxScroll = 0;
    int m_scroll = 0;
    int m_maxTextWidth = 380;
    bool m_hasCheckable = false;
};

class SelectButton : public QWidget {
    Q_OBJECT
public:
    SelectButton(const ThemeColors* colors, QStringList options, int current = 0,
                 QWidget* parent = nullptr);
    void setOptions(QStringList options, int current = 0);
    void setCurrentIndex(int index);
    int currentIndex() const { return m_current; }
    QString currentText() const;
    void setOnChange(std::function<void(int)> cb) { m_onChange = std::move(cb); }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void openMenu();
    const ThemeColors* m_colors = nullptr;
    QStringList m_options;
    int m_current = 0;
    bool m_hover = false;
    std::function<void(int)> m_onChange;
};

class ToggleSwitch : public QWidget {
    Q_OBJECT
public:
    ToggleSwitch(const ThemeColors* colors, bool checked, QWidget* parent = nullptr);
    void setChecked(bool checked);
    bool isChecked() const { return m_checked; }
    void setOnChange(std::function<void(bool)> cb) { m_onChange = std::move(cb); }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    const ThemeColors* m_colors = nullptr;
    bool m_checked = false;
    bool m_hover = false;
    std::function<void(bool)> m_onChange;
};

class CheckBox : public QWidget {
    Q_OBJECT
public:
    CheckBox(const ThemeColors* colors, const QString& text, bool checked, QWidget* parent = nullptr);
    void setChecked(bool checked);
    bool isChecked() const { return m_checked; }
    void setOnChange(std::function<void(bool)> cb) { m_onChange = std::move(cb); }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    const ThemeColors* m_colors = nullptr;
    QString m_text;
    bool m_checked = false;
    bool m_hover = false;
    std::function<void(bool)> m_onChange;
};

// Small helpers shared by custom-painted widgets.
void paintRoundedRect(QPainter* p, const QRectF& r, qreal radius, const QColor& fill,
                      const QColor& border, qreal borderWidth = 1.0);

class IconButton : public QWidget {
    Q_OBJECT
public:
    IconButton(const ThemeColors* colors, char16_t glyph, const QString& tooltip,
               int pixelSize = 11, QWidget* parent = nullptr);
    void setGlyph(char16_t glyph);
    void setOnClick(std::function<void()> cb) { m_onClick = std::move(cb); }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    const ThemeColors* m_colors = nullptr;
    char16_t m_glyph = 0;
    int m_pixelSize = 11;
    bool m_hover = false;
    bool m_pressed = false;
    std::function<void()> m_onClick;
};
