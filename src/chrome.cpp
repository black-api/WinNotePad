#include "chrome.h"
#include "controls.h"
#include "fonts.h"
#include "icons.h"
#include "uistrings.h"

#include <QEvent>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStackedWidget>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWindow>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>

// Title/menu/status dimensions are visual approximations: the XBF files were
// read for structure and keys, but their numeric layout tables were not decoded.

namespace {

QPainterPath topRoundedPath(const QRectF& r, qreal radius) {
    QPainterPath path;
    const qreal rr = std::min(radius, std::min(r.width() / 2.0, r.height() / 2.0));
    path.moveTo(r.left(), r.bottom());
    path.lineTo(r.left(), r.top() + rr);
    path.quadTo(r.left(), r.top(), r.left() + rr, r.top());
    path.lineTo(r.right() - rr, r.top());
    path.quadTo(r.right(), r.top(), r.right(), r.top() + rr);
    path.lineTo(r.right(), r.bottom());
    path.closeSubpath();
    return path;
}

QPainterPath bottomRoundedPath(const QRectF& r, qreal radius) {
    QPainterPath path;
    const qreal rr = std::min(radius, std::min(r.width() / 2.0, r.height() / 2.0));
    path.moveTo(r.left(), r.top());
    path.lineTo(r.right(), r.top());
    path.lineTo(r.right(), r.bottom() - rr);
    path.quadTo(r.right(), r.bottom(), r.right() - rr, r.bottom());
    path.lineTo(r.left() + rr, r.bottom());
    path.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - rr);
    path.closeSubpath();
    return path;
}

} // namespace

// --- TitleBar ---------------------------------------------------------------

TitleBar::TitleBar(const ThemeColors* colors, QWidget* parent)
    : QWidget(parent), m_colors(colors) {
    setFixedHeight(40);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    m_icon = QPixmap(QStringLiteral(":/assets/NotepadAppList-32.png"));
}

void TitleBar::setTabs(const QVector<TabVisual>& tabs, int active) {
    m_tabs = tabs;
    m_active = active;
    computeLayout();
    update();
}

void TitleBar::setMaximized(bool maximized) {
    if (m_maximized != maximized) {
        m_maximized = maximized;
        update();
    }
}

void TitleBar::setSettingsMode(bool settings) {
    if (m_settingsMode != settings) {
        m_settingsMode = settings;
        m_hoverTab = -1;
        m_hoverClose = false;
        m_hoverPlus = false;
        m_hoverBack = false;
        update();
    }
}

void TitleBar::refreshTheme() {
    update();
}

QSize TitleBar::sizeHint() const {
    return QSize(800, 40);
}

void TitleBar::computeLayout() {
    const int n = static_cast<int>(m_tabs.size());
    const double captionArea = 138.0;
    const double rightLimit = width() - captionArea - 8.0;
    m_tabsStart = 40.0;
    const double avail = std::max(80.0, rightLimit - m_tabsStart);
    const double plusW = 32.0;
    if (n <= 0) {
        m_tabWidth = 200.0;
        m_plusX = m_tabsStart + 2.0;
        return;
    }
    m_tabWidth = 200.0;
    if (n * m_tabWidth + plusW + 4.0 > avail) {
        m_tabWidth = std::clamp((avail - plusW - 4.0) / n, 56.0, 200.0);
    }
    m_plusX = m_tabsStart + n * m_tabWidth + 4.0;
    if (m_plusX + plusW > rightLimit) {
        m_plusX = std::max(m_tabsStart, rightLimit - plusW);
    }
}

QRectF TitleBar::captionRect(int which) const {
    const double w = width();
    return QRectF(w - 46.0 * (3 - which), 0.0, 46.0, 32.0);
}

QRectF TitleBar::tabRect(int index) const {
    return QRectF(m_tabsStart + index * m_tabWidth + 1.0, 4.0, m_tabWidth - 2.0, 32.0);
}

QRectF TitleBar::tabCloseRect(int index) const {
    const QRectF r = tabRect(index);
    return QRectF(r.right() - 29.0, r.top() + 5.0, 24.0, 22.0);
}

QRectF TitleBar::plusRect() const {
    return QRectF(m_plusX, 4.0, 32.0, 32.0);
}

QRectF TitleBar::backRect() const {
    return QRectF(8.0, 4.0, 32.0, 32.0);
}

TitleBar::HitInfo TitleBar::hitAt(const QPoint& pos) const {
    for (int i = 0; i < 3; ++i) {
        if (captionRect(i).contains(pos)) {
            return {i == 0 ? Hit::Min : (i == 1 ? Hit::Max : Hit::Close), -1};
        }
    }
    if (m_settingsMode) {
        if (backRect().contains(pos)) {
            return {Hit::Back, -1};
        }
        return {Hit::Drag, -1};
    }
    for (int i = 0; i < m_tabs.size(); ++i) {
        const QRectF r = tabRect(i);
        if (r.contains(pos)) {
            if ((i == m_active || i == m_hoverTab) && tabCloseRect(i).contains(pos)) {
                return {Hit::TabClose, i};
            }
            return {Hit::Tab, i};
        }
    }
    if (plusRect().contains(pos)) {
        return {Hit::NewTab, -1};
    }
    if (pos.x() < m_tabsStart) {
        return {Hit::Drag, -1};
    }
    return {Hit::Drag, -1};
}

QColor TitleBar::captionForeground(int which) const {
    if (which == 2 && (m_hoverCaption == 2 || m_pressedCaption == 2)) {
        return QColor(Qt::white);
    }
    return m_colors->text;
}

void TitleBar::startMove(QMouseEvent* event) {
    QWindow* wh = window()->windowHandle();
    if (wh && wh->startSystemMove()) {
        return;
    }
    m_manualDrag = true;
    m_dragOffset = event->globalPosition().toPoint() - window()->frameGeometry().topLeft();
}

void TitleBar::paintEvent(QPaintEvent*) {
    computeLayout();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal radius = m_maximized ? 0.0 : 8.0;
    const QPainterPath clip = topRoundedPath(QRectF(0, 0, width(), height()), radius);
    p.setClipPath(clip);
    p.fillRect(rect(), m_colors->chrome);

    if (m_settingsMode) {
        if (m_hoverBack) {
            p.setPen(Qt::NoPen);
            p.setBrush(m_colors->hover);
            p.drawRoundedRect(backRect(), 4, 4);
        }
        drawIconGlyph(&p, backRect(), IconGlyph::Back, 14, m_colors->text);
        p.setFont(uiFont(20, QFont::DemiBold));
        p.setPen(m_colors->text);
        p.drawText(QRectF(48, 0, width() - 48 - 150, height()),
                   Qt::AlignVCenter | Qt::AlignLeft, Str::get(QStringLiteral("SettingHeader")));
    } else if (!m_icon.isNull()) {
        p.drawPixmap(QRectF(11, 11, 18, 18), m_icon, QRectF(m_icon.rect()));
    }

    if (!m_settingsMode) {
        const QFont tf = uiFont(12);
        const QFont tfActive = uiFont(12, QFont::DemiBold);
        const QFontMetrics tmf(tf);
        const QFontMetrics tmaf(tfActive);

        for (int i = 0; i < m_tabs.size(); ++i) {
            const QRectF r = tabRect(i);
            const bool active = (i == m_active);
            if (active) {
                paintRoundedRect(&p, r, 8.0, m_colors->tabActive, m_colors->tabBorder, 1.0);
            } else if (i == m_hoverTab) {
                paintRoundedRect(&p, r, 8.0, m_colors->hover, QColor(0, 0, 0, 0), 0);
            }
            const bool showClose = active || (i == m_hoverTab);
            const qreal textLeft = r.left() + 12.0;
            const qreal textRight = r.right() - (showClose ? 32.0 : 12.0);
            const QString label = (m_tabs[i].modified ? QStringLiteral("*") : QString()) +
                                  m_tabs[i].title;
            const QFont& f = active ? tfActive : tf;
            const QFontMetrics& fm = active ? tmaf : tmf;
            p.setFont(f);
            p.setPen(active ? m_colors->text : m_colors->textSecondary);
            p.drawText(QRectF(textLeft, r.top(), std::max(8.0, textRight - textLeft), r.height()),
                       Qt::AlignVCenter | Qt::AlignLeft,
                       fm.elidedText(label, Qt::ElideRight,
                                     static_cast<int>(std::max(8.0, textRight - textLeft))));

            if (showClose) {
                const QRectF cr = tabCloseRect(i);
                if (i == m_hoverTab && m_hoverClose) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(m_colors->hover);
                    p.drawRoundedRect(cr, 4, 4);
                }
                drawIconGlyph(&p, cr, IconGlyph::Close, 9,
                              active ? m_colors->text : m_colors->textSecondary);
            }
        }

        const QRectF pr = plusRect();
        if (m_hoverPlus) {
            p.setPen(Qt::NoPen);
            p.setBrush(m_colors->hover);
            p.drawRoundedRect(pr, 4, 4);
        }
        const QPointF pc = pr.center();
        p.setPen(QPen(m_colors->text, 1.3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(pc.x() - 5, pc.y()), QPointF(pc.x() + 5, pc.y()));
        p.drawLine(QPointF(pc.x(), pc.y() - 5), QPointF(pc.x(), pc.y() + 5));
    }

    // Window caption buttons.
    for (int i = 0; i < 3; ++i) {
        const QRectF r = captionRect(i);
        const bool hot = (m_hoverCaption == i);
        if (hot) {
            p.setPen(Qt::NoPen);
            p.setBrush(i == 2 ? (m_pressedCaption == 2 ? m_colors->closePressed : m_colors->closeHover)
                              : (m_pressedCaption == i ? m_colors->pressed : m_colors->hover));
            p.drawRect(r);
        }
        const QColor fg = captionForeground(i);
        const QPointF c = r.center();
        if (i == 0) {
            p.setPen(QPen(fg, 1.0));
            p.drawLine(QPointF(c.x() - 5, c.y() + 0.5), QPointF(c.x() + 5, c.y() + 0.5));
        } else if (i == 1) {
            p.setPen(QPen(fg, 1.0));
            p.setBrush(Qt::NoBrush);
            if (m_maximized) {
                p.drawRect(QRectF(c.x() - 3.5, c.y() - 5.5, 8.0, 8.0));
                p.fillRect(QRectF(c.x() - 5.5, c.y() - 2.5, 8.0, 8.0), m_colors->chrome);
                p.drawRect(QRectF(c.x() - 5.5, c.y() - 2.5, 8.0, 8.0));
            } else {
                p.drawRect(QRectF(c.x() - 5.0, c.y() - 5.0, 10.0, 10.0));
            }
        } else {
            drawIconGlyph(&p, r, IconGlyph::Close, 10, fg);
        }
    }
}

void TitleBar::mousePressEvent(QMouseEvent* event) {
    const QPoint pos = event->position().toPoint();
    if (event->button() == Qt::RightButton) {
        const HitInfo hit = hitAt(pos);
        if (hit.hit == Hit::Tab || hit.hit == Hit::TabClose) {
            emit tabContextMenuRequested(hit.index, event->globalPosition().toPoint());
            event->accept();
            return;
        }
    }
    if (event->button() == Qt::MiddleButton) {
        const HitInfo hit = hitAt(pos);
        if (hit.hit == Hit::Tab || hit.hit == Hit::TabClose) {
            emit tabCloseRequested(hit.index);
            event->accept();
            return;
        }
    }
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const HitInfo hit = hitAt(pos);
    switch (hit.hit) {
    case Hit::Min:
        m_pressedCaption = 0;
        update();
        emit minimizeRequested();
        return;
    case Hit::Max:
        m_pressedCaption = 1;
        update();
        emit maximizeRequested();
        return;
    case Hit::Close:
        m_pressedCaption = 2;
        update();
        emit closeRequested();
        return;
    case Hit::Back:
        emit backRequested();
        return;
    case Hit::NewTab:
        emit newTabRequested();
        return;
    case Hit::TabClose:
        emit tabCloseRequested(hit.index);
        return;
    case Hit::Tab:
        if (hit.index >= 0) {
            emit tabSelected(hit.index);
        }
        return;
    case Hit::Drag:
    case Hit::None:
    default:
        startMove(event);
        return;
    }
}

void TitleBar::mouseMoveEvent(QMouseEvent* event) {
    if (m_manualDrag && (event->buttons() & Qt::LeftButton)) {
        window()->move(event->globalPosition().toPoint() - m_dragOffset);
        return;
    }
    const QPoint pos = event->position().toPoint();
    const HitInfo hit = hitAt(pos);
    int newHoverTab = -1;
    bool newHoverClose = false;
    bool newHoverPlus = false;
    int newHoverCaption = -1;
    bool newHoverBack = false;
    switch (hit.hit) {
    case Hit::Tab:
        newHoverTab = hit.index;
        break;
    case Hit::TabClose:
        newHoverTab = hit.index;
        newHoverClose = true;
        break;
    case Hit::NewTab:
        newHoverPlus = true;
        break;
    case Hit::Min:
        newHoverCaption = 0;
        break;
    case Hit::Max:
        newHoverCaption = 1;
        break;
    case Hit::Close:
        newHoverCaption = 2;
        break;
    case Hit::Back:
        newHoverBack = true;
        break;
    default:
        break;
    }
    if (newHoverTab != m_hoverTab || newHoverClose != m_hoverClose ||
        newHoverPlus != m_hoverPlus || newHoverCaption != m_hoverCaption ||
        newHoverBack != m_hoverBack) {
        m_hoverTab = newHoverTab;
        m_hoverClose = newHoverClose;
        m_hoverPlus = newHoverPlus;
        m_hoverCaption = newHoverCaption;
        m_hoverBack = newHoverBack;
        update();
    }
}

void TitleBar::mouseReleaseEvent(QMouseEvent*) {
    m_manualDrag = false;
    if (m_pressedCaption != -1) {
        m_pressedCaption = -1;
        update();
    }
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    const HitInfo hit = hitAt(event->position().toPoint());
    if (hit.hit == Hit::Drag || hit.hit == Hit::None) {
        emit maximizeRequested();
    }
}

void TitleBar::leaveEvent(QEvent*) {
    if (m_hoverTab != -1 || m_hoverClose || m_hoverPlus || m_hoverCaption != -1 || m_hoverBack) {
        m_hoverTab = -1;
        m_hoverClose = false;
        m_hoverPlus = false;
        m_hoverCaption = -1;
        m_hoverBack = false;
        update();
    }
}

bool TitleBar::event(QEvent* e) {
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        const HitInfo hit = hitAt(he->pos());
        QString tip;
        if (hit.hit == Hit::NewTab) {
            tip = Str::get(QStringLiteral("TabViewAddTabTooltip")).replace(QStringLiteral("{}"),
                                                                          QStringLiteral("N"));
        } else if (hit.hit == Hit::TabClose) {
            tip = Str::get(QStringLiteral("TabViewItemCloseTooltip"));
        } else if (hit.hit == Hit::Back) {
            tip = Str::get(QStringLiteral("Back"));
        } else if (hit.hit == Hit::Tab && hit.index >= 0 && hit.index < m_tabs.size()) {
            tip = m_tabs[hit.index].title;
        }
        if (!tip.isEmpty()) {
            QToolTip::showText(he->globalPos(), tip, this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(e);
}

// --- MenuBarRow -------------------------------------------------------------

MenuBarRow::MenuBarRow(const ThemeColors* colors, QWidget* parent)
    : QWidget(parent), m_colors(colors) {
    m_labels = {Str::get(QStringLiteral("MenuFile")), Str::get(QStringLiteral("MenuEdit")),
                Str::get(QStringLiteral("MenuView"))};
    setFixedHeight(36);
    setMouseTracking(true);
}

void MenuBarRow::refreshTheme() {
    update();
}

QSize MenuBarRow::sizeHint() const {
    return QSize(800, 36);
}

QRectF MenuBarRow::itemRect(int index) const {
    const QFontMetrics fm(uiFont(13));
    qreal x = 8.0;
    for (int i = 0; i < index; ++i) {
        x += fm.horizontalAdvance(m_labels.at(i)) + 26.0;
    }
    return QRectF(x, 4.0, fm.horizontalAdvance(m_labels.at(index)) + 24.0, 28.0);
}

QRectF MenuBarRow::gearRect() const {
    return QRectF(width() - 40.0, 2.0, 32.0, 32.0);
}

int MenuBarRow::itemAt(const QPoint& pos) const {
    for (int i = 0; i < m_labels.size(); ++i) {
        if (itemRect(i).contains(pos)) {
            return i;
        }
    }
    return -1;
}

void MenuBarRow::setActiveMenu(int index) {
    if (m_active != index) {
        m_active = index;
        update();
    }
}

QPoint MenuBarRow::menuAnchor(int index) const {
    const QRectF r = itemRect(index);
    return mapToGlobal(QPoint(static_cast<int>(r.left()) + 4, static_cast<int>(r.bottom()) + 1));
}

void MenuBarRow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.fillRect(rect(), m_colors->chrome);

    const QFont f = uiFont(13);
    p.setFont(f);
    for (int i = 0; i < m_labels.size(); ++i) {
        const QRectF r = itemRect(i);
        if (i == m_active) {
            p.setPen(Qt::NoPen);
            p.setBrush(m_colors->pressed);
            p.drawRoundedRect(r, 4, 4);
        } else if (i == m_hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(m_colors->hover);
            p.drawRoundedRect(r, 4, 4);
        }
        p.setPen(m_colors->text);
        p.drawText(r, Qt::AlignCenter, m_labels.at(i));
    }

    const QRectF gr = gearRect();
    if (m_gearHover) {
        p.setPen(Qt::NoPen);
        p.setBrush(m_colors->hover);
        p.drawRoundedRect(gr, 4, 4);
    }
    drawIconGlyph(&p, gr, IconGlyph::Settings, 16, m_colors->text);
}

void MenuBarRow::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->position().toPoint();
    if (gearRect().contains(pos)) {
        emit settingsRequested();
        return;
    }
    const int idx = itemAt(pos);
    if (idx >= 0) {
        emit menuRequested(idx, menuAnchor(idx));
    }
}

void MenuBarRow::mouseMoveEvent(QMouseEvent* event) {
    const QPoint pos = event->position().toPoint();
    const bool gear = gearRect().contains(pos);
    const int idx = gear ? -1 : itemAt(pos);
    if (gear != m_gearHover) {
        m_gearHover = gear;
        update();
    }
    if (idx != m_hover) {
        m_hover = idx;
        update();
        if (m_active >= 0 && idx >= 0 && idx != m_active) {
            emit menuHovered(idx);
        }
    }
}

void MenuBarRow::leaveEvent(QEvent*) {
    if (m_hover != -1 || m_gearHover) {
        m_hover = -1;
        m_gearHover = false;
        update();
    }
}

bool MenuBarRow::event(QEvent* e) {
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        if (gearRect().contains(he->pos())) {
            QToolTip::showText(he->globalPos(), Str::get(QStringLiteral("SettingHeader")), this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(e);
}

// --- StatusBar --------------------------------------------------------------

StatusBar::StatusBar(const ThemeColors* colors, QWidget* parent)
    : QWidget(parent), m_colors(colors) {
    setFixedHeight(28);
}

void StatusBar::refreshTheme() {
    update();
}

QSize StatusBar::sizeHint() const {
    return QSize(800, 28);
}

void StatusBar::setInfo(int line, int col, int chars, int zoom, const QString& eol,
                        const QString& encoding) {
    if (m_line == line && m_col == col && m_chars == chars && m_zoom == zoom &&
        m_eol == eol && m_encoding == encoding) {
        return;
    }
    m_line = line;
    m_col = col;
    m_chars = chars;
    m_zoom = zoom;
    m_eol = eol;
    m_encoding = encoding;
    update();
}

void StatusBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const bool rounded = !(window() && (window()->isMaximized() || window()->isFullScreen()));
    const QPainterPath clip =
        bottomRoundedPath(QRectF(0, 0, width(), height()), rounded ? 8.0 : 0.0);
    p.setClipPath(clip);
    p.fillRect(rect(), m_colors->chrome);

    const QFont f = uiFont(12);
    p.setFont(f);
    p.setPen(m_colors->text);
    const QFontMetrics fm(f);
    const qreal ty = (height() - fm.height()) / 2.0;

    const QString left = QStringLiteral(" Ln %1, Col %2").arg(m_line).arg(m_col);
    p.drawText(QPointF(12.0, ty + fm.ascent()), left);
    const qreal leftW = fm.horizontalAdvance(left);
    const QString chars = (m_chars == 1)
                              ? QStringLiteral("1 character")
                              : QStringLiteral("%1 characters").arg(m_chars);
    p.drawText(QPointF(12.0 + leftW + 18.0, ty + fm.ascent()), chars);

    const QStringList rightItems = {
        QStringLiteral(" %1%").arg(m_zoom),
        m_eol,
        m_encoding,
    };
    qreal x = width() - 14.0;
    for (int i = rightItems.size() - 1; i >= 0; --i) {
        const QString& item = rightItems.at(i);
        const qreal w = fm.horizontalAdvance(item);
        x -= w;
        p.drawText(QPointF(x, ty + fm.ascent()), item);
        x -= 16.0;
    }
}

// --- EditorContainer --------------------------------------------------------

EditorContainer::EditorContainer(const ThemeColors* colors, QWidget* parent)
    : QWidget(parent), m_colors(colors) {
    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("editorStack"));
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(m_stack);
}

void EditorContainer::setFindPanel(QWidget* panel) {
    m_findPanel = panel;
    if (panel) {
        panel->setParent(this);
        panel->hide();
    }
}

void EditorContainer::positionFindPanel() {
    if (!m_findPanel) {
        return;
    }
    const int w = m_findPanel->width();
    const int h = m_findPanel->height();
    m_findPanel->move(std::max(8, width() - w - 20), 12);
    m_findPanel->setFixedSize(w, h);
}

void EditorContainer::refreshTheme() {
    update();
}

void EditorContainer::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), m_colors->editor);
}

void EditorContainer::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    positionFindPanel();
}
