#pragma once

#include "theme.h"

#include <QPixmap>
#include <QVector>
#include <QWidget>

class QStackedWidget;

struct TabVisual {
    QString title;
    bool modified = false;
};

class TitleBar : public QWidget {
    Q_OBJECT
public:
    explicit TitleBar(const ThemeColors* colors, QWidget* parent = nullptr);
    void setTabs(const QVector<TabVisual>& tabs, int active);
    void setMaximized(bool maximized);
    void setSettingsMode(bool settings);
    bool isSettingsMode() const { return m_settingsMode; }
    void refreshTheme();
    QSize sizeHint() const override;

signals:
    void newTabRequested();
    void tabSelected(int index);
    void tabCloseRequested(int index);
    void tabContextMenuRequested(int index, const QPoint& globalPos);
    void minimizeRequested();
    void maximizeRequested();
    void closeRequested();
    void backRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    bool event(QEvent* event) override;

private:
    enum class Hit { None, Tab, TabClose, NewTab, Min, Max, Close, Back, Drag };
    struct HitInfo {
        Hit hit = Hit::None;
        int index = -1;
    };

    void computeLayout();
    HitInfo hitAt(const QPoint& pos) const;
    QRectF captionRect(int which) const;
    QRectF tabRect(int index) const;
    QRectF tabCloseRect(int index) const;
    QRectF plusRect() const;
    QRectF backRect() const;
    QColor captionForeground(int which) const;
    void startMove(QMouseEvent* event);

    const ThemeColors* m_colors = nullptr;
    QPixmap m_icon;
    QVector<TabVisual> m_tabs;
    int m_active = -1;
    bool m_maximized = false;
    bool m_settingsMode = false;

    double m_tabWidth = 200.0;
    double m_tabsStart = 40.0;
    double m_plusX = 240.0;

    int m_hoverTab = -1;
    bool m_hoverClose = false;
    bool m_hoverPlus = false;
    int m_hoverCaption = -1;
    bool m_hoverBack = false;
    int m_pressedCaption = -1;
    bool m_manualDrag = false;
    QPoint m_dragOffset;
};

class MenuBarRow : public QWidget {
    Q_OBJECT
public:
    explicit MenuBarRow(const ThemeColors* colors, QWidget* parent = nullptr);
    void setActiveMenu(int index);
    int activeMenu() const { return m_active; }
    QPoint menuAnchor(int index) const;
    void refreshTheme();
    QSize sizeHint() const override;

signals:
    void menuRequested(int index, const QPoint& globalPos);
    void menuHovered(int index);
    void settingsRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    bool event(QEvent* event) override;

private:
    QRectF itemRect(int index) const;
    QRectF gearRect() const;
    int itemAt(const QPoint& pos) const;

    const ThemeColors* m_colors = nullptr;
    QStringList m_labels;
    int m_hover = -1;
    int m_active = -1;
    bool m_gearHover = false;
};

class StatusBar : public QWidget {
    Q_OBJECT
public:
    explicit StatusBar(const ThemeColors* colors, QWidget* parent = nullptr);
    void setInfo(int line, int col, int chars, int zoom, const QString& eol,
                 const QString& encoding);
    void refreshTheme();
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const ThemeColors* m_colors = nullptr;
    int m_line = 1;
    int m_col = 1;
    int m_chars = 0;
    int m_zoom = 100;
    QString m_eol;
    QString m_encoding;
};

class EditorContainer : public QWidget {
    Q_OBJECT
public:
    explicit EditorContainer(const ThemeColors* colors, QWidget* parent = nullptr);
    QStackedWidget* stack() const { return m_stack; }
    void setFindPanel(QWidget* panel);
    void positionFindPanel();
    void refreshTheme();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    const ThemeColors* m_colors = nullptr;
    QStackedWidget* m_stack = nullptr;
    QWidget* m_findPanel = nullptr;
};
