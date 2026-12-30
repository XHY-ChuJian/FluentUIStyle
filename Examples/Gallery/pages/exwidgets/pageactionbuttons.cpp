#include "pageactionbuttons.h"

#include "fluentui3styleproperties.h"

#include <exdelaybutton.h>
#include <exfonticon.h>
#include <exprogressbutton.h>

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>

namespace
{

QWidget* makeCard( QWidget* parent )
{
    auto* card = new QWidget( parent );
    card->setProperty( "isCard", true );
    card->setAttribute( Qt::WA_StyledBackground, true );
    return card;
}

QLabel* makeSectionTitle( const QString& text, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    QFont font = label->font();
    font.setBold( true );
    font.setPixelSize( 14 );
    label->setFont( font );
    return label;
}

QLabel* makeDescriptionLabel( const QString& text, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    label->setWordWrap( true );
    QPalette pal = label->palette();
    pal.setColor( QPalette::WindowText, pal.color( QPalette::Mid ) );
    label->setPalette( pal );
    return label;
}

} // namespace

PageActionButtons::PageActionButtons( QWidget* parent )
    : QFrame( parent )
{
    setFrameShape( QFrame::StyledPanel );

    auto* rootLayout = new QVBoxLayout( this );
    rootLayout->setContentsMargins( 0, 0, 0, 0 );

    auto* scrollArea = new QScrollArea( this );
    scrollArea->setWidgetResizable( true );
    scrollArea->setFrameShape( QFrame::NoFrame );
    scrollArea->setAutoFillBackground( false );
    scrollArea->viewport()->setAutoFillBackground( false );
    scrollArea->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    rootLayout->addWidget( scrollArea );

    auto* content = new QWidget( scrollArea );
    content->setAutoFillBackground( false );
    content->setAttribute( Qt::WA_StyledBackground, false );
    auto* mainLayout = new QVBoxLayout( content );
    mainLayout->setContentsMargins( 20, 20, 20, 20 );
    mainLayout->setSpacing( 16 );

    auto* pageTitle = new QLabel( tr( "延时 / 进度按钮" ), content );
    QFont titleFont = pageTitle->font();
    titleFont.setPointSize( 16 );
    titleFont.setBold( true );
    pageTitle->setFont( titleFont );
    mainLayout->addWidget( pageTitle );
    mainLayout->addWidget( makeDescriptionLabel( tr( "长按确认、延时取消、加载进度与倒计时冷却按钮。" ), content ) );

    // =========================================================================
    // 卡片 1：ExDelayButton（长按确认 + 点击延时可撤销）
    // =========================================================================
    auto* delayCard = makeCard( content );
    auto* delayLayout = new QVBoxLayout( delayCard );
    delayLayout->setContentsMargins( 16, 16, 16, 16 );
    delayLayout->setSpacing( 12 );
    delayLayout->addWidget( makeSectionTitle( tr( "ExDelayButton" ), delayCard ) );
    delayLayout->addWidget( makeDescriptionLabel(
        tr( "长按或点击延时确认，中途松手或再次点击可取消。" ),
        delayCard ) );

    auto* delayStatusLabel = new QLabel( tr( "状态：等待操作" ), delayCard );
    delayStatusLabel->setWordWrap( true );

    auto* delayRow = new QHBoxLayout();
    delayRow->setSpacing( 12 );

    // 1.1 长按删除（危险红背景填充）
    auto* holdDeleteBtn = new ExDelayButton( tr( "长按删除" ), delayCard );
    holdDeleteBtn->setMinimumHeight( 36 );
    holdDeleteBtn->setDelay( 1500 );
    holdDeleteBtn->setActiveText( tr( "继续按住 (%1s)" ) );
    holdDeleteBtn->setConfirmedText( tr( "已删除" ) );
    holdDeleteBtn->setProgressColor( QColor( 196, 43, 28 ) );
    holdDeleteBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Delete ) );
    connect( holdDeleteBtn, &ExDelayButton::activated, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[长按删除] 已触发 activated()" ) );
             } );
    connect( holdDeleteBtn, &ExDelayButton::canceled, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[长按删除] 松手或移出，已取消" ) );
             } );
    delayRow->addWidget( holdDeleteBtn );

    // 1.2 长按确认（Accent 主色 + 底部细条）
    auto* holdBottomBarBtn = new ExDelayButton( tr( "长按重启服务" ), delayCard );
    holdBottomBarBtn->setMinimumHeight( 36 );
    holdBottomBarBtn->setProperty( ButtonAccentStyleProperty, true );
    holdBottomBarBtn->setProgressStyle( ExDelayButton::BottomBar );
    holdBottomBarBtn->setDelay( 1800 );
    holdBottomBarBtn->setActiveText( tr( "重启中 %3%" ) );
    holdBottomBarBtn->setConfirmedText( tr( "已触发重启" ) );
    connect( holdBottomBarBtn, &ExDelayButton::activated, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[长按重启服务] 已触发 activated()" ) );
             } );
    connect( holdBottomBarBtn, &ExDelayButton::canceled, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[长按重启服务] 已取消" ) );
             } );
    delayRow->addWidget( holdBottomBarBtn );

    // 1.3 点击延时可撤销（3 秒内再次点击取消）
    auto* clickDelayBtn = new ExDelayButton( tr( "延时发送" ), delayCard );
    clickDelayBtn->setMinimumHeight( 36 );
    clickDelayBtn->setTriggerMode( ExDelayButton::ClickToDelay );
    clickDelayBtn->setDelay( 3000 );
    clickDelayBtn->setConfirmedText( tr( "已发送" ) );
    clickDelayBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Send ) );
    connect( clickDelayBtn, &ExDelayButton::activated, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[延时发送] 倒计时结束，已发送" ) );
             } );
    connect( clickDelayBtn, &ExDelayButton::canceled, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[延时发送] 已撤销发送" ) );
             } );
    delayRow->addWidget( clickDelayBtn );

    // 1.4 Checkable 模式（还原 QML DelayButton 勾选保持态）
    auto* checkableDelayBtn = new ExDelayButton( tr( "长按锁定" ), delayCard );
    checkableDelayBtn->setMinimumHeight( 36 );
    checkableDelayBtn->setCheckable( true );
    checkableDelayBtn->setDelay( 1200 );
    checkableDelayBtn->setConfirmedText( tr( "已锁定（点击解锁）" ) );
    checkableDelayBtn->setProperty( ButtonShapeProperty, QLatin1String( ButtonShapeCapsule ) );
    connect( checkableDelayBtn, &ExDelayButton::activated, this, [delayStatusLabel]()
             {
                 delayStatusLabel->setText( tr( "状态：[长按锁定] 已进入勾选锁定态，再次点击可解锁" ) );
             } );
    delayRow->addWidget( checkableDelayBtn );
    delayRow->addStretch();

    delayLayout->addLayout( delayRow );
    delayLayout->addWidget( delayStatusLabel );
    mainLayout->addWidget( delayCard );

    // =========================================================================
    // 卡片 2：ExProgressButton — 加载状态与确定进度
    // =========================================================================
    auto* loadingCard = makeCard( content );
    auto* loadingLayout = new QVBoxLayout( loadingCard );
    loadingLayout->setContentsMargins( 16, 16, 16, 16 );
    loadingLayout->setSpacing( 12 );
    loadingLayout->addWidget( makeSectionTitle( tr( "ExProgressButton — 加载与进度" ), loadingCard ) );
    loadingLayout->addWidget( makeDescriptionLabel(
        tr( "支持加载旋转、确定进度与结果反馈。" ),
        loadingCard ) );

    auto* loadingRow = new QHBoxLayout();
    loadingRow->setSpacing( 12 );

    // 2.1 Start 位置 Loading -> 成功反馈
    auto* submitBtn = new ExProgressButton( tr( "提交表单" ), loadingCard );
    submitBtn->setMinimumHeight( 36 );
    submitBtn->setProperty( ButtonAccentStyleProperty, true );
    submitBtn->setLoadingPosition( ExProgressButton::Start );
    submitBtn->setLoadingText( tr( "提交中..." ) );
    connect( submitBtn, &QPushButton::clicked, this, [submitBtn]()
             {
                 submitBtn->setLoading( true );
                 QTimer::singleShot( 1800, submitBtn, [submitBtn]()
                                     {
                                         submitBtn->finishWithSuccess( tr( "提交成功" ) );
                                     } );
             } );
    loadingRow->addWidget( submitBtn );

    // 2.2 Center 位置 Loading + 防闪烁延迟 -> 失败反馈
    auto* syncBtn = new ExProgressButton( tr( "同步数据（居中）" ), loadingCard );
    syncBtn->setMinimumHeight( 36 );
    syncBtn->setLoadingPosition( ExProgressButton::Center );
    syncBtn->setLoadingDelay( 250 );
    connect( syncBtn, &QPushButton::clicked, this, [syncBtn]()
             {
                 syncBtn->setLoading( true );
                 QTimer::singleShot( 1800, syncBtn, [syncBtn]()
                                     {
                                         syncBtn->finishWithError( tr( "网络超时" ) );
                                     } );
             } );
    loadingRow->addWidget( syncBtn );

    // 2.3 确定进度（Fill 填充 + Accent 主按钮）
    auto* uploadFillBtn = new ExProgressButton( tr( "上传文件" ), loadingCard );
    uploadFillBtn->setMinimumHeight( 36 );
    uploadFillBtn->setProperty( ButtonAccentStyleProperty, true );
    uploadFillBtn->setProgressStyle( ExProgressButton::Fill );
    uploadFillBtn->setProgressTextFormat( tr( "上传中 %1%" ) );
    auto* uploadTimer = new QTimer( uploadFillBtn );
    uploadTimer->setInterval( 70 );
    connect( uploadTimer, &QTimer::timeout, uploadFillBtn, [uploadFillBtn, uploadTimer]()
             {
                 const qreal next = uploadFillBtn->progress() + 0.05;
                 if ( next >= 1.0 )
                 {
                     uploadTimer->stop();
                     uploadFillBtn->setProgress( 1.0 );
                     uploadFillBtn->finishWithSuccess( tr( "上传完成" ) );
                 }
                 else
                 {
                     uploadFillBtn->setProgress( next );
                 }
             } );
    connect( uploadFillBtn, &QPushButton::clicked, uploadFillBtn, [uploadFillBtn, uploadTimer]()
             {
                 uploadFillBtn->startProgress( 0.0 );
                 uploadTimer->start();
             } );
    loadingRow->addWidget( uploadFillBtn );

    // 2.4 确定进度（BottomBar 细条）
    auto* downloadBarBtn = new ExProgressButton( tr( "下载更新" ), loadingCard );
    downloadBarBtn->setMinimumHeight( 36 );
    downloadBarBtn->setProgressStyle( ExProgressButton::BottomBar );
    downloadBarBtn->setProgressTextFormat( tr( "下载 %1%" ) );
    auto* downloadTimer = new QTimer( downloadBarBtn );
    downloadTimer->setInterval( 60 );
    connect( downloadTimer, &QTimer::timeout, downloadBarBtn, [downloadBarBtn, downloadTimer]()
             {
                 const qreal next = downloadBarBtn->progress() + 0.04;
                 if ( next >= 1.0 )
                 {
                     downloadTimer->stop();
                     downloadBarBtn->setProgress( 1.0 );
                     downloadBarBtn->finishWithSuccess( tr( "下载完成" ) );
                 }
                 else
                 {
                     downloadBarBtn->setProgress( next );
                 }
             } );
    connect( downloadBarBtn, &QPushButton::clicked, downloadBarBtn, [downloadBarBtn, downloadTimer]()
             {
                 downloadBarBtn->startProgress( 0.0 );
                 downloadTimer->start();
             } );
    loadingRow->addWidget( downloadBarBtn );
    loadingRow->addStretch();

    loadingLayout->addLayout( loadingRow );
    mainLayout->addWidget( loadingCard );

    // =========================================================================
    // 卡片 3：ExProgressButton — 倒计时冷却与异步串联
    // =========================================================================
    auto* cooldownCard = makeCard( content );
    auto* cooldownLayout = new QVBoxLayout( cooldownCard );
    cooldownLayout->setContentsMargins( 16, 16, 16, 16 );
    cooldownLayout->setSpacing( 12 );
    cooldownLayout->addWidget( makeSectionTitle( tr( "ExProgressButton — 冷却倒计时" ), cooldownCard ) );
    cooldownLayout->addWidget( makeDescriptionLabel(
        tr( "点击后进入倒计时冷却，可随时重置。" ),
        cooldownCard ) );

    auto* cooldownRow = new QHBoxLayout();
    cooldownRow->setSpacing( 12 );

    // 3.1 发送验证码（Loading -> 10s 退潮冷却）
    auto* otpBtn = new ExProgressButton( tr( "获取验证码" ), cooldownCard );
    otpBtn->setMinimumHeight( 36 );
    otpBtn->setLoadingText( tr( "发送中..." ) );
    otpBtn->setCooldownDuration( 10000 );
    otpBtn->setCooldownDirection( ExProgressButton::Drain );
    otpBtn->setCooldownTextFormat( tr( "重新获取 (%2s)" ) );
    connect( otpBtn, &QPushButton::clicked, otpBtn, [otpBtn]()
             {
                 otpBtn->setLoading( true );
                 QTimer::singleShot( 800, otpBtn, [otpBtn]()
                                     {
                                         if ( otpBtn->isLoading() )
                                         {
                                             otpBtn->startCooldown();
                                         }
                                     } );
             } );
    cooldownRow->addWidget( otpBtn );

    // 3.2 一键复位验证码冷却
    auto* resetOtpBtn = new QPushButton( tr( "立即重置冷却" ), cooldownCard );
    resetOtpBtn->setMinimumHeight( 36 );
    connect( resetOtpBtn, &QPushButton::clicked, otpBtn, &ExProgressButton::reset );
    cooldownRow->addWidget( resetOtpBtn );

    // 3.3 AutoCooldown + FillUp 填充冷却（防连点）
    auto* autoCooldownBtn = new ExProgressButton( tr( "刷新缓存" ), cooldownCard );
    autoCooldownBtn->setMinimumHeight( 36 );
    autoCooldownBtn->setAutoCooldown( true );
    autoCooldownBtn->setCooldownDuration( 5000 );
    autoCooldownBtn->setCooldownDirection( ExProgressButton::FillUp );
    autoCooldownBtn->setProgressStyle( ExProgressButton::BottomBar );
    autoCooldownBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Refresh ) );
    cooldownRow->addWidget( autoCooldownBtn );
    cooldownRow->addStretch();

    cooldownLayout->addLayout( cooldownRow );
    mainLayout->addWidget( cooldownCard );

    mainLayout->addStretch();
    scrollArea->setWidget( content );
}
