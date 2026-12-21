#include "editor.h"

#include <QContextMenuEvent>

Editor::Editor(QWidget* parent) : QPlainTextEdit(parent) {
    setObjectName(QStringLiteral("editor"));
    setFrameShape(QFrame::NoFrame);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setCursorWidth(1);
    setTabChangesFocus(false);
    document()->setDocumentMargin(12);
}

void Editor::contextMenuEvent(QContextMenuEvent* event) {
    emit contextMenuRequested(event->globalPos());
    event->accept();
}
