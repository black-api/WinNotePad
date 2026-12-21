#pragma once

#include "theme.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class Editor;
class IconButton;
class CheckBox;

class FindReplacePanel : public QWidget {
    Q_OBJECT
public:
    FindReplacePanel(const ThemeColors* colors, QWidget* parent = nullptr);
    void setEditor(Editor* editor) { m_editor = editor; }
    void open(bool replaceMode);
    void closePanel();
    bool findAgain(bool backward);
    bool hasSearch() const;
    void refreshTheme();

signals:
    void closed();

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setReplaceExpanded(bool expanded);
    void replaceOne();
    void replaceAll();
    void setStatus(const QString& text, bool error);
    void updateHeight();

    const ThemeColors* m_colors = nullptr;
    Editor* m_editor = nullptr;

    QLineEdit* m_findEdit = nullptr;
    QLineEdit* m_replaceEdit = nullptr;
    IconButton* m_prevBtn = nullptr;
    IconButton* m_nextBtn = nullptr;
    IconButton* m_expandBtn = nullptr;
    IconButton* m_closeBtn = nullptr;
    QWidget* m_replaceRow = nullptr;
    QWidget* m_optionsRow = nullptr;
    QPushButton* m_replaceBtn = nullptr;
    QPushButton* m_replaceAllBtn = nullptr;
    QLabel* m_statusLabel = nullptr;
    CheckBox* m_matchCaseBox = nullptr;
    CheckBox* m_wrapBox = nullptr;
    bool m_replaceExpanded = false;
};
