#pragma once

#include <QWidget>

class ExTabBar;
class QMainWindow;
class QToolButton;

#ifdef TERMINALDEMO_ENABLE_FRAMELESS
namespace QWK {
class WidgetWindowAgent;
}
#endif

// 专用于标签页式无边框窗口的标题栏：左侧承载 ExTabBar，右侧放置窗口控制按钮
class TerminalTitleBar final : public QWidget {
    Q_OBJECT

public:
    TerminalTitleBar(QMainWindow *window, ExTabBar *tabBar, QWidget *parent = nullptr);
    ~TerminalTitleBar() override;

    QToolButton *themeButton() const { return m_themeButton; }
    QToolButton *pinButton() const { return m_pinButton; }

    void syncAppearance();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void setupWindowAgent();
    void updateMaxButton();
    void updateThemeButton(bool dark);
    void updatePinButton();
    void syncHeight();

    QMainWindow *m_window = nullptr;
    ExTabBar *m_tabBar = nullptr;
#ifdef TERMINALDEMO_ENABLE_FRAMELESS
    QWK::WidgetWindowAgent *m_windowAgent = nullptr;
#endif
    QToolButton *m_themeButton = nullptr;
    QToolButton *m_pinButton = nullptr;
    QToolButton *m_minButton = nullptr;
    QToolButton *m_maxButton = nullptr;
    QToolButton *m_closeButton = nullptr;
};
