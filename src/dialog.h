#pragma once

#include "theme.h"

#include <QVector>
#include <QWidget>

#include <functional>

class QLabel;
class QVBoxLayout;

struct DialogButton {
    QString text;
    bool primary = false;
    bool cancel = false;
};

class ContentDialog : public QWidget {
    Q_OBJECT
public:
    ContentDialog(QWidget* parent, const ThemeColors* colors, const QString& title, QWidget* content,
                  QVector<DialogButton> buttons, std::function<bool()> validator = {});
    int exec();
    void relayoutCard();
    void triggerPrimary();
    void triggerCancel();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void handleButton(int index);
    void finish(int result);

    const ThemeColors* m_colors = nullptr;
    QWidget* m_card = nullptr;
    QVBoxLayout* m_cardLayout = nullptr;
    QVector<DialogButton> m_buttons;
    std::function<bool()> m_validator;
    int m_result = -1;
    int m_cancelIndex = -1;
    int m_primaryIndex = -1;
    class QEventLoop* m_loop = nullptr;
};
