#include "uistrings.h"

#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>

namespace {
QHash<QString, QString>& table() {
    static QHash<QString, QString> t;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        QFile f(QStringLiteral(":/data/notepad_en.json"));
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
            t.reserve(obj.size());
            for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
                t.insert(it.key(), it.value().toString());
            }
        }
    }
    return t;
}
} // namespace

namespace Str {
QString get(const QString& key) {
    const auto& t = table();
    const auto it = t.constFind(key);
    return it == t.constEnd() ? QString() : it.value();
}
} // namespace Str
