#include "notepadwindow.h"
#include "controls.h"
#include "editor.h"
#include "findpanel.h"
#include "fonts.h"
#include "icons.h"
#include "settings.h"
#include "uistrings.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPageSetupDialog>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcess>
#include <QPushButton>
#include <QRegion>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QStyleHints>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace {

constexpr int kCornerRadius = 8;
constexpr qint64 kMaxFileSize = 64LL * 1024 * 1024;

// Resource strings use .NET-style placeholders ("{}{} - Notepad",
// "{} ({}){}"), not QString::arg's %1. Fill them left to right.
QString fillBraces(QString pattern, std::initializer_list<QString> values) {
    for (const QString& value : values) {
        const int pos = pattern.indexOf(QStringLiteral("{}"));
        if (pos < 0) {
            break;
        }
        pattern.replace(pos, 2, value);
    }
    return pattern;
}

const QStringList& installedFamilies() {
    static QStringList families;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        families = QFontDatabase::families();
    }
    return families;
}

QString decodeUtf16(const QByteArray& bytes, bool littleEndian, int offset) {
    const int count = std::max(0, static_cast<int>(bytes.size()) - offset) / 2;
    QString out;
    out.resize(count);
    QChar* dst = out.data();
    const auto* src = reinterpret_cast<const uchar*>(bytes.constData()) + offset;
    for (int i = 0; i < count; ++i) {
        const ushort lo = src[2 * i];
        const ushort hi = src[2 * i + 1];
        const ushort unit = littleEndian ? static_cast<ushort>(lo | (hi << 8))
                                         : static_cast<ushort>((lo << 8) | hi);
        dst[i] = QChar(unit);
    }
    return out;
}

QByteArray encodeUtf16(const QString& text, bool littleEndian) {
    QByteArray out;
    out.reserve(2 + text.size() * 2);
    const char bomLe[2] = {static_cast<char>(0xFF), static_cast<char>(0xFE)};
    const char bomBe[2] = {static_cast<char>(0xFE), static_cast<char>(0xFF)};
    out.append(littleEndian ? bomLe : bomBe, 2);
    for (QChar ch : text) {
        const ushort unit = ch.unicode();
        const char lo = static_cast<char>(unit & 0xFF);
        const char hi = static_cast<char>((unit >> 8) & 0xFF);
        out.append(littleEndian ? lo : hi);
        out.append(littleEndian ? hi : lo);
    }
    return out;
}

class BorderOverlay : public QWidget {
public:
    BorderOverlay(const ThemeColors* colors, QWidget* parent)
        : QWidget(parent), m_colors(colors) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFocusPolicy(Qt::NoFocus);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (window()->isMaximized() || window()->isFullScreen()) {
            return;
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath path;
        path.addRoundedRect(QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0), 8.0, 8.0);
        p.setPen(QPen(m_colors->windowBorder, 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }

private:
    const ThemeColors* m_colors = nullptr;
};

class ResizeHandle : public QWidget {
public:
    ResizeHandle(Qt::Edges edges, Qt::CursorShape cursor, QWidget* parent)
        : QWidget(parent), m_edges(edges) {
        setCursor(cursor);
        setAttribute(Qt::WA_TranslucentBackground, true);
    }

protected:
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) {
            QWidget::mousePressEvent(event);
            return;
        }
        QWindow* wh = window()->windowHandle();
        if (wh && wh->startSystemResize(m_edges)) {
            event->accept();
            return;
        }
        m_manual = true;
        m_startGlobal = event->globalPosition().toPoint();
        m_startGeom = window()->geometry();
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (!m_manual || !(event->buttons() & Qt::LeftButton)) {
            return;
        }
        const QPoint d = event->globalPosition().toPoint() - m_startGlobal;
        QRect g = m_startGeom;
        const int minW = window()->minimumWidth();
        const int minH = window()->minimumHeight();
        if (m_edges & Qt::LeftEdge) {
            g.setLeft(std::min(g.left() + d.x(), g.right() - minW + 1));
        }
        if (m_edges & Qt::RightEdge) {
            g.setRight(std::max(g.right() + d.x(), g.left() + minW - 1));
        }
        if (m_edges & Qt::TopEdge) {
            g.setTop(std::min(g.top() + d.y(), g.bottom() - minH + 1));
        }
        if (m_edges & Qt::BottomEdge) {
            g.setBottom(std::max(g.bottom() + d.y(), g.top() + minH - 1));
        }
        window()->setGeometry(g);
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        m_manual = false;
        QWidget::mouseReleaseEvent(event);
    }

private:
    Qt::Edges m_edges;
    bool m_manual = false;
    QPoint m_startGlobal;
    QRect m_startGeom;
};

} // namespace

NotepadWindow::NotepadWindow(QWidget* parent) : QWidget(parent) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setWindowTitle(Str::get(QStringLiteral("WindowTitle")));
    setWindowIcon(QIcon(QStringLiteral(":/assets/NotepadAppList-48.png")));
    setMinimumSize(480, 320);
    resize(1000, 700);
    setMouseTracking(true);

    loadSettings();
    m_colors = makeTheme(m_themeMode);

    setupUi();
    setupShortcuts();
    applyTheme();

    m_printer = std::make_unique<QPrinter>(QPrinter::HighResolution);

    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
            [this](Qt::ColorScheme) {
                if (m_themeMode == ThemeMode::System) {
                    applyTheme();
                }
            });

    newTab();
}

NotepadWindow::~NotepadWindow() = default;

void NotepadWindow::setupUi() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_titleBar = new TitleBar(&m_colors, this);
    m_menuBar = new MenuBarRow(&m_colors, this);
    m_centerStack = new QStackedWidget(this);
    m_editorContainer = new EditorContainer(&m_colors, m_centerStack);
    m_centerStack->addWidget(m_editorContainer);
    m_findPanel = new FindReplacePanel(&m_colors, m_editorContainer);
    m_editorContainer->setFindPanel(m_findPanel);
    m_statusBar = new StatusBar(&m_colors, this);

    layout->addWidget(m_titleBar);
    layout->addWidget(m_menuBar);
    layout->addWidget(m_centerStack, 1);
    layout->addWidget(m_statusBar);

    connect(m_titleBar, &TitleBar::newTabRequested, this, &NotepadWindow::newTab);
    connect(m_titleBar, &TitleBar::tabSelected, this, &NotepadWindow::selectTab);
    connect(m_titleBar, &TitleBar::tabCloseRequested, this, &NotepadWindow::closeTab);
    connect(m_titleBar, &TitleBar::tabContextMenuRequested, this,
            &NotepadWindow::showTabContextMenu);
    connect(m_titleBar, &TitleBar::minimizeRequested, this, &QWidget::showMinimized);
    connect(m_titleBar, &TitleBar::maximizeRequested, this, [this]() {
        if (isMaximized()) {
            showNormal();
        } else {
            showMaximized();
        }
    });
    connect(m_titleBar, &TitleBar::closeRequested, this, &QWidget::close);
    connect(m_titleBar, &TitleBar::backRequested, this, &NotepadWindow::closeSettings);

    connect(m_menuBar, &MenuBarRow::menuRequested, this, &NotepadWindow::openMenu);
    connect(m_menuBar, &MenuBarRow::menuHovered, this, [this](int index) {
        if (m_menuIndex >= 0 && index != m_menuIndex) {
            openMenu(index, m_menuBar->menuAnchor(index));
        }
    });
    connect(m_menuBar, &MenuBarRow::settingsRequested, this,
            [this]() { openSettings(false); });

    connect(m_findPanel, &FindReplacePanel::closed, this, [this]() {
        if (auto* ed = currentEditor()) {
            ed->setFocus(Qt::OtherFocusReason);
        }
    });

    const Qt::Edges edgeSpecs[8] = {
        Qt::TopEdge, Qt::BottomEdge, Qt::LeftEdge, Qt::RightEdge,
        Qt::LeftEdge | Qt::TopEdge, Qt::RightEdge | Qt::TopEdge,
        Qt::LeftEdge | Qt::BottomEdge, Qt::RightEdge | Qt::BottomEdge,
    };
    const Qt::CursorShape cursors[8] = {
        Qt::SizeVerCursor, Qt::SizeVerCursor, Qt::SizeHorCursor, Qt::SizeHorCursor,
        Qt::SizeFDiagCursor, Qt::SizeBDiagCursor, Qt::SizeBDiagCursor, Qt::SizeFDiagCursor,
    };
    for (int i = 0; i < 8; ++i) {
        auto* handle = new ResizeHandle(edgeSpecs[i], cursors[i], this);
        handle->hide();
        m_resizeHandles.append(handle);
    }

    auto* border = new BorderOverlay(&m_colors, this);
    border->setObjectName(QStringLiteral("borderOverlay"));
    border->setGeometry(rect());
    border->raise();
    m_borderOverlay = border;
}

void NotepadWindow::setupShortcuts() {
    // Menu labels come from data/notepad_en.json. The package contains literal
    // values only for ZoomInShortcutKey/ZoomOutShortcutKey (and AcceleratorDel);
    // the remaining bindings are the conventional Windows Notepad shortcuts.
    auto bind = [this](const char* seq, std::function<void()> fn) {
        auto* shortcut = new QShortcut(QKeySequence(QString::fromLatin1(seq)), this);
        shortcut->setContext(Qt::WindowShortcut);
        connect(shortcut, &QShortcut::activated, this, std::move(fn));
    };

    bind("Ctrl+N", [this]() { newTab(); });
    bind("Ctrl+T", [this]() { newTab(); });
    bind("Ctrl+Shift+N", [this]() { newWindow(); });
    bind("Ctrl+O", [this]() { openFileDialog(); });
    bind("Ctrl+S", [this]() { saveCurrent(false); });
    bind("Ctrl+Shift+S", [this]() { saveCurrent(true); });
    bind("Ctrl+P", [this]() { printDocument(); });
    bind("Ctrl+W", [this]() { closeTab(m_current); });

    bind("Ctrl+F", [this]() { openFindDialog(false); });
    bind("Ctrl+H", [this]() { openFindDialog(true); });
    bind("F3", [this]() { findAgain(false); });
    bind("Shift+F3", [this]() { findAgain(true); });
    bind("Ctrl+G", [this]() { goToLine(); });
    bind("F5", [this]() { editTimeDate(); });

    bind("Ctrl++", [this]() { zoomBy(10); });
    bind("Ctrl+=", [this]() { zoomBy(10); });
    bind("Ctrl+Shift+=", [this]() { zoomBy(10); });
    bind("Ctrl+-", [this]() { zoomBy(-10); });
    bind("Ctrl+0", [this]() { resetZoom(); });

    bind("Ctrl+Tab", [this]() {
        if (m_settingsOpen || m_docs.isEmpty()) {
            return;
        }
        selectTab((m_current + 1) % m_docs.size());
    });
    bind("Ctrl+Shift+Tab", [this]() {
        if (m_settingsOpen || m_docs.isEmpty()) {
            return;
        }
        selectTab((m_current - 1 + m_docs.size()) % m_docs.size());
    });

    bind("Alt+F", [this]() {
        if (!m_settingsOpen && !m_dialogActive) {
            openMenu(0, m_menuBar->menuAnchor(0));
        }
    });
    bind("Alt+E", [this]() {
        if (!m_settingsOpen && !m_dialogActive) {
            openMenu(1, m_menuBar->menuAnchor(1));
        }
    });
    bind("Alt+V", [this]() {
        if (!m_settingsOpen && !m_dialogActive) {
            openMenu(2, m_menuBar->menuAnchor(2));
        }
    });
}

void NotepadWindow::loadSettings() {
    QSettings s;
    s.beginGroup(QStringLiteral("Notepad"));
    const int mode = s.value(QStringLiteral("themeMode"), static_cast<int>(ThemeMode::System)).toInt();
    m_themeMode = mode == static_cast<int>(ThemeMode::Light)
                      ? ThemeMode::Light
                      : (mode == static_cast<int>(ThemeMode::Dark) ? ThemeMode::Dark
                                                                   : ThemeMode::System);
    QString family = s.value(QStringLiteral("fontFamily")).toString();
    if (family.isEmpty() || !installedFamilies().contains(family)) {
        family = resolveDefaultFontFamily();
    }
    m_fontFamily = family;
    m_fontStyle = std::clamp(s.value(QStringLiteral("fontStyle"), 0).toInt(), 0, 3);
    m_fontPointSize =
        std::clamp(s.value(QStringLiteral("fontPointSize"), 11).toInt(), 4, 200);
    m_wordWrap = s.value(QStringLiteral("wordWrap"), false).toBool();
    m_showStatusBar = s.value(QStringLiteral("showStatusBar"), true).toBool();
    m_recentFiles = s.value(QStringLiteral("recentFiles")).toStringList();
    s.endGroup();
}

void NotepadWindow::saveSettings() {
    QSettings s;
    s.beginGroup(QStringLiteral("Notepad"));
    s.setValue(QStringLiteral("themeMode"), static_cast<int>(m_themeMode));
    s.setValue(QStringLiteral("fontFamily"), m_fontFamily);
    s.setValue(QStringLiteral("fontStyle"), m_fontStyle);
    s.setValue(QStringLiteral("fontPointSize"), m_fontPointSize);
    s.setValue(QStringLiteral("wordWrap"), m_wordWrap);
    s.setValue(QStringLiteral("showStatusBar"), m_showStatusBar);
    s.setValue(QStringLiteral("recentFiles"), m_recentFiles);
    s.endGroup();
}

QString NotepadWindow::resolveDefaultFontFamily() const {
    const QStringList prefs = {QStringLiteral("Consolas"), QStringLiteral("Cascadia Mono"),
                               QStringLiteral("Menlo"), QStringLiteral("Monaco"),
                               QStringLiteral("SF Mono"), QStringLiteral("DejaVu Sans Mono"),
                               QStringLiteral("Liberation Mono"),
                               QStringLiteral("Noto Sans Mono")};
    const QStringList& fams = installedFamilies();
    for (const QString& pref : prefs) {
        if (fams.contains(pref)) {
            return pref;
        }
    }
    return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
}

void NotepadWindow::applyTheme() {
    m_colors = makeTheme(m_themeMode);
    setStyleSheet(buildStyleSheet(m_colors));
    if (m_titleBar) {
        m_titleBar->refreshTheme();
    }
    if (m_menuBar) {
        m_menuBar->refreshTheme();
    }
    if (m_editorContainer) {
        m_editorContainer->refreshTheme();
    }
    if (m_statusBar) {
        m_statusBar->refreshTheme();
    }
    if (m_findPanel) {
        m_findPanel->refreshTheme();
    }
    if (m_settingsPage) {
        m_settingsPage->refreshTheme();
    }
    const QList<QWidget*> children = findChildren<QWidget*>();
    for (QWidget* w : children) {
        w->update();
    }
    update();
}

void NotepadWindow::setThemeMode(ThemeMode mode) {
    if (mode != ThemeMode::Light && mode != ThemeMode::Dark) {
        mode = ThemeMode::System;
    }
    if (m_themeMode == mode) {
        return;
    }
    m_themeMode = mode;
    applyTheme();
    saveSettings();
}

void NotepadWindow::applyEditorFont(int index) {
    if (index < 0 || index >= m_docs.size()) {
        return;
    }
    Document& doc = m_docs[index];
    Editor* ed = doc.editor;
    if (!ed) {
        return;
    }
    QStringList families;
    families << m_fontFamily;
    const QStringList fallbacks = {
        QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"),
        QStringLiteral("Menlo"), QStringLiteral("Monaco"),
        QStringLiteral("SF Mono"), QStringLiteral("DejaVu Sans Mono")};
    for (const QString& fallback : fallbacks) {
        if (fallback != m_fontFamily) {
            families << fallback;
        }
    }
    QFont f;
    f.setFamilies(families);
    f.setPointSizeF(std::max(1.0, m_fontPointSize * (doc.zoom / 100.0)));
    f.setBold(m_fontStyle == StyleBold || m_fontStyle == StyleBoldItalic);
    f.setItalic(m_fontStyle == StyleItalic || m_fontStyle == StyleBoldItalic);
    ed->setFont(f);
    const QFontMetricsF fm(f);
    ed->setTabStopDistance(fm.horizontalAdvance(QLatin1Char(' ')) * 8.0);
    ed->setLineWrapMode(m_wordWrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
}

void NotepadWindow::applyAllEditorFonts() {
    for (int i = 0; i < m_docs.size(); ++i) {
        applyEditorFont(i);
    }
}

QString NotepadWindow::displayNameFor(const Document& doc) const {
    if (doc.filePath.isEmpty()) {
        return doc.untitled.isEmpty() ? Str::get(QStringLiteral("Untitled")) : doc.untitled;
    }
    return QFileInfo(doc.filePath).fileName();
}

bool NotepadWindow::isPristine(const Document& doc) const {
    return doc.filePath.isEmpty() && !doc.editor->document()->isModified() &&
           doc.editor->document()->isEmpty();
}

NotepadWindow::Document* NotepadWindow::currentDoc() {
    return (m_current >= 0 && m_current < m_docs.size()) ? &m_docs[m_current] : nullptr;
}

const NotepadWindow::Document* NotepadWindow::currentDoc() const {
    return (m_current >= 0 && m_current < m_docs.size()) ? &m_docs[m_current] : nullptr;
}

Editor* NotepadWindow::currentEditor() {
    Document* doc = currentDoc();
    return doc ? doc->editor : nullptr;
}

int NotepadWindow::addDocument(const QString& text, const QString& filePath, Encoding encoding,
                               Eol eol, const QString& untitled) {
    auto* ed = new Editor(m_editorContainer->stack());
    ed->setPlainText(text);
    ed->document()->setModified(false);
    ed->moveCursor(QTextCursor::Start);

    Document doc;
    doc.editor = ed;
    doc.filePath = filePath;
    doc.untitled = untitled;
    doc.encoding = encoding;
    doc.eol = eol;
    doc.zoom = 100;
    const int index = m_docs.size();
    m_docs.append(doc);
    m_editorContainer->stack()->addWidget(ed);
    applyEditorFont(index);

    connect(ed, &QPlainTextEdit::cursorPositionChanged, this, [this, ed]() {
        if (ed == currentEditor()) {
            updateStatus();
        }
    });
    connect(ed, &QPlainTextEdit::selectionChanged, this, [this, ed]() {
        if (ed == currentEditor()) {
            updateStatus();
        }
    });
    connect(ed, &QPlainTextEdit::textChanged, this, [this, ed]() {
        if (ed == currentEditor()) {
            updateStatus();
        }
    });
    connect(ed->document(), &QTextDocument::modificationChanged, this, [this, ed](bool) {
        if (ed == currentEditor()) {
            updateTitle();
        }
        refreshTabs();
    });
    connect(ed, &Editor::contextMenuRequested, this, &NotepadWindow::showContextMenu);
    return index;
}

void NotepadWindow::selectTab(int index) {
    if (index < 0 || index >= m_docs.size()) {
        return;
    }
    m_current = index;
    m_editorContainer->stack()->setCurrentWidget(m_docs[index].editor);
    if (m_findPanel) {
        m_findPanel->setEditor(m_docs[index].editor);
    }
    refreshTabs();
    updateTitle();
    updateStatus();
    if (!m_settingsOpen && m_docs[index].editor) {
        m_docs[index].editor->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::refreshTabs() {
    QVector<TabVisual> tabs;
    tabs.reserve(m_docs.size());
    for (const Document& doc : m_docs) {
        TabVisual t;
        t.title = displayNameFor(doc);
        t.modified = doc.editor && doc.editor->document()->isModified();
        tabs.append(t);
    }
    m_titleBar->setTabs(tabs, m_current);
}

void NotepadWindow::updateTitle() {
    if (m_settingsOpen) {
        setWindowTitle(Str::get(QStringLiteral("SettingHeader")) + QStringLiteral(" - ") +
                       Str::get(QStringLiteral("WindowTitle")));
        return;
    }
    Document* doc = currentDoc();
    if (!doc) {
        setWindowTitle(Str::get(QStringLiteral("WindowTitle")));
        return;
    }
    QString name = displayNameFor(*doc);
    const QString marker =
        (doc->editor && doc->editor->document()->isModified()) ? QStringLiteral("*") : QString();
    const QString pattern = Str::get(QStringLiteral("TitleBar"));
    if (!pattern.isEmpty()) {
        setWindowTitle(fillBraces(pattern, {marker, name}));
    } else {
        setWindowTitle(marker + name + QStringLiteral(" - ") +
                       Str::get(QStringLiteral("WindowTitle")));
    }
}

void NotepadWindow::updateStatus() {
    Document* doc = currentDoc();
    if (!doc || !doc->editor) {
        return;
    }
    const QTextCursor c = doc->editor->textCursor();
    const int line = c.blockNumber() + 1;
    const int col = c.positionInBlock() + 1;
    const int chars = std::max(0, doc->editor->document()->characterCount() - 1);
    m_statusBar->setInfo(line, col, chars, doc->zoom, eolLabel(doc->eol),
                         encodingLabel(doc->encoding));
}

QString NotepadWindow::eolLabel(Eol eol) {
    switch (eol) {
    case Eol::Lf:
        return Str::get(QStringLiteral("StatusBarLineEndingsLF"));
    case Eol::Cr:
        return Str::get(QStringLiteral("StatusBarLineEndingsCR"));
    case Eol::Crlf:
    default:
        return Str::get(QStringLiteral("StatusBarLineEndingsCRLF"));
    }
}

QString NotepadWindow::encodingLabel(Encoding encoding) {
    switch (encoding) {
    case Encoding::Utf8Bom:
        return Str::get(QStringLiteral("FileTypeUTF8WithBOM"));
    case Encoding::Utf16LE:
        return Str::get(QStringLiteral("FileTypeUnicode"));
    case Encoding::Utf16BE:
        return Str::get(QStringLiteral("FileTypeUnicodeBigEndian"));
    case Encoding::Ansi:
        return Str::get(QStringLiteral("FileTypeANSI"));
    case Encoding::Utf8:
    default:
        return Str::get(QStringLiteral("FileTypeUTF8"));
    }
}

// --- File operations --------------------------------------------------------

void NotepadWindow::newTab() {
    if (m_dialogActive) {
        return;
    }
    if (m_settingsOpen) {
        closeSettings();
    }
    QString title;
    const QString baseTitle = Str::get(QStringLiteral("Untitled"));
    for (int n = 1;; ++n) {
        title = n == 1 ? baseTitle
                       : fillBraces(Str::get(QStringLiteral("FileNameWithAutoCounterFmt")),
                                    {baseTitle, QString::number(n), QString()});
        bool exists = false;
        for (const Document& doc : m_docs) {
            if (doc.filePath.isEmpty() && doc.untitled == title) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            break;
        }
    }
    const int index = addDocument(QString(), QString(), Encoding::Utf8, Eol::Crlf, title);
    selectTab(index);
}

void NotepadWindow::newWindow() {
    if (m_dialogActive) {
        return;
    }
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QStringList());
}

void NotepadWindow::openPaths(const QStringList& paths) {
    for (const QString& p : paths) {
        if (!p.isEmpty()) {
            openPath(p, true);
        }
    }
}

NotepadWindow::DecodedFile NotepadWindow::readFileForOpen(const QString& absolutePath) {
    DecodedFile result;
    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly)) {
        showMessage(Str::get(QStringLiteral("WindowTitle")),
                    QStringLiteral("Cannot open \"%1\".").arg(absolutePath));
        return result;
    }
    if (file.size() > kMaxFileSize) {
        showMessage(Str::get(QStringLiteral("WindowTitle")),
                    Str::get(QStringLiteral("FileTooLarge"))
                        .replace(QStringLiteral("%%"), QFileInfo(absolutePath).fileName()));
        return result;
    }
    const QByteArray raw = file.readAll();
    const auto* d = reinterpret_cast<const uchar*>(raw.constData());
    const qsizetype n = raw.size();
    QString text;
    Encoding enc = Encoding::Utf8;

    if (n >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF) {
        enc = Encoding::Utf8Bom;
        QStringDecoder decoder(QStringDecoder::Utf8);
        text = decoder(QByteArrayView(raw.constData() + 3, n - 3));
    } else if (n >= 2 && d[0] == 0xFF && d[1] == 0xFE) {
        enc = Encoding::Utf16LE;
        text = decodeUtf16(raw, true, 2);
    } else if (n >= 2 && d[0] == 0xFE && d[1] == 0xFF) {
        enc = Encoding::Utf16BE;
        text = decodeUtf16(raw, false, 2);
    } else {
        QStringDecoder decoder(QStringDecoder::Utf8);
        text = decoder(QByteArrayView(raw.constData(), n));
        if (decoder.hasError()) {
            enc = Encoding::Ansi;
            text = QString::fromLatin1(raw);
        }
    }

    int crlf = 0;
    int lf = 0;
    int cr = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch == QLatin1Char('\r')) {
            if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n')) {
                ++crlf;
                ++i;
            } else {
                ++cr;
            }
        } else if (ch == QLatin1Char('\n')) {
            ++lf;
        }
    }
    Eol eol = Eol::Crlf;
    if (crlf >= lf && crlf >= cr) {
        eol = Eol::Crlf;
    } else if (lf >= cr) {
        eol = Eol::Lf;
    } else {
        eol = Eol::Cr;
    }
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    result.ok = true;
    result.text = text;
    result.encoding = enc;
    result.eol = eol;
    return result;
}

bool NotepadWindow::openPath(const QString& path, bool reuseEmptyTab) {
    if (m_dialogActive) {
        return false;
    }
    const QFileInfo fi(path);
    const QString abs = fi.absoluteFilePath();
    const bool exists = fi.exists() && fi.isFile();
    DecodedFile loaded;
    if (exists) {
        loaded = readFileForOpen(abs);
        if (!loaded.ok) {
            return false;
        }
    } else {
        loaded.ok = true;
        loaded.encoding = Encoding::Utf8;
        loaded.eol = Eol::Crlf;
    }

    int idx = -1;
    if (reuseEmptyTab && m_current >= 0 && m_current < m_docs.size() &&
        isPristine(m_docs[m_current])) {
        idx = m_current;
    } else {
        idx = addDocument(QString(), QString(), Encoding::Utf8, Eol::Crlf, QString());
    }
    Document& doc = m_docs[idx];
    doc.filePath = abs;
    doc.encoding = loaded.encoding;
    doc.eol = loaded.eol;
    doc.zoom = 100;
    doc.editor->setPlainText(loaded.text);
    doc.editor->document()->setModified(false);
    doc.editor->moveCursor(QTextCursor::Start);
    applyEditorFont(idx);
    if (exists) {
        addRecentFile(abs);
    }
    if (m_settingsOpen) {
        closeSettings();
    }
    selectTab(idx);
    refreshTabs();
    updateTitle();
    updateStatus();
    return true;
}

void NotepadWindow::openFileDialog() {
    if (m_dialogActive) {
        return;
    }
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty() || !QDir(dir).exists()) {
        dir = QDir::homePath();
    }
    if (Document* doc = currentDoc(); doc && !doc->filePath.isEmpty()) {
        dir = QFileInfo(doc->filePath).absolutePath();
    }
    const QString filters = Str::get(QStringLiteral("FileOpenTextFileFilter")) +
                            QStringLiteral(";;") +
                            Str::get(QStringLiteral("FileOpenMDFileFilter")) +
                            QStringLiteral(";;") +
                            Str::get(QStringLiteral("FileOpenAllFilesFilter")) +
                            QStringLiteral("(*)");
    const bool prev = m_dialogActive;
    m_dialogActive = true;
    const QStringList files = QFileDialog::getOpenFileNames(
        this, Str::get(QStringLiteral("FileOpenDialogTitle")), dir, filters);
    m_dialogActive = prev;
    if (files.isEmpty()) {
        return;
    }
    for (const QString& f : files) {
        openPath(f, true);
    }
}

int NotepadWindow::promptDialog(const QString& title, QWidget* content,
                                QVector<DialogButton> buttons,
                                std::function<bool()> validator) {
    const bool prev = m_dialogActive;
    m_dialogActive = true;
    ContentDialog dlg(this, &m_colors, title, content, std::move(buttons), std::move(validator));
    const int res = dlg.exec();
    m_dialogActive = prev;
    raise();
    activateWindow();
    return res;
}

int NotepadWindow::promptSaveChanges(const QString& displayName) {
    auto* label = new QLabel(
        Str::get(QStringLiteral("SaveChangesPrompt")).arg(displayName));
    label->setWordWrap(true);
    QVector<DialogButton> buttons = {
        {Str::get(QStringLiteral("SavePromptSaveButton")), true, false},
        {Str::get(QStringLiteral("SavePromptDontSaveButton")), false, false},
        {Str::get(QStringLiteral("CancelText")), false, true},
    };
    return promptDialog(Str::get(QStringLiteral("WindowTitle")), label, buttons);
}

bool NotepadWindow::saveDocument(int index, bool saveAs) {
    if (index < 0 || index >= m_docs.size() || m_dialogActive) {
        return false;
    }
    Document& doc = m_docs[index];
    QString target = doc.filePath;
    if (saveAs || target.isEmpty()) {
        const QString initialName =
            target.isEmpty()
                ? (displayNameFor(doc) + QStringLiteral(".txt"))
                : QFileInfo(target).fileName();
        QString dir = target.isEmpty()
                          ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                          : QFileInfo(target).absolutePath();
        if (dir.isEmpty() || !QDir(dir).exists()) {
            dir = QDir::homePath();
        }
        const QString suggested = QDir(dir).filePath(initialName);
        const QString filters = Str::get(QStringLiteral("FileOpenTextFileFilter")) +
                                QStringLiteral(";;") +
                                Str::get(QStringLiteral("FileOpenMDFileFilter")) +
                                QStringLiteral(";;") +
                                Str::get(QStringLiteral("FileOpenAllFilesFilter")) +
                                QStringLiteral("(*)");
        const bool prev = m_dialogActive;
        m_dialogActive = true;
        target = QFileDialog::getSaveFileName(this, Str::get(QStringLiteral("FileSaveDialogTitle")),
                                              suggested, filters);
        m_dialogActive = prev;
        if (target.isEmpty()) {
            if (auto* e = currentEditor()) {
                e->setFocus(Qt::OtherFocusReason);
            }
            return false;
        }
        if (QFileInfo(target).suffix().isEmpty()) {
            target += QStringLiteral(".txt");
        }
    }

    QString text = doc.editor->toPlainText();
    if (doc.eol == Eol::Crlf) {
        text.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
    } else if (doc.eol == Eol::Cr) {
        text.replace(QLatin1Char('\n'), QStringLiteral("\r"));
    }
    QByteArray bytes;
    switch (doc.encoding) {
    case Encoding::Utf8Bom:
        bytes = QByteArray("\xEF\xBB\xBF", 3) + text.toUtf8();
        break;
    case Encoding::Utf16LE:
        bytes = encodeUtf16(text, true);
        break;
    case Encoding::Utf16BE:
        bytes = encodeUtf16(text, false);
        break;
    case Encoding::Ansi:
        bytes = text.toLatin1();
        break;
    case Encoding::Utf8:
    default:
        bytes = text.toUtf8();
        break;
    }

    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) {
        showMessage(Str::get(QStringLiteral("WindowTitle")),
                    QStringLiteral("Cannot save \"%1\".").arg(target));
        return false;
    }
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        showMessage(Str::get(QStringLiteral("WindowTitle")),
                    QStringLiteral("Cannot save \"%1\".").arg(target));
        return false;
    }
    doc.filePath = QFileInfo(target).absoluteFilePath();
    doc.editor->document()->setModified(false);
    addRecentFile(doc.filePath);
    refreshTabs();
    updateTitle();
    updateStatus();
    return true;
}

bool NotepadWindow::saveCurrent(bool saveAs) {
    if (m_dialogActive) {
        return false;
    }
    return saveDocument(m_current, saveAs);
}

void NotepadWindow::saveAll() {
    if (m_dialogActive) {
        return;
    }
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs[i].editor->document()->isModified()) {
            if (!saveDocument(i, false)) {
                return;
            }
        }
    }
}

void NotepadWindow::closeTab(int index) {
    if (m_dialogActive || index < 0 || index >= m_docs.size()) {
        return;
    }
    if (m_docs[index].editor->document()->isModified()) {
        if (index != m_current) {
            selectTab(index);
        }
        const QString name = displayNameFor(m_docs[index]);
        const int res = promptSaveChanges(name);
        if (res == 2 || res < 0) {
            return;
        }
        if (res == 0) {
            if (!saveDocument(index, false)) {
                return;
            }
        }
    }
    removeTab(index);
}

void NotepadWindow::removeTab(int index) {
    if (index < 0 || index >= m_docs.size()) {
        return;
    }
    Editor* ed = m_docs[index].editor;
    m_docs.removeAt(index);
    if (m_findPanel) {
        m_findPanel->setEditor(nullptr);
    }
    if (ed) {
        m_editorContainer->stack()->removeWidget(ed);
        ed->deleteLater();
    }
    if (m_docs.isEmpty()) {
        m_current = -1;
        refreshTabs();
        updateTitle();
        close();
        return;
    }
    const int next = std::min(index, static_cast<int>(m_docs.size()) - 1);
    m_current = -1;
    selectTab(next);
}

void NotepadWindow::closeOtherTabs(int keepIndex) {
    if (keepIndex < 0 || keepIndex >= m_docs.size()) {
        return;
    }
    QVector<Editor*> targets;
    for (int i = 0; i < m_docs.size(); ++i) {
        if (i != keepIndex) {
            targets.append(m_docs[i].editor);
        }
    }
    auto indexOfEditor = [this](Editor* e) {
        for (int i = 0; i < m_docs.size(); ++i) {
            if (m_docs[i].editor == e) {
                return i;
            }
        }
        return -1;
    };
    for (Editor* ed : targets) {
        const int idx = indexOfEditor(ed);
        if (idx < 0) {
            continue;
        }
        closeTab(idx);
        if (indexOfEditor(ed) >= 0) {
            return;
        }
    }
}

void NotepadWindow::closeTabsToRight(int fromIndex) {
    if (fromIndex < 0 || fromIndex >= m_docs.size()) {
        return;
    }
    QVector<Editor*> targets;
    for (int i = fromIndex + 1; i < m_docs.size(); ++i) {
        targets.append(m_docs[i].editor);
    }
    auto indexOfEditor = [this](Editor* e) {
        for (int i = 0; i < m_docs.size(); ++i) {
            if (m_docs[i].editor == e) {
                return i;
            }
        }
        return -1;
    };
    for (Editor* ed : targets) {
        const int idx = indexOfEditor(ed);
        if (idx < 0) {
            continue;
        }
        closeTab(idx);
        if (indexOfEditor(ed) >= 0) {
            return;
        }
    }
}

void NotepadWindow::closeEvent(QCloseEvent* event) {
    if (m_dialogActive || m_inClose) {
        event->ignore();
        return;
    }
    m_inClose = true;
    for (int i = 0; i < m_docs.size(); ++i) {
        if (!m_docs[i].editor->document()->isModified()) {
            continue;
        }
        if (i != m_current) {
            selectTab(i);
        }
        const QString name = displayNameFor(m_docs[i]);
        const int res = promptSaveChanges(name);
        if (res == 2 || res < 0) {
            m_inClose = false;
            event->ignore();
            return;
        }
        if (res == 0) {
            if (!saveDocument(i, false)) {
                m_inClose = false;
                event->ignore();
                return;
            }
        }
    }
    saveSettings();
    m_inClose = false;
    event->accept();
}

void NotepadWindow::addRecentFile(const QString& path) {
    const QString abs = QFileInfo(path).absoluteFilePath();
    if (abs.isEmpty()) {
        return;
    }
    m_recentFiles.removeAll(abs);
    m_recentFiles.prepend(abs);
    while (m_recentFiles.size() > 10) {
        m_recentFiles.removeLast();
    }
    saveSettings();
}

void NotepadWindow::clearRecentFiles() {
    m_recentFiles.clear();
    saveSettings();
}

// --- Edit actions -----------------------------------------------------------

void NotepadWindow::editUndo() {
    if (auto* ed = currentEditor()) {
        ed->undo();
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::editRedo() {
    if (auto* ed = currentEditor()) {
        ed->redo();
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::editCut() {
    if (auto* ed = currentEditor()) {
        ed->cut();
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::editCopy() {
    if (auto* ed = currentEditor()) {
        ed->copy();
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::editPaste() {
    if (auto* ed = currentEditor()) {
        ed->paste();
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::editDelete() {
    if (auto* ed = currentEditor()) {
        QTextCursor c = ed->textCursor();
        if (c.hasSelection()) {
            c.removeSelectedText();
        } else {
            c.deleteChar();
        }
        ed->setTextCursor(c);
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::editSelectAll() {
    if (auto* ed = currentEditor()) {
        ed->selectAll();
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::insertTextAtCursor(const QString& text) {
    Editor* ed = currentEditor();
    if (!ed) {
        return;
    }
    QTextCursor c = ed->textCursor();
    c.insertText(text);
    ed->setTextCursor(c);
    ed->setFocus(Qt::OtherFocusReason);
}

void NotepadWindow::editTimeDate() {
    if (m_dialogActive || m_settingsOpen) {
        return;
    }
    const QString stamp = QDateTime::currentDateTime().toString(
        QStringLiteral("h:mm AP M/d/yyyy"));
    insertTextAtCursor(stamp);
}

void NotepadWindow::openFindDialog(bool replace) {
    if (m_dialogActive) {
        return;
    }
    if (m_settingsOpen) {
        return;
    }
    if (!m_findPanel) {
        return;
    }
    m_findPanel->setEditor(currentEditor());
    m_findPanel->open(replace);
    m_editorContainer->positionFindPanel();
}

void NotepadWindow::findAgain(bool backward) {
    if (m_dialogActive || m_settingsOpen || !m_findPanel) {
        return;
    }
    if (!m_findPanel->hasSearch()) {
        openFindDialog(false);
        return;
    }
    m_findPanel->setEditor(currentEditor());
    m_findPanel->findAgain(backward);
}

void NotepadWindow::goToLine() {
    if (m_dialogActive || m_settingsOpen) {
        return;
    }
    Editor* ed = currentEditor();
    if (!ed) {
        return;
    }
    const bool prev = m_dialogActive;
    m_dialogActive = true;
    auto* content = new QWidget();
    auto* lay = new QVBoxLayout(content);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);
    auto* label = new QLabel(Str::get(QStringLiteral("GoToLineDialogLineNumberLabel")), content);
    lay->addWidget(label);
    auto* edit = new QLineEdit(content);
    edit->setText(QString::number(ed->textCursor().blockNumber() + 1));
    lay->addWidget(edit);
    auto* error = new QLabel(content);
    error->setObjectName(QStringLiteral("errorLabel"));
    error->setWordWrap(true);
    error->hide();
    lay->addWidget(error);

    ContentDialog dlg(
        this, &m_colors, Str::get(QStringLiteral("GoToLineDialogTitle")), content,
        {{Str::get(QStringLiteral("GoToLineDialogCancelButton")), false, true},
         {Str::get(QStringLiteral("GoToLineDialogGoToButton")), true, false}},
        [&]() -> bool {
            Editor* cur = currentEditor();
            if (!cur) {
                return true;
            }
            bool ok = false;
            const int line = edit->text().trimmed().toInt(&ok);
            const int count = cur->document()->blockCount();
            if (!ok || line < 1 || line > count) {
                error->setText(Str::get(QStringLiteral("LineNumberOutOfRangeError")));
                error->show();
                return false;
            }
            const QTextBlock block = cur->document()->findBlockByNumber(line - 1);
            QTextCursor c(block);
            cur->setTextCursor(c);
            cur->centerCursor();
            return true;
        });
    connect(edit, &QLineEdit::returnPressed, &dlg, [&dlg]() { dlg.triggerPrimary(); });
    dlg.exec();
    m_dialogActive = prev;
    if (auto* cur = currentEditor()) {
        cur->setFocus(Qt::OtherFocusReason);
    }
    raise();
    activateWindow();
}

// --- View actions -----------------------------------------------------------

void NotepadWindow::zoomBy(int delta) {
    if (m_dialogActive || m_settingsOpen) {
        return;
    }
    Document* doc = currentDoc();
    if (!doc) {
        return;
    }
    const int next = std::clamp(doc->zoom + delta, 10, 500);
    if (next != doc->zoom) {
        doc->zoom = next;
        applyEditorFont(m_current);
        updateStatus();
    }
}

void NotepadWindow::resetZoom() {
    if (m_dialogActive || m_settingsOpen) {
        return;
    }
    Document* doc = currentDoc();
    if (!doc || doc->zoom == 100) {
        return;
    }
    doc->zoom = 100;
    applyEditorFont(m_current);
    updateStatus();
}

void NotepadWindow::setWordWrap(bool on) {
    if (m_wordWrap == on) {
        if (m_settingsPage) {
            m_settingsPage->setWordWrap(on);
        }
        return;
    }
    m_wordWrap = on;
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs[i].editor) {
            m_docs[i].editor->setLineWrapMode(on ? QPlainTextEdit::WidgetWidth
                                                 : QPlainTextEdit::NoWrap);
        }
    }
    if (m_settingsPage) {
        m_settingsPage->setWordWrap(on);
    }
    saveSettings();
}

void NotepadWindow::toggleStatusBar() {
    m_showStatusBar = !m_showStatusBar;
    m_statusBar->setVisible(m_showStatusBar && !m_settingsOpen);
    saveSettings();
}

// --- Settings ---------------------------------------------------------------

void NotepadWindow::ensureSettingsPage() {
    if (m_settingsPage) {
        return;
    }
    m_settingsPage = new SettingsPage(&m_colors, m_themeMode, m_fontFamily, m_fontStyle,
                                      m_fontPointSize, m_wordWrap, m_centerStack);
    m_centerStack->addWidget(m_settingsPage);
    connect(m_settingsPage, &SettingsPage::themeModeChanged, this, [this](int mode) {
        setThemeMode(static_cast<ThemeMode>(mode));
    });
    connect(m_settingsPage, &SettingsPage::fontChanged, this,
            [this](const QString& family, int style, int size) {
                setFontSettings(family, style, size);
            });
    connect(m_settingsPage, &SettingsPage::wordWrapChanged, this,
            [this](bool on) { setWordWrap(on); });
    connect(m_settingsPage, &SettingsPage::aboutRequested, this,
            [this]() { showAbout(); });
}

void NotepadWindow::setFontSettings(const QString& family, int style, int pointSize) {
    if (family.isEmpty()) {
        return;
    }
    m_fontFamily = family;
    m_fontStyle = std::clamp(style, 0, 3);
    m_fontPointSize = std::clamp(pointSize, 4, 200);
    applyAllEditorFonts();
    saveSettings();
}

void NotepadWindow::openSettings(bool focusFont) {
    if (m_dialogActive) {
        return;
    }
    ensureSettingsPage();
    if (m_settingsOpen) {
        if (focusFont) {
            m_settingsPage->scrollToFont();
        }
        return;
    }
    m_settingsOpen = true;
    if (m_findPanel) {
        m_findPanel->hide();
    }
    m_settingsPage->setWordWrap(m_wordWrap);
    m_centerStack->setCurrentWidget(m_settingsPage);
    m_titleBar->setSettingsMode(true);
    m_menuBar->hide();
    m_statusBar->hide();
    updateTitle();
    if (focusFont) {
        QTimer::singleShot(0, this, [this]() {
            if (m_settingsPage && m_settingsOpen) {
                m_settingsPage->scrollToFont();
            }
        });
    }
}

void NotepadWindow::closeSettings() {
    if (!m_settingsOpen) {
        return;
    }
    m_settingsOpen = false;
    m_titleBar->setSettingsMode(false);
    m_menuBar->show();
    m_centerStack->setCurrentWidget(m_editorContainer);
    m_statusBar->setVisible(m_showStatusBar);
    refreshTabs();
    updateTitle();
    updateStatus();
    if (m_current >= 0 && m_current < m_docs.size()) {
        selectTab(m_current);
    }
}

// --- Printing ---------------------------------------------------------------

void NotepadWindow::pageSetup() {
    if (m_dialogActive) {
        return;
    }
    if (!m_printer) {
        m_printer = std::make_unique<QPrinter>(QPrinter::HighResolution);
    }
    const bool prev = m_dialogActive;
    m_dialogActive = true;
    QPageSetupDialog dlg(m_printer.get(), this);
    dlg.exec();
    m_dialogActive = prev;
    if (auto* ed = currentEditor()) {
        ed->setFocus(Qt::OtherFocusReason);
    }
}

void NotepadWindow::printDocument() {
    if (m_dialogActive || m_settingsOpen) {
        return;
    }
    Editor* ed = currentEditor();
    if (!ed) {
        return;
    }
    if (!m_printer) {
        m_printer = std::make_unique<QPrinter>(QPrinter::HighResolution);
    }
    const bool prev = m_dialogActive;
    m_dialogActive = true;
    QPrintDialog dlg(m_printer.get(), this);
    const int res = dlg.exec();
    m_dialogActive = prev;
    if (res == QDialog::Accepted) {
        if (Document* doc = currentDoc()) {
            m_printer->setDocName(displayNameFor(*doc));
        }
        ed->print(m_printer.get());
    }
    if (auto* cur = currentEditor()) {
        cur->setFocus(Qt::OtherFocusReason);
    }
}

// --- Menus ------------------------------------------------------------------

std::vector<MenuEntry> NotepadWindow::buildFileMenu() {
    std::vector<MenuEntry> entries;
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileNewTab")),
                                 QStringLiteral("Ctrl+N"), [this]() { newTab(); }));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileNewWindow")),
                                 QStringLiteral("Ctrl+Shift+N"), [this]() { newWindow(); }));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileOpen")),
                                 QStringLiteral("Ctrl+O"), [this]() { openFileDialog(); }));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileSave")),
                                 QStringLiteral("Ctrl+S"), [this]() { saveCurrent(false); }));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileSaveAs")),
                                 QStringLiteral("Ctrl+Shift+S"),
                                 [this]() { saveCurrent(true); }));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileSaveAll")), QString(),
                                 [this]() { saveAll(); }));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFilePageSetup")), QString(),
                                 [this]() { pageSetup(); }));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFilePrint")),
                                 QStringLiteral("Ctrl+P"), [this]() { printDocument(); }));
    entries.push_back(menuSeparator());

    std::vector<MenuEntry> recent;
    if (m_recentFiles.isEmpty()) {
        recent.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileNoRecentFiles")),
                                    QString(), nullptr, false));
    } else {
        for (const QString& path : m_recentFiles) {
            const QString label = QFileInfo(path).fileName();
            recent.push_back(menuAction(label, QString(), [this, path]() {
                openPath(path, true);
            }));
        }
        recent.push_back(menuSeparator());
        recent.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileClearRecent")), QString(),
                                    [this]() { clearRecentFiles(); }));
    }
    entries.push_back(menuSubmenu(Str::get(QStringLiteral("MenuItemFileRecent")),
                                  std::move(recent)));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileCloseTab")),
                                 QStringLiteral("Ctrl+W"), [this]() { closeTab(m_current); },
                                 m_current >= 0));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileCloseWindow")), QString(),
                                 [this]() { close(); }));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileExit")), QString(),
                                 [this]() { close(); }));
    return entries;
}

std::vector<MenuEntry> NotepadWindow::buildEditMenu() {
    Editor* ed = currentEditor();
    const QTextCursor cursor = ed ? ed->textCursor() : QTextCursor();
    const bool hasSelection = ed && cursor.hasSelection();
    const bool canUndo = ed && ed->document()->isUndoAvailable();
    const bool canRedo = ed && ed->document()->isRedoAvailable();
    const bool canPaste = ed && ed->canPaste();

    std::vector<MenuEntry> entries;
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditUndo")),
                                 QStringLiteral("Ctrl+Z"), [this]() { editUndo(); }, canUndo));
    entries.push_back(menuAction(QStringLiteral("Redo"), QStringLiteral("Ctrl+Y"),
                                 [this]() { editRedo(); }, canRedo));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditCut")),
                                 QStringLiteral("Ctrl+X"), [this]() { editCut(); }, hasSelection));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditCopy")),
                                 QStringLiteral("Ctrl+C"), [this]() { editCopy(); },
                                 hasSelection));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditPaste")),
                                 QStringLiteral("Ctrl+V"), [this]() { editPaste(); }, canPaste));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditDelete")),
                                 QStringLiteral("Del"), [this]() { editDelete(); }, ed != nullptr));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditSelectAll")),
                                 QStringLiteral("Ctrl+A"), [this]() { editSelectAll(); },
                                 ed != nullptr));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditTimeAndDate")),
                                 QStringLiteral("F5"), [this]() { editTimeDate(); },
                                 ed != nullptr));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditFind")),
                                 QStringLiteral("Ctrl+F"),
                                 [this]() { openFindDialog(false); }, ed != nullptr));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditFindNext")),
                                 QStringLiteral("F3"), [this]() { findAgain(false); },
                                 ed != nullptr));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditFindPrevious")),
                                 QStringLiteral("Shift+F3"), [this]() { findAgain(true); },
                                 ed != nullptr));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditReplace")),
                                 QStringLiteral("Ctrl+H"),
                                 [this]() { openFindDialog(true); }, ed != nullptr));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditGoTo")),
                                 QStringLiteral("Ctrl+G"), [this]() { goToLine(); },
                                 ed != nullptr));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFormatFont")), QString(),
                                 [this]() { openSettings(true); }));
    return entries;
}

std::vector<MenuEntry> NotepadWindow::buildViewMenu() {
    std::vector<MenuEntry> zoom;
    zoom.push_back(menuAction(Str::get(QStringLiteral("MenuItemZoomIn")),
                              Str::get(QStringLiteral("ZoomInShortcutKey")),
                              [this]() { zoomBy(10); }));
    zoom.push_back(menuAction(Str::get(QStringLiteral("MenuItemZoomOut")),
                              Str::get(QStringLiteral("ZoomOutShortcutKey")),
                              [this]() { zoomBy(-10); }));
    zoom.push_back(menuSeparator());
    zoom.push_back(menuAction(Str::get(QStringLiteral("MenuItemZoomRestore")),
                              QStringLiteral("Ctrl+0"), [this]() { resetZoom(); }));

    std::vector<MenuEntry> entries;
    entries.push_back(menuSubmenu(Str::get(QStringLiteral("MenuZoom")), std::move(zoom)));
    entries.push_back(menuSeparator());
    entries.push_back(menuCheck(Str::get(QStringLiteral("MenuItemFormatWordWrap")), m_wordWrap,
                                [this]() { setWordWrap(!m_wordWrap); }));
    entries.push_back(menuCheck(Str::get(QStringLiteral("MenuItemViewStatusBar")),
                                m_showStatusBar, [this]() { toggleStatusBar(); }));
    return entries;
}

void NotepadWindow::showPopup(std::vector<MenuEntry> entries, const QPoint& globalPos,
                              int menuIndex) {
    if (m_menu) {
        m_menu->close();
    }
    auto* popup = new MenuPopup(std::move(entries), &m_colors, nullptr);
    m_menu = popup;
    m_menuIndex = menuIndex;
    const int generation = ++m_menuGeneration;
    connect(popup, &QObject::destroyed, this, [this, generation]() {
        if (m_menuGeneration == generation) {
            m_menu = nullptr;
            m_menuIndex = -1;
            m_menuBar->setActiveMenu(-1);
        }
    });
    if (menuIndex >= 0) {
        m_menuBar->setActiveMenu(menuIndex);
    }
    popup->popupAt(globalPos);
}

void NotepadWindow::openMenu(int index, const QPoint& globalPos) {
    if (m_dialogActive || m_settingsOpen || index < 0 || index > 2) {
        return;
    }
    std::vector<MenuEntry> entries;
    if (index == 0) {
        entries = buildFileMenu();
    } else if (index == 1) {
        entries = buildEditMenu();
    } else {
        entries = buildViewMenu();
    }
    showPopup(std::move(entries), globalPos, index);
}

void NotepadWindow::showContextMenu(const QPoint& globalPos) {
    Editor* ed = currentEditor();
    if (!ed || m_dialogActive || m_settingsOpen) {
        return;
    }
    const QTextCursor cursor = ed->textCursor();
    const bool hasSelection = cursor.hasSelection();
    std::vector<MenuEntry> entries;
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditUndo")),
                                 QStringLiteral("Ctrl+Z"), [this]() { editUndo(); },
                                 ed->document()->isUndoAvailable()));
    entries.push_back(menuAction(QStringLiteral("Redo"), QStringLiteral("Ctrl+Y"),
                                 [this]() { editRedo(); },
                                 ed->document()->isRedoAvailable()));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditCut")),
                                 QStringLiteral("Ctrl+X"), [this]() { editCut(); }, hasSelection));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditCopy")),
                                 QStringLiteral("Ctrl+C"), [this]() { editCopy(); },
                                 hasSelection));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditPaste")),
                                 QStringLiteral("Ctrl+V"), [this]() { editPaste(); },
                                 ed->canPaste()));
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditDelete")),
                                 QStringLiteral("Del"), [this]() { editDelete(); }, true));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemEditSelectAll")),
                                 QStringLiteral("Ctrl+A"), [this]() { editSelectAll(); },
                                 true));

    showPopup(std::move(entries), globalPos, -1);
}

void NotepadWindow::showTabContextMenu(int index, const QPoint& globalPos) {
    if (m_dialogActive || m_settingsOpen || index < 0 || index >= m_docs.size()) {
        return;
    }
    if (index != m_current) {
        selectTab(index);
    }
    std::vector<MenuEntry> entries;
    entries.push_back(menuAction(Str::get(QStringLiteral("MenuItemFileCloseTab")),
                                 QStringLiteral("Ctrl+W"),
                                 [this, index]() { closeTab(index); }));
    entries.push_back(menuSeparator());
    entries.push_back(menuAction(Str::get(QStringLiteral("TabViewMenuItemCloseOthers")),
                                 QString(), [this, index]() { closeOtherTabs(index); },
                                 m_docs.size() > 1));
    entries.push_back(menuAction(Str::get(QStringLiteral("TabViewMenuItemCloseToRight")),
                                 QString(), [this, index]() { closeTabsToRight(index); },
                                 index < m_docs.size() - 1));
    showPopup(std::move(entries), globalPos, -1);
}

// --- Dialogs ----------------------------------------------------------------

void NotepadWindow::showMessage(const QString& title, const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    promptDialog(title, label,
                 {{Str::get(QStringLiteral("MessageDialogOKButtonTitle")), true, true}});
}

void NotepadWindow::showAbout() {
    if (m_dialogActive) {
        return;
    }
    auto* content = new QWidget();
    auto* lay = new QVBoxLayout(content);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);
    auto* top = new QHBoxLayout();
    top->setSpacing(12);
    auto* icon = new QLabel(content);
    icon->setPixmap(QPixmap(QStringLiteral(":/assets/NotepadAppList-48.png"))
                        .scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    icon->setFixedSize(48, 48);
    top->addWidget(icon, 0, Qt::AlignTop);
    auto* info = new QVBoxLayout();
    info->setSpacing(2);
    auto* name = new QLabel(Str::get(QStringLiteral("NotepadName")), content);
    name->setFont(uiFont(16, QFont::DemiBold));
    auto* version = new QLabel(QStringLiteral("Version 11.2609.11.0"), content);
    version->setObjectName(QStringLiteral("secondary"));
    info->addWidget(name);
    info->addWidget(version);
    top->addLayout(info, 1);
    lay->addLayout(top);
    auto* description = new QLabel(
        Str::get(QStringLiteral("Resource_AppDescription_Notepad")), content);
    description->setWordWrap(true);
    lay->addWidget(description);
    auto* provenance = new QLabel(
        QStringLiteral("Linux Qt rebuild (C++20 / Qt Widgets) from the "
                       "Microsoft.WindowsNotepad 11.2609.11.0 MSIX package."),
        content);
    provenance->setObjectName(QStringLiteral("secondary"));
    provenance->setWordWrap(true);
    lay->addWidget(provenance);
    promptDialog(Str::get(QStringLiteral("AboutDialogTitle")), content,
                 {{Str::get(QStringLiteral("AboutDialogOKButton")), true, true}});
    if (auto* ed = currentEditor()) {
        ed->setFocus(Qt::OtherFocusReason);
    }
}

// --- Window chrome ----------------------------------------------------------

void NotepadWindow::refreshResizeHandles() {
    if (m_resizeHandles.size() != 8) {
        return;
    }
    const bool maximized = isMaximized() || isFullScreen();
    const int w = width();
    const int h = height();
    const int t = 5;
    const int c = 10;
    const QRect rects[8] = {
        QRect(c, 0, std::max(0, w - 2 * c), t),
        QRect(c, h - t, std::max(0, w - 2 * c), t),
        QRect(0, c, t, std::max(0, h - 2 * c)),
        QRect(w - t, c, t, std::max(0, h - 2 * c)),
        QRect(0, 0, c, c),
        QRect(w - c, 0, c, c),
        QRect(0, h - c, c, c),
        QRect(w - c, h - c, c, c),
    };
    for (int i = 0; i < 8; ++i) {
        QWidget* handle = m_resizeHandles[i];
        handle->setGeometry(rects[i]);
        handle->setVisible(!maximized);
        if (!maximized) {
            handle->raise();
        }
    }
    if (m_borderOverlay) {
        m_borderOverlay->setGeometry(rect());
        m_borderOverlay->setVisible(!maximized);
        if (!maximized) {
            m_borderOverlay->raise();
        }
        for (QWidget* handle : m_resizeHandles) {
            if (handle->isVisible()) {
                handle->raise();
            }
        }
    }
}

void NotepadWindow::updateRoundedMask() {
    if (isMaximized() || isFullScreen()) {
        clearMask();
        return;
    }
    QPainterPath path;
    path.addRoundedRect(QRectF(rect()), kCornerRadius, kCornerRadius);
    const QRegion region(path.toFillPolygon().toPolygon());
    setMask(region);
}

void NotepadWindow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const bool rounded = !(isMaximized() || isFullScreen());
    const qreal radius = rounded ? static_cast<qreal>(kCornerRadius) : 0.0;
    QPainterPath path;
    path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    p.fillPath(path, m_colors.chrome);
    p.setPen(QPen(m_colors.windowBorder, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
}

void NotepadWindow::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateRoundedMask();
    refreshResizeHandles();
    if (m_editorContainer) {
        m_editorContainer->positionFindPanel();
    }
}

void NotepadWindow::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        const bool maximized = isMaximized() || isFullScreen();
        if (m_titleBar) {
            m_titleBar->setMaximized(maximized);
        }
        updateRoundedMask();
        refreshResizeHandles();
        if (m_statusBar) {
            m_statusBar->update();
        }
    }
}

QStringList NotepadWindow::openDocumentPaths() const {
    QStringList paths;
    for (const Document& doc : m_docs) {
        if (!doc.filePath.isEmpty()) {
            paths.append(doc.filePath);
        }
    }
    return paths;
}
