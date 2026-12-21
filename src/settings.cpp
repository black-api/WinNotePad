#include "settings.h"
#include "controls.h"
#include "fonts.h"
#include "icons.h"
#include "uistrings.h"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QStringList>
#include <QVBoxLayout>
#include <algorithm>

namespace {

class CardWidget : public QWidget {
public:
    CardWidget(const ThemeColors* colors, QWidget* parent = nullptr)
        : QWidget(parent), m_colors(colors) {}

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        paintRoundedRect(&p, QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8.0, m_colors->card,
                         m_colors->cardBorder, 1.0);
    }

private:
    const ThemeColors* m_colors = nullptr;
};

} // namespace

class FontPreview : public QWidget {
public:
    FontPreview(const ThemeColors* colors, QWidget* parent = nullptr)
        : QWidget(parent), m_colors(colors) {
        setFixedHeight(96);
    }

    void setPreviewFont(const QFont& f) {
        m_font = f;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath clip;
        clip.addRoundedRect(r, 6.0, 6.0);
        p.setClipPath(clip);
        p.fillPath(clip, m_colors->previewBg);
        p.setPen(QPen(m_colors->cardBorder, 1.0));
        p.drawPath(clip);
        p.setFont(m_font);
        p.setPen(m_colors->text);
        const QString sample = Str::get(QStringLiteral("SettingFontSampleText"));
        const QFontMetrics fm(m_font);
        const QString shown = fm.elidedText(sample, Qt::ElideRight, std::max(20, width() - 32));
        p.drawText(QRectF(16, 0, width() - 32, height()), Qt::AlignVCenter | Qt::AlignLeft,
                   shown);
    }

private:
    const ThemeColors* m_colors = nullptr;
    QFont m_font;
};

namespace {

QStringList styleNames() {
    return {QStringLiteral("Regular"), QStringLiteral("Italic"), QStringLiteral("Bold"),
            QStringLiteral("Bold Italic")};
}

QStringList sizeNames(int current) {
    QStringList sizes = {QStringLiteral("8"),  QStringLiteral("9"),  QStringLiteral("10"),
                         QStringLiteral("11"), QStringLiteral("12"), QStringLiteral("14"),
                         QStringLiteral("16"), QStringLiteral("18"), QStringLiteral("20"),
                         QStringLiteral("22"), QStringLiteral("24"), QStringLiteral("28"),
                         QStringLiteral("36"), QStringLiteral("48"), QStringLiteral("72")};
    const QString cur = QString::number(current);
    if (!sizes.contains(cur)) {
        sizes.append(cur);
        std::sort(sizes.begin(), sizes.end(), [](const QString& a, const QString& b) {
            return a.toInt() < b.toInt();
        });
    }
    return sizes;
}

} // namespace

SettingsPage::SettingsPage(const ThemeColors* colors, ThemeMode themeMode,
                           const QString& fontFamily, int fontStyle, int fontPointSize,
                           bool wordWrap, QWidget* parent)
    : QWidget(parent), m_colors(colors) {
    setObjectName(QStringLiteral("settingsPage"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    root->addWidget(m_scroll);

    auto* content = new QWidget(m_scroll);
    content->setObjectName(QStringLiteral("settingsContent"));
    content->setAutoFillBackground(false);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    auto* rowLayout = new QHBoxLayout();
    rowLayout->setContentsMargins(40, 10, 40, 28);
    rowLayout->setSpacing(0);
    rowLayout->addStretch(1);

    auto* column = new QWidget(content);
    column->setMaximumWidth(840);
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* col = new QVBoxLayout(column);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(10);
    rowLayout->addWidget(column, 100);
    rowLayout->addStretch(1);
    contentLayout->addLayout(rowLayout);
    contentLayout->addStretch(1);

    // Appearance card.
    {
        auto* card = new CardWidget(colors, column);
        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(20, 16, 20, 18);
        lay->setSpacing(12);
        auto* title = new QLabel(Str::get(QStringLiteral("AppearanceText")), card);
        title->setObjectName(QStringLiteral("cardTitle"));
        lay->addWidget(title);

        auto* row = new QHBoxLayout();
        row->setSpacing(16);
        auto* left = new QVBoxLayout();
        left->setSpacing(2);
        auto* label = new QLabel(Str::get(QStringLiteral("SettingThemeHeader")), card);
        label->setFont(uiFont(14));
        auto* desc = new QLabel(Str::get(QStringLiteral("SettingThemeDescription")), card);
        desc->setObjectName(QStringLiteral("secondary"));
        desc->setWordWrap(true);
        left->addWidget(label);
        left->addWidget(desc);
        row->addLayout(left, 1);

        m_themeSelect = new SelectButton(colors,
                                         {Str::get(QStringLiteral("ThemeSystem")),
                                          Str::get(QStringLiteral("ThemeLight")),
                                          Str::get(QStringLiteral("ThemeDark"))},
                                         static_cast<int>(themeMode), card);
        m_themeSelect->setFixedWidth(190);
        m_themeSelect->setOnChange([this](int index) { emit themeModeChanged(index); });
        row->addWidget(m_themeSelect, 0, Qt::AlignVCenter);
        lay->addLayout(row);
        col->addWidget(card);
    }

    // Font card.
    {
        auto* card = new CardWidget(colors, column);
        m_fontCard = card;
        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(20, 16, 20, 18);
        lay->setSpacing(12);
        auto* title = new QLabel(Str::get(QStringLiteral("SettingFontHeader")), card);
        title->setObjectName(QStringLiteral("cardTitle"));
        lay->addWidget(title);

        auto* fields = new QHBoxLayout();
        fields->setSpacing(12);

        auto addField = [&](const QString& labelText, SelectButton* select, int stretch) {
            auto* f = new QVBoxLayout();
            f->setSpacing(4);
            auto* label = new QLabel(labelText, card);
            label->setObjectName(QStringLiteral("fieldLabel"));
            f->addWidget(label);
            f->addWidget(select);
            fields->addLayout(f, stretch);
        };

        m_familySelect = new SelectButton(colors, {fontFamily}, 0, card);
        m_familySelect->setMinimumWidth(220);
        m_styleSelect = new SelectButton(colors, styleNames(), fontStyle, card);
        m_sizeSelect = new SelectButton(colors, sizeNames(fontPointSize),
                                        sizeNames(fontPointSize).indexOf(QString::number(fontPointSize)),
                                        card);
        addField(Str::get(QStringLiteral("SettingFontFamilyHeader")), m_familySelect, 3);
        addField(Str::get(QStringLiteral("SettingFontStyleHeader")), m_styleSelect, 2);
        addField(Str::get(QStringLiteral("SettingFontSizeHeader")), m_sizeSelect, 1);
        lay->addLayout(fields);

        m_preview = new FontPreview(colors, card);
        lay->addWidget(m_preview);

        m_familySelect->setOnChange([this](int) { emitFontChanged(); });
        m_styleSelect->setOnChange([this](int) { emitFontChanged(); });
        m_sizeSelect->setOnChange([this](int) { emitFontChanged(); });

        const int style = m_styleSelect->currentIndex();
        QFont previewFont;
        previewFont.setFamilies({fontFamily});
        previewFont.setPointSize(fontPointSize);
        previewFont.setBold(style == StyleBold || style == StyleBoldItalic);
        previewFont.setItalic(style == StyleItalic || style == StyleBoldItalic);
        m_preview->setPreviewFont(previewFont);

        col->addWidget(card);
    }

    // Word wrap card.
    {
        auto* card = new CardWidget(colors, column);
        auto* lay = new QHBoxLayout(card);
        lay->setContentsMargins(20, 14, 20, 14);
        lay->setSpacing(16);
        auto* left = new QVBoxLayout();
        left->setSpacing(2);
        auto* label = new QLabel(Str::get(QStringLiteral("SettingWordWrap")), card);
        label->setFont(uiFont(14, QFont::DemiBold));
        auto* desc = new QLabel(Str::get(QStringLiteral("SettingWordWrapDescription")), card);
        desc->setObjectName(QStringLiteral("secondary"));
        desc->setWordWrap(true);
        left->addWidget(label);
        left->addWidget(desc);
        lay->addLayout(left, 1);
        m_wrapToggle = new ToggleSwitch(colors, wordWrap, card);
        m_wrapToggle->setOnChange([this](bool on) {
            if (!m_suppress) {
                emit wordWrapChanged(on);
            }
        });
        lay->addWidget(m_wrapToggle, 0, Qt::AlignVCenter);
        col->addWidget(card);
    }

    // About card.
    {
        auto* card = new CardWidget(colors, column);
        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(20, 16, 20, 18);
        lay->setSpacing(10);
        auto* title = new QLabel(Str::get(QStringLiteral("SettingAboutHeader")), card);
        title->setObjectName(QStringLiteral("cardTitle"));
        lay->addWidget(title);
        auto* row = new QHBoxLayout();
        row->setSpacing(12);
        auto* icon = new QLabel(card);
        icon->setPixmap(QPixmap(QStringLiteral(":/assets/NotepadAppList-48.png"))
                            .scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        icon->setFixedSize(36, 36);
        row->addWidget(icon, 0, Qt::AlignVCenter);
        auto* info = new QVBoxLayout();
        info->setSpacing(1);
        auto* name = new QLabel(Str::get(QStringLiteral("NotepadName")), card);
        name->setFont(uiFont(14, QFont::DemiBold));
        auto* version = new QLabel(QStringLiteral("11.2609.11.0"), card);
        version->setObjectName(QStringLiteral("secondary"));
        info->addWidget(name);
        info->addWidget(version);
        row->addLayout(info, 1);
        auto* aboutBtn = new QPushButton(Str::get(QStringLiteral("AboutDialogTitle")), card);
        aboutBtn->setCursor(Qt::PointingHandCursor);
        connect(aboutBtn, &QPushButton::clicked, this, [this]() { emit aboutRequested(); });
        row->addWidget(aboutBtn, 0, Qt::AlignVCenter);
        lay->addLayout(row);
        col->addWidget(card);
    }

    col->addStretch(1);
    m_scroll->setWidget(content);
}

void SettingsPage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (!m_familiesLoaded) {
        loadFontFamilies();
    }
}

void SettingsPage::loadFontFamilies() {
    m_familiesLoaded = true;
    QStringList families = QFontDatabase::families();
    const QString current = m_familySelect->currentText();
    if (!current.isEmpty() && !families.contains(current)) {
        families.prepend(current);
    }
    const int idx = families.indexOf(current);
    m_familySelect->setOptions(families, idx >= 0 ? idx : 0);
}

void SettingsPage::scrollToFont() {
    m_scroll->ensureWidgetVisible(m_fontCard, 0, 20);
}

void SettingsPage::setWordWrap(bool on) {
    if (!m_wrapToggle) {
        return;
    }
    m_suppress = true;
    m_wrapToggle->setChecked(on);
    m_suppress = false;
}

void SettingsPage::refreshTheme() {
    const QList<QWidget*> children = findChildren<QWidget*>();
    for (QWidget* w : children) {
        w->update();
    }
    update();
}

void SettingsPage::emitFontChanged() {
    const QString family = m_familySelect->currentText();
    const int style = m_styleSelect->currentIndex();
    const int size = m_sizeSelect->currentText().toInt();
    if (m_preview) {
        QFont f;
        f.setFamilies({family});
        f.setPointSize(size);
        f.setBold(style == StyleBold || style == StyleBoldItalic);
        f.setItalic(style == StyleItalic || style == StyleBoldItalic);
        m_preview->setPreviewFont(f);
    }
    emit fontChanged(family, style, size);
}
