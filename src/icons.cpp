#include "icons.h"

#include <QFontDatabase>
#include <QPainter>
#include <QStringList>

namespace {
QString& iconFamily() {
    static QString family;
    return family;
}
} // namespace

void loadIconFont() {
    const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/assets/NotepadIcons.ttf"));
    if (id >= 0) {
        const QStringList families = QFontDatabase::applicationFontFamilies(id);
        if (!families.isEmpty()) {
            iconFamily() = families.constFirst();
        }
    }
}

QFont iconFont(int pixelSize) {
    QFont f;
    if (!iconFamily().isEmpty()) {
        f.setFamilies({iconFamily()});
    } else {
        f.setFamilies({QStringLiteral("Segoe Fluent Icons"), QStringLiteral("Segoe MDL2 Assets")});
    }
    f.setPixelSize(pixelSize);
    f.setStyleStrategy(QFont::PreferAntialias);
    return f;
}

void drawIconGlyph(QPainter* painter, const QRectF& rect, char16_t codepoint, int pixelSize,
                   const QColor& color) {
    painter->save();
    painter->setRenderHint(QPainter::TextAntialiasing, true);
    painter->setFont(iconFont(pixelSize));
    painter->setPen(color);
    painter->drawText(rect, Qt::AlignCenter, QString(QChar(codepoint)));
    painter->restore();
}
