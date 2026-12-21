#include "findpanel.h"
#include "controls.h"
#include "editor.h"
#include "fonts.h"
#include "icons.h"
#include "uistrings.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

FindReplacePanel::FindReplacePanel(const ThemeColors* colors, QWidget* parent)
    : QWidget(parent), m_colors(colors) {
    setObjectName(QStringLiteral("findPanel"));
    setFixedWidth(430);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 8, 8, 8);
    outer->setSpacing(6);

    auto* findRow = new QHBoxLayout();
    findRow->setContentsMargins(0, 0, 0, 0);
    findRow->setSpacing(2);
    m_findEdit = new QLineEdit(this);
    m_findEdit->setObjectName(QStringLiteral("findField"));
    m_findEdit->setPlaceholderText(Str::get(QStringLiteral("FindText")));
    m_findEdit->setFixedHeight(28);
    m_findEdit->installEventFilter(this);
    findRow->addWidget(m_findEdit, 1);

    m_prevBtn = new IconButton(colors, IconGlyph::ChevronUp,
                               Str::get(QStringLiteral("SearchUpTip")), 11, this);
    m_nextBtn = new IconButton(colors, IconGlyph::ChevronDown,
                               Str::get(QStringLiteral("SearchDownTip")), 11, this);
    m_expandBtn = new IconButton(colors, IconGlyph::ChevronDown,
                                 Str::get(QStringLiteral("ExpandReplaceTip")), 11, this);
    m_closeBtn = new IconButton(colors, IconGlyph::Close, Str::get(QStringLiteral("Close")), 10,
                                this);
    findRow->addWidget(m_prevBtn);
    findRow->addWidget(m_nextBtn);
    findRow->addWidget(m_expandBtn);
    findRow->addWidget(m_closeBtn);
    outer->addLayout(findRow);

    m_replaceRow = new QWidget(this);
    auto* replaceLayout = new QHBoxLayout(m_replaceRow);
    replaceLayout->setContentsMargins(0, 0, 0, 0);
    replaceLayout->setSpacing(6);
    m_replaceEdit = new QLineEdit(m_replaceRow);
    m_replaceEdit->setObjectName(QStringLiteral("findField"));
    m_replaceEdit->setPlaceholderText(Str::get(QStringLiteral("ReplaceText")));
    m_replaceEdit->setFixedHeight(28);
    m_replaceEdit->installEventFilter(this);
    replaceLayout->addWidget(m_replaceEdit, 1);
    m_replaceBtn = new QPushButton(Str::get(QStringLiteral("ReplaceText")), m_replaceRow);
    m_replaceAllBtn = new QPushButton(Str::get(QStringLiteral("ReplaceAllText")), m_replaceRow);
    m_replaceBtn->setFixedHeight(28);
    m_replaceAllBtn->setFixedHeight(28);
    m_replaceBtn->setStyleSheet(QStringLiteral("padding: 2px 10px;"));
    m_replaceAllBtn->setStyleSheet(QStringLiteral("padding: 2px 10px;"));
    replaceLayout->addWidget(m_replaceBtn);
    replaceLayout->addWidget(m_replaceAllBtn);
    outer->addWidget(m_replaceRow);

    m_optionsRow = new QWidget(this);
    auto* optLayout = new QHBoxLayout(m_optionsRow);
    optLayout->setContentsMargins(2, 0, 0, 0);
    optLayout->setSpacing(12);
    m_matchCaseBox = new CheckBox(colors,
                                  Str::get(QStringLiteral("FindDialogMatchCaseMenuItemTitle")),
                                  false, m_optionsRow);
    m_wrapBox = new CheckBox(colors,
                             Str::get(QStringLiteral("FindDialogWrapAroundMenuItemTitle")), true,
                             m_optionsRow);
    optLayout->addWidget(m_matchCaseBox);
    optLayout->addWidget(m_wrapBox);
    optLayout->addStretch(1);
    outer->addWidget(m_optionsRow);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("secondary"));
    m_statusLabel->setVisible(false);
    outer->addWidget(m_statusLabel);

    m_replaceRow->hide();
    m_optionsRow->hide();

    m_prevBtn->setOnClick([this]() { findAgain(true); });
    m_nextBtn->setOnClick([this]() { findAgain(false); });
    m_expandBtn->setOnClick([this]() { setReplaceExpanded(!m_replaceExpanded); });
    m_closeBtn->setOnClick([this]() { closePanel(); });
    connect(m_replaceBtn, &QPushButton::clicked, this, &FindReplacePanel::replaceOne);
    connect(m_replaceAllBtn, &QPushButton::clicked, this, &FindReplacePanel::replaceAll);
    connect(m_findEdit, &QLineEdit::textChanged, this, [this]() {
        setStatus(QString(), false);
    });
    updateHeight();
}

bool FindReplacePanel::hasSearch() const {
    return m_findEdit && !m_findEdit->text().isEmpty();
}

void FindReplacePanel::open(bool replaceMode) {
    if (m_editor) {
        const QString selected = m_editor->textCursor().selectedText();
        if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator) &&
            !selected.contains(QLatin1Char('\n'))) {
            m_findEdit->setText(selected);
        }
    }
    setReplaceExpanded(replaceMode);
    setStatus(QString(), false);
    m_findEdit->setFocus(Qt::OtherFocusReason);
    m_findEdit->selectAll();
    show();
    raise();
    updateHeight();
}

void FindReplacePanel::closePanel() {
    hide();
    setStatus(QString(), false);
    emit closed();
}

void FindReplacePanel::setReplaceExpanded(bool expanded) {
    m_replaceExpanded = expanded;
    m_replaceRow->setVisible(expanded);
    m_optionsRow->setVisible(expanded);
    m_expandBtn->setGlyph(expanded ? IconGlyph::ChevronUp : IconGlyph::ChevronDown);
    m_expandBtn->setToolTip(expanded ? Str::get(QStringLiteral("CollapseReplaceTip"))
                                     : Str::get(QStringLiteral("ExpandReplaceTip")));
    updateHeight();
}

void FindReplacePanel::setStatus(const QString& text, bool error) {
    m_statusLabel->setObjectName(error ? QStringLiteral("errorLabel")
                                       : QStringLiteral("secondary"));
    m_statusLabel->style()->unpolish(m_statusLabel);
    m_statusLabel->style()->polish(m_statusLabel);
    m_statusLabel->setText(text);
    m_statusLabel->setVisible(!text.isEmpty());
    updateHeight();
}

void FindReplacePanel::updateHeight() {
    if (layout()) {
        layout()->activate();
        const int h = std::max(44, layout()->sizeHint().height());
        setFixedSize(430, h);
    }
}

void FindReplacePanel::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    paintRoundedRect(&p, r, 8.0, m_colors->popup, m_colors->popupBorder, 1.0);
}

void FindReplacePanel::refreshTheme() {
    update();
}

bool FindReplacePanel::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::KeyPress &&
        (watched == m_findEdit || watched == m_replaceEdit)) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            closePanel();
            return true;
        }
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            if (watched == m_findEdit) {
                findAgain(ke->modifiers() & Qt::ShiftModifier);
            } else {
                replaceOne();
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

bool FindReplacePanel::findAgain(bool backward) {
    if (!m_editor) {
        return false;
    }
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        m_findEdit->setFocus(Qt::OtherFocusReason);
        return false;
    }
    QTextDocument::FindFlags flags;
    if (backward) {
        flags |= QTextDocument::FindBackward;
    }
    if (m_matchCaseBox->isChecked()) {
        flags |= QTextDocument::FindCaseSensitively;
    }
    bool found = m_editor->find(needle, flags);
    if (!found && m_wrapBox->isChecked()) {
        QTextCursor c = m_editor->textCursor();
        c.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
        m_editor->setTextCursor(c);
        found = m_editor->find(needle, flags);
    }
    if (found) {
        setStatus(QString(), false);
    } else {
        setStatus(Str::get(QStringLiteral("CannotFindString"))
                      .replace(QStringLiteral("%%"), needle),
                  true);
    }
    return found;
}

void FindReplacePanel::replaceOne() {
    if (!m_editor) {
        return;
    }
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        m_findEdit->setFocus(Qt::OtherFocusReason);
        return;
    }
    const Qt::CaseSensitivity cs = m_matchCaseBox->isChecked() ? Qt::CaseSensitive
                                                               : Qt::CaseInsensitive;
    QTextCursor cursor = m_editor->textCursor();
    const bool selectionMatches =
        cursor.hasSelection() && cursor.selectedText().compare(needle, cs) == 0;
    if (!selectionMatches) {
        if (!findAgain(false)) {
            return;
        }
        cursor = m_editor->textCursor();
    }
    if (!cursor.hasSelection()) {
        return;
    }
    cursor.insertText(m_replaceEdit->text());
    m_editor->setTextCursor(cursor);
    const bool foundNext = findAgain(false);
    if (!foundNext && !m_findEdit->text().isEmpty()) {
        setStatus(Str::get(QStringLiteral("LastItemReplaced")), false);
    }
}

void FindReplacePanel::replaceAll() {
    if (!m_editor) {
        return;
    }
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        m_findEdit->setFocus(Qt::OtherFocusReason);
        return;
    }
    QTextDocument::FindFlags flags;
    if (m_matchCaseBox->isChecked()) {
        flags |= QTextDocument::FindCaseSensitively;
    }
    const QString replacement = m_replaceEdit->text();
    QTextDocument* doc = m_editor->document();
    QTextCursor editCursor(doc);
    editCursor.beginEditBlock();
    int count = 0;
    QTextCursor found = doc->find(needle, QTextCursor(doc), flags);
    while (!found.isNull()) {
        found.insertText(replacement);
        ++count;
        found = doc->find(needle, found, flags);
    }
    editCursor.endEditBlock();
    if (count == 0) {
        setStatus(Str::get(QStringLiteral("CannotFindString"))
                      .replace(QStringLiteral("%%"), needle),
                  true);
    } else {
        setStatus(Str::get(QStringLiteral("AllItemsReplaced")), false);
    }
}
