#include <QtTest>

#include "chrome.h"
#include "controls.h"
#include "dialog.h"
#include "findpanel.h"
#include "fonts.h"
#include "icons.h"
#include "notepadwindow.h"
#include "settings.h"
#include "theme.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextCursor>
#include <QTimer>

class NotepadSmokeTest : public QObject {
    Q_OBJECT

private:
    QString tempDir;

    QString writeTempFile(const QString& name, const QByteArray& bytes) {
        const QString path = QDir(tempDir).filePath(name);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(bytes);
            f.close();
        }
        return path;
    }

    QByteArray readFile(const QString& path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            return {};
        }
        return f.readAll();
    }

    QPlainTextEdit* currentEditor(NotepadWindow* w) {
        return w->findChild<QPlainTextEdit*>(QStringLiteral("editor"));
    }

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("WinNotePadTest"));
        QCoreApplication::setApplicationName(QStringLiteral("NotepadSmokeTest"));
        qApp->setStyle(QStringLiteral("Fusion"));
        qApp->setFont(uiFont(13));
        loadIconFont();
        tempDir = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("test_tmp"));
        QDir(tempDir).removeRecursively();
        QDir().mkpath(tempDir);
    }

    void cleanupTestCase() {
        QDir(tempDir).removeRecursively();
    }

    void initialWindow() {
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QCOMPARE(w.windowTitle(), QStringLiteral("Untitled - Notepad"));
        const auto editors = w.findChildren<QPlainTextEdit*>(QStringLiteral("editor"));
        QCOMPARE(editors.size(), 1);
        QPlainTextEdit* ed = editors.first();
        ed->setFocus(Qt::OtherFocusReason);
        QTest::keyClicks(ed, QStringLiteral("hello"));
        QCOMPARE(ed->toPlainText(), QStringLiteral("hello"));
        QCOMPARE(w.windowTitle(), QStringLiteral("*Untitled - Notepad"));
    }

    void openSaveRoundTrip() {
        const QString path =
            writeTempFile(QStringLiteral("roundtrip.txt"), QByteArray("hello\nworld\n"));
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openPaths({path});
        QPlainTextEdit* ed = currentEditor(&w);
        QVERIFY(ed);
        QCOMPARE(ed->toPlainText(), QStringLiteral("hello\nworld\n"));
        QCOMPARE(w.windowTitle(), QStringLiteral("roundtrip.txt - Notepad"));

        QTextCursor c = ed->textCursor();
        c.movePosition(QTextCursor::End);
        ed->setTextCursor(c);
        ed->insertPlainText(QStringLiteral("x"));
        QVERIFY(w.windowTitle().startsWith(QLatin1Char('*')));

        ed->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(ed, Qt::Key_S, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QCOMPARE(readFile(path), QByteArray("hello\nworld\nx"));
        QCOMPARE(w.windowTitle(), QStringLiteral("roundtrip.txt - Notepad"));
    }

    void utf8BomCrlfPreserved() {
        QByteArray bytes("\xEF\xBB\xBF");
        bytes += QStringLiteral("héllo\r\nworld\r\n").toUtf8();
        const QString path = writeTempFile(QStringLiteral("bom.txt"), bytes);
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openPaths({path});
        QPlainTextEdit* ed = currentEditor(&w);
        QVERIFY(ed);
        QCOMPARE(ed->toPlainText(), QStringLiteral("héllo\nworld\n"));
        QTextCursor c = ed->textCursor();
        c.movePosition(QTextCursor::End);
        ed->setTextCursor(c);
        ed->insertPlainText(QStringLiteral("!"));
        ed->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(ed, Qt::Key_S, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QByteArray expected("\xEF\xBB\xBF");
        expected += QStringLiteral("héllo\r\nworld\r\n!").toUtf8();
        QCOMPARE(readFile(path), expected);
    }

    void newTabShortcut() {
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QPlainTextEdit* ed = currentEditor(&w);
        ed->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(ed, Qt::Key_N, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QCOMPARE(w.findChildren<QPlainTextEdit*>(QStringLiteral("editor")).size(), 2);
        QCOMPARE(w.windowTitle(), QStringLiteral("Untitled (2) - Notepad"));
    }

    void findReplaceAll() {
        const QString path =
            writeTempFile(QStringLiteral("replace.txt"), QByteArray("foo bar foo"));
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openPaths({path});
        w.openFindDialog(true);
        QCoreApplication::processEvents();
        auto* panel = w.findChild<FindReplacePanel*>();
        QVERIFY(panel);
        QVERIFY(panel->isVisible());
        const auto edits = panel->findChildren<QLineEdit*>(QStringLiteral("findField"));
        QCOMPARE(edits.size(), 2);
        edits.at(0)->setText(QStringLiteral("foo"));
        edits.at(1)->setText(QStringLiteral("baz"));
        QPushButton* replaceAll = nullptr;
        const auto buttons = panel->findChildren<QPushButton*>();
        for (QPushButton* b : buttons) {
            if (b->text() == QStringLiteral("Replace all")) {
                replaceAll = b;
            }
        }
        QVERIFY(replaceAll);
        QTest::mouseClick(replaceAll, Qt::LeftButton);
        QCoreApplication::processEvents();
        QCOMPARE(currentEditor(&w)->toPlainText(), QStringLiteral("baz bar baz"));
    }

    void settingsOpenAndBack() {
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openSettings(false);
        QCoreApplication::processEvents();
        QCOMPARE(w.windowTitle(), QStringLiteral("Settings - Notepad"));
        auto* page = w.findChild<SettingsPage*>();
        QVERIFY(page);
        QVERIFY(page->isVisible());
        auto* tb = w.findChild<TitleBar*>();
        QVERIFY(tb);
        QTest::mouseClick(tb, Qt::LeftButton, Qt::NoModifier, QPoint(24, 20));
        QCoreApplication::processEvents();
        QCOMPARE(w.windowTitle(), QStringLiteral("Untitled - Notepad"));
    }

    void fileMenuNewTab() {
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto* mb = w.findChild<MenuBarRow*>();
        QVERIFY(mb);
        QTest::mouseClick(mb, Qt::LeftButton, Qt::NoModifier, QPoint(20, 18));
        QCoreApplication::processEvents();
        MenuPopup* popup = nullptr;
        const auto tops = QApplication::topLevelWidgets();
        for (QWidget* tw : tops) {
            if (auto* mp = qobject_cast<MenuPopup*>(tw)) {
                if (mp->isVisible()) {
                    popup = mp;
                }
            }
        }
        QVERIFY(popup);
        QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, QPoint(50, 21));
        QCoreApplication::processEvents();
        QCOMPARE(w.findChildren<QPlainTextEdit*>(QStringLiteral("editor")).size(), 2);
        QCOMPARE(w.windowTitle(), QStringLiteral("Untitled (2) - Notepad"));
    }

    void aboutDialog() {
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openSettings(false);
        QCoreApplication::processEvents();
        QPushButton* about = nullptr;
        for (QPushButton* b : w.findChildren<QPushButton*>()) {
            if (b->text() == QStringLiteral("About Notepad")) {
                about = b;
            }
        }
        QVERIFY(about);
        bool sawDialog = false;
        bool clickedOk = false;
        QTimer::singleShot(50, this, [&]() {
            auto* dlg = w.findChild<ContentDialog*>();
            if (dlg) {
                sawDialog = true;
                for (QPushButton* b : dlg->findChildren<QPushButton*>()) {
                    if (b->text() == QStringLiteral("OK")) {
                        QTest::mouseClick(b, Qt::LeftButton);
                        clickedOk = true;
                        break;
                    }
                }
            }
        });
        QTest::mouseClick(about, Qt::LeftButton);
        QCoreApplication::processEvents();
        QVERIFY(sawDialog);
        QVERIFY(clickedOk);
        QVERIFY(!w.findChild<ContentDialog*>());
    }

    void goToLineDialog() {
        const QString path =
            writeTempFile(QStringLiteral("lines.txt"), QByteArray("one\ntwo\nthree\n"));
        NotepadWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openPaths({path});
        QPlainTextEdit* ed = currentEditor(&w);
        QVERIFY(ed);
        ed->setFocus(Qt::OtherFocusReason);
        bool sawDialog = false;
        bool clickedGoTo = false;
        QTimer::singleShot(50, this, [&]() {
            auto* dlg = w.findChild<ContentDialog*>();
            if (!dlg) {
                return;
            }
            sawDialog = true;
            auto* edit = dlg->findChild<QLineEdit*>();
            if (!edit) {
                return;
            }
            edit->setText(QStringLiteral("3"));
            for (QPushButton* b : dlg->findChildren<QPushButton*>()) {
                if (b->text() == QStringLiteral("Go to")) {
                    QTest::mouseClick(b, Qt::LeftButton);
                    clickedGoTo = true;
                    break;
                }
            }
        });
        QTest::keyClick(ed, Qt::Key_G, Qt::ControlModifier);
        QCoreApplication::processEvents();
        QVERIFY(sawDialog);
        QVERIFY(clickedGoTo);
        QCOMPARE(ed->textCursor().blockNumber(), 2);
    }
};

QTEST_MAIN(NotepadSmokeTest)
#include "smoke_test.moc"
