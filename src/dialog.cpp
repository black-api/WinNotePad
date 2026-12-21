#include "dialog.h"
#include "controls.h"
#include "fonts.h"

#include <QEventLoop>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

ContentDialog::ContentDialog(QWidget* parent, const ThemeColors* colors, const QString& title,
                             QWidget* content, QVector<DialogButton> buttons,
                             std::function<bool()> validator)
    : QWidget(parent),
      m_colors(colors),
      m_buttons(std::move(buttons)),
      m_validator(std::move(validator)) {
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAutoFillBackground(false);
    setFocusPolicy(Qt::StrongFocus);
    setGeometry(parent->rect());

    m_card = new QWidget(this);
    m_card->setObjectName(QStringLiteral("dialogCard"));
    m_cardLayout = new QVBoxLayout(m_card);
    m_cardLayout->setContentsMargins(24, 24, 24, 24);
    m_cardLayout->setSpacing(16);

    auto* titleLabel = new QLabel(title, m_card);
    titleLabel->setObjectName(QStringLiteral("dialogTitle"));
    titleLabel->setWordWrap(true);
    m_cardLayout->addWidget(titleLabel);

    if (content) {
        content->setParent(m_card);
        m_cardLayout->addWidget(content);
    }
    m_cardLayout->addSpacing(4);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->setSpacing(8);
    buttonRow->addStretch(1);
    for (int i = 0; i < m_buttons.size(); ++i) {
        const DialogButton& spec = m_buttons.at(i);
        auto* btn = new QPushButton(spec.text, m_card);
        btn->setCursor(Qt::PointingHandCursor);
        if (spec.primary) {
            btn->setObjectName(QStringLiteral("primaryButton"));
            m_primaryIndex = i;
        }
        if (spec.cancel) {
            m_cancelIndex = i;
        }
        connect(btn, &QPushButton::clicked, this, [this, i]() { handleButton(i); });
        buttonRow->addWidget(btn);
    }
    m_cardLayout->addLayout(buttonRow);

    parent->installEventFilter(this);
}

void ContentDialog::relayoutCard() {
    if (!m_card || !parentWidget()) {
        return;
    }
    const int cardW = qBound(280, parentWidget()->width() - 64, 460);
    m_card->setFixedWidth(cardW);
    m_cardLayout->activate();
    const int cardH = m_cardLayout->sizeHint().height();
    m_card->setGeometry((width() - cardW) / 2, (height() - cardH) / 2, cardW, cardH);
    update();
}

void ContentDialog::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayoutCard();
}

int ContentDialog::exec() {
    if (parentWidget()) {
        setGeometry(parentWidget()->rect());
    }
    relayoutCard();
    m_result = -1;
    QEventLoop loop;
    m_loop = &loop;
    show();
    raise();
    setFocus(Qt::OtherFocusReason);
    loop.exec();
    m_loop = nullptr;
    hide();
    return m_result;
}

void ContentDialog::triggerPrimary() {
    if (m_primaryIndex >= 0) {
        handleButton(m_primaryIndex);
    }
}

void ContentDialog::triggerCancel() {
    finish(m_cancelIndex >= 0 ? m_cancelIndex : -1);
}

void ContentDialog::finish(int result) {
    m_result = result;
    if (m_loop) {
        m_loop->quit();
    }
}

void ContentDialog::handleButton(int index) {
    if (index == m_primaryIndex && m_validator) {
        if (!m_validator()) {
            relayoutCard();
            return;
        }
    }
    finish(index);
}

void ContentDialog::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), m_colors->scrim);
    if (m_card) {
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(m_card->geometry()).adjusted(0.5, 0.5, -0.5, -0.5);
        paintRoundedRect(&p, r, 8.0, m_colors->card, m_colors->cardBorder, 1.0);
    }
}

void ContentDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        finish(m_cancelIndex >= 0 ? m_cancelIndex : -1);
        event->accept();
        return;
    }
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
        m_primaryIndex >= 0) {
        handleButton(m_primaryIndex);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Tab) {
        QWidget::keyPressEvent(event);
        return;
    }
    QWidget::keyPressEvent(event);
}

bool ContentDialog::eventFilter(QObject* watched, QEvent* event) {
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        if (parentWidget()) {
            setGeometry(parentWidget()->rect());
        }
        relayoutCard();
    }
    return QWidget::eventFilter(watched, event);
}
