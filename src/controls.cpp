#include "controls.h"
#include "fonts.h"
#include "icons.h"

#include <QCloseEvent>
#include <QEnterEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QWheelEvent>
#include <algorithm>

MenuEntry menuAction(const QString& text, const QString& shortcut, std::function<void()> fn,
                     bool enabled) {
    MenuEntry e;
    e.kind = MenuEntry::Kind::Action;
    e.text = text;
    e.shortcut = shortcut;
    e.enabled = enabled;
    e.trigger = std::move(fn);
    return e;
}

MenuEntry menuCheck(const QString& text, bool checked, std::function<void()> fn, bool enabled) {
    MenuEntry e;
    e.kind = MenuEntry::Kind::Action;
    e.text = text;
    e.enabled = enabled;
    e.checkable = true;
    e.checked = checked;
    e.trigger = std::move(fn);
    return e;
}

MenuEntry menuSubmenu(const QString& text, std::vector<MenuEntry> children) {
    MenuEntry e;
    e.kind = MenuEntry::Kind::SubMenu;
    e.text = text;
    e.children = std::move(children);
    return e;
}

MenuEntry menuSeparator() {
    MenuEntry e;
    e.kind = MenuEntry::Kind::Separator;
    return e;
}

void paintRoundedRect(QPainter* p, const QRectF& r, qreal radius, const QColor& fill,
                      const QColor& border, qreal borderWidth) {
    QPainterPath path;
    path.addRoundedRect(r, radius, radius);
    if (fill.alpha() != 0) {
        p->fillPath(path, fill);
    }
    if (border.alpha() != 0 && borderWidth > 0) {
        p->setPen(QPen(border, borderWidth));
        p->setBrush(Qt::NoBrush);
        p->drawPath(path);
    }
}

MenuPopup::MenuPopup(std::vector<MenuEntry> entries, const ThemeColors* colors, QWidget* parent,
                     MenuPopup* root)
    : QWidget(parent),
      m_entries(std::move(entries)),
      m_colors(colors),
      m_root(root ? root : this) {
    setWindowFlags(Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    relayout();
}

void MenuPopup::relayout() {
    const QFont mf = uiFont(13);
    const QFont sf = uiFont(12);
    const QFontMetrics fm(mf);
    const QFontMetrics sm(sf);

    const int n = static_cast<int>(m_entries.size());
    m_tops.assign(n, 0);
    m_heights.assign(n, 0);
    m_hasCheckable = false;

    int y = 0;
    int maxW = 160;
    for (int i = 0; i < n; ++i) {
        const MenuEntry& e = m_entries[i];
        m_tops[i] = y;
        if (e.kind == MenuEntry::Kind::Separator) {
            m_heights[i] = 9;
            y += 9;
            continue;
        }
        m_heights[i] = 32;
        y += 32;
        if (e.checkable) {
            m_hasCheckable = true;
        }
        const int textW = fm.horizontalAdvance(e.text);
        int w = 12 + (e.checkable ? 20 : 0) + textW + 12;
        if (!e.shortcut.isEmpty()) {
            w += 28 + sm.horizontalAdvance(e.shortcut);
        }
        if (e.kind == MenuEntry::Kind::SubMenu) {
            w += 22;
        }
        maxW = std::max(maxW, w);
    }
    m_totalHeight = y + 8;
    m_width = std::clamp(maxW, 160, 460);
    m_visibleHeight = m_totalHeight;
    m_maxScroll = 0;
    m_scroll = 0;
}

QSize MenuPopup::sizeHint() const {
    return QSize(m_width, m_visibleHeight);
}

void MenuPopup::popupAt(const QPoint& globalPos) {
    relayout();
    QScreen* screen = QGuiApplication::screenAt(globalPos);
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    const int maxH = std::max(60, avail.height() - 16);
    m_visibleHeight = std::min(m_totalHeight, maxH);
    m_maxScroll = std::max(0, m_totalHeight - m_visibleHeight);
    m_scroll = 0;

    int x = globalPos.x();
    int y = globalPos.y();
    x = std::clamp(x, avail.left() + 4, std::max(avail.left() + 4, avail.right() - 4 - m_width));
    if (y + m_visibleHeight > avail.bottom() - 4) {
        y = avail.bottom() - 4 - m_visibleHeight;
    }
    y = std::max(avail.top() + 4, y);

    resize(m_width, m_visibleHeight);
    move(x, y);
    show();
    raise();
    activateWindow();
    setFocus(Qt::PopupFocusReason);
}

int MenuPopup::itemAt(const QPoint& pos) const {
    const int contentY = pos.y() - 1 - 4 + m_scroll;
    for (int i = 0; i < static_cast<int>(m_entries.size()); ++i) {
        if (contentY >= m_tops[i] && contentY < m_tops[i] + m_heights[i]) {
            if (m_entries[i].kind == MenuEntry::Kind::Separator) {
                return -1;
            }
            return i;
        }
    }
    return -1;
}

void MenuPopup::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF outer = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath panel;
    panel.addRoundedRect(outer, 8.0, 8.0);
    p.fillPath(panel, m_colors->popup);
    p.setPen(QPen(m_colors->popupBorder, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(panel);

    p.save();
    p.setClipPath(panel);
    p.translate(0, 1 + 4 - m_scroll);

    const QFont mf = uiFont(13);
    const QFont sf = uiFont(12);
    const QFontMetrics fm(mf);
    const QFontMetrics sm(sf);

    for (int i = 0; i < static_cast<int>(m_entries.size()); ++i) {
        const MenuEntry& e = m_entries[i];
        const int top = m_tops[i];
        const int h = m_heights[i];
        if (e.kind == MenuEntry::Kind::Separator) {
            p.setPen(QPen(m_colors->popupBorder, 1.0));
            p.drawLine(QPointF(12, top + 4.5), QPointF(m_width - 12, top + 4.5));
            continue;
        }
        if (i == m_hover && e.enabled) {
            p.setPen(Qt::NoPen);
            p.setBrush(m_colors->hover);
            p.drawRoundedRect(QRectF(4, top + 1, m_width - 8, h - 2), 4, 4);
        }
        const QColor fg = e.enabled ? m_colors->text : m_colors->textDisabled;
        const int x = 12 + (e.checkable ? 20 : 0);

        if (e.checkable && e.checked) {
            const QColor checkColor = e.enabled ? m_colors->accent : m_colors->textDisabled;
            p.setPen(QPen(checkColor, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const qreal cy = top + h / 2.0;
            p.drawLine(QPointF(13.5, cy), QPointF(16.8, cy + 3.4));
            p.drawLine(QPointF(16.8, cy + 3.4), QPointF(22.5, cy - 3.6));
        }

        int rightReserved = 12;
        if (!e.shortcut.isEmpty()) {
            rightReserved += sm.horizontalAdvance(e.shortcut) + 28;
        }
        if (e.kind == MenuEntry::Kind::SubMenu) {
            rightReserved += 22;
        }
        p.setFont(mf);
        p.setPen(fg);
        const QString shown = fm.elidedText(e.text, Qt::ElideRight,
                                            std::max(20, m_width - x - rightReserved));
        p.drawText(QRectF(x, top, m_width - x - rightReserved, h),
                   Qt::AlignVCenter | Qt::AlignLeft, shown);

        if (!e.shortcut.isEmpty()) {
            p.setFont(sf);
            p.setPen(e.enabled ? m_colors->textSecondary : m_colors->textDisabled);
            const qreal right = m_width - 12 - (e.kind == MenuEntry::Kind::SubMenu ? 20 : 0);
            p.drawText(QRectF(0, top, right, h), Qt::AlignVCenter | Qt::AlignRight, e.shortcut);
        }
        if (e.kind == MenuEntry::Kind::SubMenu) {
            drawIconGlyph(&p, QRectF(m_width - 26, top, 18, h), IconGlyph::Forward, 10, fg);
        }
    }
    p.restore();

    if (m_maxScroll > 0) {
        const qreal trackH = height() - 10.0;
        const qreal barH = std::max(24.0, trackH * m_visibleHeight / m_totalHeight);
        const qreal t = static_cast<qreal>(m_scroll) / m_maxScroll;
        const qreal barY = 5.0 + (trackH - barH) * t;
        p.setPen(Qt::NoPen);
        p.setBrush(m_colors->scrollbar);
        p.drawRoundedRect(QRectF(width() - 6.0, barY, 3.0, barH), 1.5, 1.5);
    }
}

void MenuPopup::setHover(int index) {
    if (m_hover != index) {
        m_hover = index;
        update();
    }
}

void MenuPopup::mouseMoveEvent(QMouseEvent* event) {
    const int idx = itemAt(event->position().toPoint());
    setHover(idx);
    if (idx >= 0 && m_entries[idx].kind == MenuEntry::Kind::SubMenu && m_entries[idx].enabled) {
        openSubmenu(idx);
    } else {
        closeSubmenu();
    }
}

void MenuPopup::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const int idx = itemAt(event->position().toPoint());
        if (idx >= 0 && m_entries[idx].enabled) {
            if (m_entries[idx].kind == MenuEntry::Kind::SubMenu) {
                openSubmenu(idx);
            } else {
                trigger(idx);
            }
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void MenuPopup::wheelEvent(QWheelEvent* event) {
    if (m_maxScroll > 0) {
        const int delta = event->angleDelta().y();
        if (delta != 0) {
            m_scroll = std::clamp(m_scroll - delta / 2, 0, m_maxScroll);
            update();
            event->accept();
            return;
        }
    }
    QWidget::wheelEvent(event);
}

void MenuPopup::keyPressEvent(QKeyEvent* event) {
    switch (event->key()) {
    case Qt::Key_Down:
        moveSelection(1);
        event->accept();
        return;
    case Qt::Key_Up:
        moveSelection(-1);
        event->accept();
        return;
    case Qt::Key_Home: {
        m_hover = -1;
        moveSelection(1);
        event->accept();
        return;
    }
    case Qt::Key_End: {
        m_hover = -1;
        moveSelection(-1);
        event->accept();
        return;
    }
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (m_hover >= 0 && m_entries[m_hover].enabled) {
            if (m_entries[m_hover].kind == MenuEntry::Kind::SubMenu) {
                openSubmenu(m_hover);
            } else {
                trigger(m_hover);
            }
        }
        event->accept();
        return;
    case Qt::Key_Right:
        if (m_hover >= 0 && m_entries[m_hover].kind == MenuEntry::Kind::SubMenu) {
            openSubmenu(m_hover);
        }
        event->accept();
        return;
    case Qt::Key_Escape:
        close();
        event->accept();
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void MenuPopup::closeEvent(QCloseEvent* event) {
    closeSubmenu();
    QWidget::closeEvent(event);
}

void MenuPopup::leaveEvent(QEvent*) {
    if (m_submenu) {
        return;
    }
    setHover(-1);
}

void MenuPopup::trigger(int index) {
    if (index < 0 || index >= static_cast<int>(m_entries.size())) {
        return;
    }
    MenuEntry& e = m_entries[index];
    if (!e.enabled) {
        return;
    }
    auto fn = e.trigger;
    MenuPopup* root = m_root ? m_root : this;
    closeSubmenu();
    if (root != this) {
        root->close();
    } else {
        close();
    }
    if (fn) {
        fn();
    }
}

void MenuPopup::openSubmenu(int index) {
    if (index == m_submenuIndex && m_submenu) {
        return;
    }
    closeSubmenu();
    if (index < 0 || index >= static_cast<int>(m_entries.size())) {
        return;
    }
    MenuEntry& e = m_entries[index];
    if (e.kind != MenuEntry::Kind::SubMenu || !e.enabled) {
        return;
    }
    m_submenuIndex = index;
    auto* sub = new MenuPopup(e.children, m_colors, nullptr, m_root);
    m_submenu = sub;
    const int itemY = 1 + 4 + m_tops[index] - m_scroll - 5;
    const int gxRight = mapToGlobal(QPoint(m_width - 2, itemY)).x();
    const int gxLeft = mapToGlobal(QPoint(2, itemY)).x();
    const int gy = mapToGlobal(QPoint(0, itemY)).y();
    const QSize subSize = sub->sizeHint();
    QScreen* screen = QGuiApplication::screenAt(mapToGlobal(QPoint(m_width, itemY)));
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    int x = gxRight;
    if (x + subSize.width() > avail.right() - 4) {
        x = gxLeft - subSize.width();
    }
    sub->popupAt(QPoint(x, gy));
}

void MenuPopup::closeSubmenu() {
    if (m_submenu) {
        QPointer<MenuPopup> sub = m_submenu;
        m_submenu = nullptr;
        m_submenuIndex = -1;
        if (sub) {
            sub->close();
        }
    }
    m_submenuIndex = -1;
}

void MenuPopup::moveSelection(int delta) {
    const int n = static_cast<int>(m_entries.size());
    if (n == 0) {
        return;
    }
    int idx = (m_hover >= 0 && m_hover < n) ? m_hover : (delta > 0 ? -1 : n);
    for (int step = 0; step < n; ++step) {
        idx = (idx + delta + n) % n;
        if (m_entries[idx].kind != MenuEntry::Kind::Separator && m_entries[idx].enabled) {
            closeSubmenu();
            m_hover = idx;
            ensureVisible(idx);
            update();
            return;
        }
    }
}

void MenuPopup::ensureVisible(int index) {
    if (m_maxScroll <= 0) {
        return;
    }
    const int contentH = m_visibleHeight - 8;
    const int top = m_tops[index];
    const int bottom = top + m_heights[index];
    if (top < m_scroll) {
        m_scroll = top;
    } else if (bottom > m_scroll + contentH) {
        m_scroll = bottom - contentH;
    }
    m_scroll = std::clamp(m_scroll, 0, m_maxScroll);
}

// --- SelectButton -----------------------------------------------------------

SelectButton::SelectButton(const ThemeColors* colors, QStringList options, int current,
                           QWidget* parent)
    : QWidget(parent), m_colors(colors), m_options(std::move(options)) {
    m_current = std::clamp(current, 0, std::max(0, static_cast<int>(m_options.size()) - 1));
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(32);
    setMinimumWidth(120);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void SelectButton::setOptions(QStringList options, int current) {
    m_options = std::move(options);
    m_current = std::clamp(current, 0, std::max(0, static_cast<int>(m_options.size()) - 1));
    updateGeometry();
    update();
}

void SelectButton::setCurrentIndex(int index) {
    if (m_options.isEmpty()) {
        return;
    }
    const int clamped = std::clamp(index, 0, static_cast<int>(m_options.size()) - 1);
    if (clamped != m_current) {
        m_current = clamped;
        update();
    }
}

QString SelectButton::currentText() const {
    if (m_current >= 0 && m_current < m_options.size()) {
        return m_options.at(m_current);
    }
    return {};
}

QSize SelectButton::sizeHint() const {
    const QFontMetrics fm(uiFont(13));
    int textW = 0;
    for (const QString& o : m_options) {
        textW = std::max(textW, fm.horizontalAdvance(o));
    }
    textW = std::min(textW, 300);
    return QSize(std::max(120, textW + 56), 32);
}

void SelectButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QColor border = m_hover ? m_colors->textSecondary : m_colors->inputBorder;
    QColor bg = m_colors->input;
    paintRoundedRect(&p, r, 4.0, bg, border, 1.0);
    const QFont f = uiFont(13);
    p.setFont(f);
    p.setPen(m_colors->text);
    const QRectF tr(12, 0, width() - 40, height());
    p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft,
               QFontMetrics(f).elidedText(currentText(), Qt::ElideRight, std::max(10, width() - 44)));
    drawIconGlyph(&p, QRectF(width() - 30, 0, 20, height()), IconGlyph::ChevronDown, 11,
                  m_colors->textSecondary);
}

void SelectButton::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        openMenu();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void SelectButton::openMenu() {
    std::vector<MenuEntry> entries;
    entries.reserve(static_cast<size_t>(m_options.size()));
    for (int i = 0; i < m_options.size(); ++i) {
        const int index = i;
        MenuEntry e = menuCheck(m_options.at(i), i == m_current, [this, index]() {
            if (m_current != index) {
                m_current = index;
                update();
                if (m_onChange) {
                    m_onChange(index);
                }
            }
        });
        entries.push_back(std::move(e));
    }
    auto* popup = new MenuPopup(std::move(entries), m_colors, nullptr);
    connect(popup, &QObject::destroyed, this, [this]() { update(); });
    popup->popupAt(mapToGlobal(QPoint(0, height() + 2)));
}

void SelectButton::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void SelectButton::leaveEvent(QEvent*) {
    m_hover = false;
    update();
}

// --- ToggleSwitch -----------------------------------------------------------

ToggleSwitch::ToggleSwitch(const ThemeColors* colors, bool checked, QWidget* parent)
    : QWidget(parent), m_colors(colors), m_checked(checked) {
    setCursor(Qt::PointingHandCursor);
    setFixedSize(40, 24);
}

void ToggleSwitch::setChecked(bool checked) {
    if (m_checked != checked) {
        m_checked = checked;
        update();
    }
}

QSize ToggleSwitch::sizeHint() const {
    return QSize(40, 24);
}

void ToggleSwitch::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF track(0.5, 2.5, 39, 19);
    if (m_checked) {
        paintRoundedRect(&p, track, 9.5, m_colors->accent, QColor(0, 0, 0, 0), 0);
    } else {
        const QColor fill = m_hover ? m_colors->hover : QColor(0, 0, 0, 0);
        paintRoundedRect(&p, track, 9.5, fill, m_colors->textSecondary, 1.5);
    }
    const QPointF knobCenter = m_checked ? QPointF(29.0, 12.0) : QPointF(11.0, 12.0);
    p.setPen(Qt::NoPen);
    p.setBrush(m_checked ? m_colors->accentText : m_colors->textSecondary);
    p.drawEllipse(knobCenter, 6.0, 6.0);
}

void ToggleSwitch::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_checked = !m_checked;
        update();
        if (m_onChange) {
            m_onChange(m_checked);
        }
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void ToggleSwitch::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void ToggleSwitch::leaveEvent(QEvent*) {
    m_hover = false;
    update();
}

// --- CheckBox ---------------------------------------------------------------

CheckBox::CheckBox(const ThemeColors* colors, const QString& text, bool checked, QWidget* parent)
    : QWidget(parent), m_colors(colors), m_text(text), m_checked(checked) {
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(26);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void CheckBox::setChecked(bool checked) {
    if (m_checked != checked) {
        m_checked = checked;
        update();
    }
}

QSize CheckBox::sizeHint() const {
    const QFontMetrics fm(uiFont(12));
    return QSize(fm.horizontalAdvance(m_text) + 36, 26);
}

void CheckBox::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF box(1.5, (height() - 20) / 2.0 + 0.5, 19, 19);
    if (m_checked) {
        paintRoundedRect(&p, box, 4.0, m_colors->accent, QColor(0, 0, 0, 0), 0);
        p.setPen(QPen(m_colors->accentText, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const qreal cy = box.center().y();
        p.drawLine(QPointF(box.left() + 4.5, cy), QPointF(box.left() + 8.0, cy + 3.6));
        p.drawLine(QPointF(box.left() + 8.0, cy + 3.6), QPointF(box.left() + 14.2, cy - 3.8));
    } else {
        const QColor fill = m_hover ? m_colors->hover : m_colors->input;
        const QColor border = m_hover ? m_colors->textSecondary : m_colors->inputBorder;
        paintRoundedRect(&p, box, 4.0, fill, border, 1.3);
    }
    p.setFont(uiFont(12));
    p.setPen(m_colors->text);
    p.drawText(QRectF(30, 0, width() - 30, height()), Qt::AlignVCenter | Qt::AlignLeft, m_text);
}

void CheckBox::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_checked = !m_checked;
        update();
        if (m_onChange) {
            m_onChange(m_checked);
        }
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void CheckBox::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void CheckBox::leaveEvent(QEvent*) {
    m_hover = false;
    update();
}

// --- IconButton -------------------------------------------------------------

IconButton::IconButton(const ThemeColors* colors, char16_t glyph, const QString& tooltip,
                       int pixelSize, QWidget* parent)
    : QWidget(parent), m_colors(colors), m_glyph(glyph), m_pixelSize(pixelSize) {
    setFixedSize(28, 28);
    setToolTip(tooltip);
    setCursor(Qt::PointingHandCursor);
}

void IconButton::setGlyph(char16_t glyph) {
    if (m_glyph != glyph) {
        m_glyph = glyph;
        update();
    }
}

QSize IconButton::sizeHint() const {
    return QSize(28, 28);
}

void IconButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (m_hover || m_pressed) {
        p.setPen(Qt::NoPen);
        p.setBrush(m_pressed ? m_colors->pressed : m_colors->hover);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
    }
    drawIconGlyph(&p, QRectF(rect()), m_glyph, m_pixelSize, m_colors->text);
}

void IconButton::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_pressed = true;
        update();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void IconButton::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const bool wasPressed = m_pressed;
        m_pressed = false;
        update();
        if (wasPressed && rect().contains(event->position().toPoint())) {
            if (m_onClick) {
                m_onClick();
            }
        }
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void IconButton::enterEvent(QEnterEvent*) {
    m_hover = true;
    update();
}

void IconButton::leaveEvent(QEvent*) {
    m_hover = false;
    m_pressed = false;
    update();
}
