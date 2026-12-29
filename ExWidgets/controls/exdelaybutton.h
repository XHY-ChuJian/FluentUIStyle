#pragma once

#include "exwidgets_global.h"
#include "exwidgetsmacros.h"

#include <QColor>
#include <QPushButton>
#include <QScopedPointer>
#include <QString>

class QEvent;
class QFocusEvent;
class QHideEvent;
class QIcon;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

class ExDelayButtonPrivate;

/**
 * @brief 防误触延时确认按钮（继承 QPushButton，按 d 指针设计）。
 *
 * 对标 Qt Quick Controls 的 DelayButton（delay / progress / activated / checkable），
 * 并融合现代 Web Hold-to-Confirm 与点击延时可撤销交互：
 * - HoldToConfirm：按住读条，未满松手或拖出自动回弹取消，读满发射 activated()。
 * - ClickToDelay：点击启动倒计时读条，期间再点或按 Esc 可撤销，读满发射 activated()。
 */
class EXWIDGETS_EXPORT ExDelayButton : public QPushButton
{
    Q_OBJECT

public:
    enum TriggerMode
    {
        HoldToConfirm = 0, // 长按读条确认（对应 QML DelayButton）
        ClickToDelay       // 点击启动延时读条，期间再点可取消
    };
    Q_ENUM( TriggerMode )

    enum ProgressStyle
    {
        Fill = 0,  // 圆角裁剪背景填充
        BottomBar  // 底部内缘细进度条
    };
    Q_ENUM( ProgressStyle )

    enum State
    {
        Idle = 0,  // 空闲
        Active,    // 读条中
        Confirmed  // 已读满确认
    };
    Q_ENUM( State )

    // 触发模式，默认 HoldToConfirm。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( TriggerMode, triggerMode, triggerMode, setTriggerMode, triggerModeChanged )

    // 进度绘制方式，默认 Fill。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( ProgressStyle, progressStyle, progressStyle, setProgressStyle, progressStyleChanged )

    // 触发所需延时（毫秒），默认 1500 ms。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, delay, delay, setDelay, delayChanged )

    // 确认后自动复位延迟（毫秒），默认 1200 ms；0 表示不自动复位。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, resetDelay, resetDelay, setResetDelay, resetDelayChanged )

    // 读条中文案模板（不修改原 text()）：%1=剩余秒数向上取整、%2=原 text()、%3=百分比整数。
    // 为空时 HoldToConfirm 保留原文本，ClickToDelay 默认显示“取消 (%1s)”。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, activeText, activeText, setActiveText, activeTextChanged )

    // 确认停留期显示文案（空字符串保留原 text()）。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, confirmedText, confirmedText, setConfirmedText, confirmedTextChanged )

    // 进度自定义颜色；无效 QColor 表示自动跟随主题与按钮表面对比度。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QColor, progressColor, progressColor, setProgressColor, progressColorChanged )

    // 当前归一化进度（0.0 ~ 1.0）。
    EXWIDGETS_DECLARE_READONLY_PROPERTY_D_NOTIFY( qreal, progress, progress, progressChanged )

    // 当前状态。
    EXWIDGETS_DECLARE_READONLY_PROPERTY_D_NOTIFY( State, state, state, stateChanged )

    explicit ExDelayButton( QWidget* parent = nullptr );
    explicit ExDelayButton( const QString& text, QWidget* parent = nullptr );
    ExDelayButton( const QIcon& icon, const QString& text, QWidget* parent = nullptr );
    ~ExDelayButton() override;

    // 读条剩余毫秒数（非 Active 时为 0）。
    [[nodiscard]] int remainingMilliseconds() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

public Q_SLOTS:
    // 中止当前读条并回弹取消（仅 Active 状态有效，发射 canceled()）。
    void cancel();
    // 立即复位回 Idle 并清零进度（checkable 勾选态也会同步取消勾选）。
    void reset();

Q_SIGNALS:
    // 进度达到 1.0 时发射（对应 QML DelayButton::activated()）。
    void activated();
    // 读条未完成被中止时发射。
    void canceled();

protected:
    void paintEvent( QPaintEvent* event ) override;
    void mousePressEvent( QMouseEvent* event ) override;
    void mouseMoveEvent( QMouseEvent* event ) override;
    void mouseReleaseEvent( QMouseEvent* event ) override;
    void keyPressEvent( QKeyEvent* event ) override;
    void keyReleaseEvent( QKeyEvent* event ) override;
    void focusOutEvent( QFocusEvent* event ) override;
    void hideEvent( QHideEvent* event ) override;
    void changeEvent( QEvent* event ) override;

private:
    Q_DECLARE_PRIVATE( ExDelayButton )
    QScopedPointer<ExDelayButtonPrivate> d_ptr;
};
