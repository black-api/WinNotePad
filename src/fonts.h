#pragma once

#include <QFont>
#include <QString>
#include <QStringList>

inline QFont uiFont(int pixelSize, QFont::Weight weight = QFont::Normal) {
    QFont f;
    f.setFamilies({QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI"),
                   QStringLiteral("SF Pro Text"), QStringLiteral("Helvetica Neue"),
                   QStringLiteral("Noto Sans"), QStringLiteral("DejaVu Sans")});
    f.setPixelSize(pixelSize);
    f.setWeight(weight);
    f.setStyleStrategy(QFont::PreferAntialias);
    return f;
}

inline QFont uiFontItalic(int pixelSize, QFont::Weight weight = QFont::Normal, bool italic = false) {
    QFont f = uiFont(pixelSize, weight);
    f.setItalic(italic);
    return f;
}
