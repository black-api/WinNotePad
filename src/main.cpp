#include "fonts.h"
#include "icons.h"
#include "notepadwindow.h"
#include "theme.h"

#include <QApplication>
#include <QIcon>
#include <QPixmap>
#include <QTimer>
#include <cstdio>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("WinNotePad"));
    QCoreApplication::setApplicationName(QStringLiteral("Notepad"));
    QCoreApplication::setApplicationVersion(QStringLiteral("11.2609.11.0"));
    app.setApplicationDisplayName(QStringLiteral("Notepad"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setFont(uiFont(13));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/NotepadAppList-48.png")));
    loadIconFont();

    QString screenshotPath;
    QString theme;
    QString view;
    QStringList files;
    const QStringList args = app.arguments().mid(1);
    for (int i = 0; i < args.size(); ++i) {
        const QString& a = args.at(i);
        if (a == QStringLiteral("--screenshot") && i + 1 < args.size()) {
            screenshotPath = args.at(++i);
        } else if (a == QStringLiteral("--theme") && i + 1 < args.size()) {
            theme = args.at(++i).toLower();
        } else if (a == QStringLiteral("--view") && i + 1 < args.size()) {
            view = args.at(++i).toLower();
        } else if (a == QStringLiteral("--help") || a == QStringLiteral("-h")) {
            std::printf(
                "wnotepad [options] [files...]\n"
                "  --theme light|dark\n"
                "  --view settings|find|replace\n"
                "  --screenshot <file.png>\n"
                "  --version\n");
            return 0;
        } else if (a == QStringLiteral("--version")) {
            std::printf("WinNotePad %s (Windows Notepad 11.2609.11.0 rebuild)\n",
                        QCoreApplication::applicationVersion().toLocal8Bit().constData());
            return 0;
        } else if (!a.startsWith(QStringLiteral("--"))) {
            files.append(a);
        }
    }

    NotepadWindow window;
    if (theme == QStringLiteral("light")) {
        window.setThemeMode(ThemeMode::Light);
    } else if (theme == QStringLiteral("dark")) {
        window.setThemeMode(ThemeMode::Dark);
    }
    if (!files.isEmpty()) {
        window.openPaths(files);
    }
    window.show();
    if (view == QStringLiteral("settings")) {
        window.openSettings(false);
    } else if (view == QStringLiteral("find")) {
        window.openFindDialog(false);
    } else if (view == QStringLiteral("replace")) {
        window.openFindDialog(true);
    }

    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(120, &app, [&window, &app, screenshotPath]() {
            const QPixmap shot = window.grab();
            if (!shot.save(screenshotPath)) {
                std::fprintf(stderr, "Failed to save screenshot: %s\n",
                             screenshotPath.toLocal8Bit().constData());
                app.exit(1);
                return;
            }
            app.quit();
        });
    }
    return app.exec();
}
