#pragma once

#include "chrome.h"
#include "controls.h"
#include "dialog.h"
#include "theme.h"

#include <QPointer>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <functional>
#include <memory>

class QStackedWidget;
class QPrinter;
class Editor;
class FindReplacePanel;
class SettingsPage;
class MenuPopup;

class NotepadWindow : public QWidget {
    Q_OBJECT
public:
    explicit NotepadWindow(QWidget* parent = nullptr);
    ~NotepadWindow() override;

    void openPaths(const QStringList& paths);
    void openSettings(bool focusFont = false);
    void setThemeMode(ThemeMode mode);
    void openFindDialog(bool replace);
    QStringList openDocumentPaths() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    enum class Encoding { Utf8, Utf8Bom, Utf16LE, Utf16BE, Ansi };
    enum class Eol { Crlf, Lf, Cr };

    struct Document {
        Editor* editor = nullptr;
        QString filePath;
        QString untitled;
        Encoding encoding = Encoding::Utf8;
        Eol eol = Eol::Crlf;
        int zoom = 100;
    };

    struct DecodedFile {
        bool ok = false;
        QString text;
        Encoding encoding = Encoding::Utf8;
        Eol eol = Eol::Crlf;
    };

    // UI construction and theming.
    void setupUi();
    void setupShortcuts();
    void refreshResizeHandles();
    void updateRoundedMask();
    void applyTheme();
    void loadSettings();
    void saveSettings();
    void applyEditorFont(int index);
    void applyAllEditorFonts();
    QString resolveDefaultFontFamily() const;

    // Tabs and documents.
    int addDocument(const QString& text, const QString& filePath, Encoding encoding, Eol eol,
                    const QString& untitled);
    int currentIndex() const { return m_current; }
    Document* currentDoc();
    const Document* currentDoc() const;
    Editor* currentEditor();
    void selectTab(int index);
    void refreshTabs();
    void updateTitle();
    void updateStatus();
    void newTab();
    void newWindow();
    void openFileDialog();
    bool openPath(const QString& path, bool reuseEmptyTab);
    DecodedFile readFileForOpen(const QString& absolutePath);
    bool saveDocument(int index, bool saveAs);
    bool saveCurrent(bool saveAs);
    void saveAll();
    void closeTab(int index);
    void removeTab(int index);
    void closeOtherTabs(int keepIndex);
    void closeTabsToRight(int fromIndex);
    int promptSaveChanges(const QString& displayName);
    int promptDialog(const QString& title, QWidget* content, QVector<DialogButton> buttons,
                     std::function<bool()> validator = {});
    void addRecentFile(const QString& path);
    void clearRecentFiles();

    // Edit actions.
    void editUndo();
    void editRedo();
    void editCut();
    void editCopy();
    void editPaste();
    void editDelete();
    void editSelectAll();
    void editTimeDate();
    void findAgain(bool backward);
    void goToLine();
    void insertTextAtCursor(const QString& text);

    // View actions.
    void zoomBy(int delta);
    void resetZoom();
    void setWordWrap(bool on);
    void toggleStatusBar();

    // Settings.
    void ensureSettingsPage();
    void closeSettings();
    void setFontSettings(const QString& family, int style, int pointSize);

    // Printing.
    void pageSetup();
    void printDocument();

    // Menus.
    std::vector<MenuEntry> buildFileMenu();
    std::vector<MenuEntry> buildEditMenu();
    std::vector<MenuEntry> buildViewMenu();
    void openMenu(int index, const QPoint& globalPos);
    void showContextMenu(const QPoint& globalPos);
    void showTabContextMenu(int index, const QPoint& globalPos);
    void showPopup(std::vector<MenuEntry> entries, const QPoint& globalPos, int menuIndex);

    // Dialogs.
    void showAbout();
    void showMessage(const QString& title, const QString& text);

    // Formatting helpers.
    static QString eolLabel(Eol eol);
    static QString encodingLabel(Encoding encoding);
    QString displayNameFor(const Document& doc) const;
    bool isPristine(const Document& doc) const;

    ThemeColors m_colors;
    ThemeMode m_themeMode = ThemeMode::System;
    QString m_fontFamily;
    int m_fontStyle = 0;
    int m_fontPointSize = 11;
    bool m_wordWrap = false;
    bool m_showStatusBar = true;
    QStringList m_recentFiles;

    TitleBar* m_titleBar = nullptr;
    MenuBarRow* m_menuBar = nullptr;
    QStackedWidget* m_centerStack = nullptr;
    EditorContainer* m_editorContainer = nullptr;
    StatusBar* m_statusBar = nullptr;
    FindReplacePanel* m_findPanel = nullptr;
    SettingsPage* m_settingsPage = nullptr;

    QVector<Document> m_docs;
    int m_current = -1;
    bool m_settingsOpen = false;
    bool m_dialogActive = false;
    bool m_inClose = false;

    QPointer<MenuPopup> m_menu;
    int m_menuIndex = -1;
    int m_menuGeneration = 0;

    QVector<QWidget*> m_resizeHandles;
    QWidget* m_borderOverlay = nullptr;
    std::unique_ptr<QPrinter> m_printer;
};
