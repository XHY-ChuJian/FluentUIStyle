#pragma once

#include "exwidgets_global.h"
#include "exwidgetsmacros.h"

#include <QColor>
#include <QPushButton>
#include <QScopedPointer>
#include <QString>

class QEvent;
class QHideEvent;
class QIcon;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QShowEvent;

class ExProgressButtonPrivate;

/**
 * @brief 多状态加载 / 进度 / 冷却按钮（继承 QPushButton，按 d 指针设计）。
 *
 * 对标主流组件库的标准接口与交互规范：
 * - Loading：旋转圆环 + Start/Center/End 排布（MUI）+ loadingDelay 防闪烁（Ant Design）。
 * - Progress：0.0~1.0 确定进度，Fill 填充（Quasar）与 BottomBar 细条，自动适配对比度。
 * - Cooldown：高精度倒计时冷却，支持 Drain/FillUp 方向与 autoCooldown 防连点。
 * - Succeeded / Failed：短暂结果图标反馈后自动复位（Ladda）。
 */
class EXWIDGETS_EXPORT ExProgressButton : public QPushButton
{
    Q_OBJECT

public:
    enum State
    {
        Idle = 0,  // 空闲可点击
        Loading,   // 不确定加载中（旋转圆环）
        Progress,  // 确定进度中（0.0 ~ 1.0）
        Cooldown,  // 倒计时冷却中
        Succeeded, // 成功短暂反馈
        Failed     // 失败短暂反馈
    };
    Q_ENUM( State )

    enum LoadingPosition
    {
        Start = 0, // 文本左侧
        Center,    // 居中显示（隐藏文本）
        End        // 文本右侧
    };
    Q_ENUM( LoadingPosition )

    enum ProgressStyle
    {
        Fill = 0,  // 圆角裁剪背景填充
        BottomBar  // 底部内缘细进度条
    };
    Q_ENUM( ProgressStyle )

    enum CooldownDirection
    {
        Drain = 0, // 1.0 -> 0.0 退潮
        FillUp     // 0.0 -> 1.0 填充
    };
    Q_ENUM( CooldownDirection )

    // 是否处于加载态（支持配合 loadingDelay 防闪烁）。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( bool, loading, isLoading, setLoading, loadingChanged )

    // 防闪烁延迟（毫秒），默认 0 ms。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, loadingDelay, loadingDelay, setLoadingDelay, loadingDelayChanged )

    // 加载圆环位置，默认 Start。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( LoadingPosition, loadingPosition, loadingPosition, setLoadingPosition, loadingPositionChanged )

    // 加载态文案（空字符串时 Start/End 保留原 text()，Center 仅显示圆环）。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, loadingText, loadingText, setLoadingText, loadingTextChanged )

    // 确定进度（0.0 ~ 1.0）；非冷却态设为 > 0.0 时自动切入 Progress 状态。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( qreal, progress, progress, setProgress, progressChanged )

    // 进度绘制样式，默认 Fill。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( ProgressStyle, progressStyle, progressStyle, setProgressStyle, progressStyleChanged )

    // 自定义进度色；无效 QColor 表示自动跟随主题与按钮表面对比度。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QColor, progressColor, progressColor, setProgressColor, progressColorChanged )

    // 确定进度文案模板（空字符串保留原 text()）：%1=百分比整数 0~100，%2=原 text()。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, progressTextFormat, progressTextFormat, setProgressTextFormat, progressTextFormatChanged )

    // 默认冷却时长（毫秒），默认 60000 ms。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, cooldownDuration, cooldownDuration, setCooldownDuration, cooldownDurationChanged )

    // 是否在正常点击后自动进入冷却，默认 false。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( bool, autoCooldown, isAutoCooldown, setAutoCooldown, autoCooldownChanged )

    // 冷却进度方向，默认 Drain。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( CooldownDirection, cooldownDirection, cooldownDirection, setCooldownDirection, cooldownDirectionChanged )

    // 冷却文案模板，默认 "%1 (%2s)"：%1=原 text()，%2=剩余秒数向上取整；空字符串保留原 text()。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, cooldownTextFormat, cooldownTextFormat, setCooldownTextFormat, cooldownTextFormatChanged )

    // Succeeded / Failed 自动复位停留时长（毫秒），默认 1500 ms；0 表示不自动复位。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, feedbackDuration, feedbackDuration, setFeedbackDuration, feedbackDurationChanged )

    // 当前只读状态。
    EXWIDGETS_DECLARE_READONLY_PROPERTY_D_NOTIFY( State, state, state, stateChanged )

    explicit ExProgressButton( QWidget* parent = nullptr );
    explicit ExProgressButton( const QString& text, QWidget* parent = nullptr );
    ExProgressButton( const QIcon& icon, const QString& text, QWidget* parent = nullptr );
    ~ExProgressButton() override;

    // 处于 Loading（含 loadingDelay 挂起期）、Progress、Cooldown、Succeeded、Failed 时返回 true。
    [[nodiscard]] bool isBusy() const;
    // 冷却期剩余毫秒数（非冷却态为 0）。
    [[nodiscard]] int remainingMilliseconds() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

public Q_SLOTS:
    void startProgress( qreal initialProgress = 0.0 );
    void startCooldown( int durationMs = -1 );
    void stopCooldown();
    void finishWithSuccess( const QString& text = QString(), int durationMs = -1 );
    void finishWithError( const QString& text = QString(), int durationMs = -1 );
    void reset();

Q_SIGNALS:
    void cooldownStarted( int durationMs );
    void cooldownFinished();

protected:
    void paintEvent( QPaintEvent* event ) override;
    void mousePressEvent( QMouseEvent* event ) override;
    void mouseReleaseEvent( QMouseEvent* event ) override;
    void keyPressEvent( QKeyEvent* event ) override;
    void keyReleaseEvent( QKeyEvent* event ) override;
    void showEvent( QShowEvent* event ) override;
    void hideEvent( QHideEvent* event ) override;
    void changeEvent( QEvent* event ) override;

private:
    Q_DECLARE_PRIVATE( ExProgressButton )
    QScopedPointer<ExProgressButtonPrivate> d_ptr;
};
