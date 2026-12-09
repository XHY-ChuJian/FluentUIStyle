#pragma once

#include <QColor>
#include <QList>
#include <QMainWindow>
#include <QPair>

class QPushButton;

class DemoWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit DemoWindow( const QString& styleLine, QWidget* parent = nullptr );

private:
    /// 切换全局强调色并刷新 FluentUI3 样式
    void applyAccent( const QColor& color );
    /// 同步强调色切换按钮的高亮状态
    void syncAccentButtons();

    bool m_isVista = false;
    QList<QPair<QPushButton*, QColor>> m_accentButtons;
};
