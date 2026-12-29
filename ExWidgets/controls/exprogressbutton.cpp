#include "exprogressbutton.h"

#include "exbuttonoverlay_p.h"

#include <QEasingCurve>
#include <QElapsedTimer>
#include <QEvent>
#include <QFontMetrics>
#include <QHideEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPen>
#include <QPointer>
#include <QShowEvent>
#include <QStyle>
#include <QStyleOptionButton>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>

#include <cmath>
#include <functional>

namespace
{

constexpr int FrameIntervalMs = 16;
constexpr int SpinnerCycleMs = 1100;
constexpr int ProgressSmoothDurationMs = 140;
constexpr int MaxLoadingDelayMs = 10000;
constexpr int MinCooldownMs = 500;
constexpr int MaxCooldownMs = 3600000;
constexpr int MaxFeedbackDurationMs = 60000;
constexpr int IndicatorTextSpacing = 8;
constexpr qreal TwoPi = 6.28318530717958647692;

void drawSpinner( QPainter* painter, const QRectF& rect, qreal phase, const QColor& color )
{
    painter->save();
    painter->setRenderHint( QPainter::Antialiasing, true );

    const qreal penW = qBound( 1.6, rect.width() * 0.14, 2.4 );
    const QRectF arcRect = rect.adjusted( penW * 0.5, penW * 0.5, -penW * 0.5, -penW * 0.5 );

    QColor track = color;
    track.setAlphaF( track.alphaF() * 0.18 );
    painter->setPen( QPen( track, penW, Qt::SolidLine, Qt::RoundCap ) );
    painter->setBrush( Qt::NoBrush );
    painter->drawEllipse( arcRect );

    const qreal norm = phase - std::floor( phase );
    const qreal startDeg = 90.0 - norm * 360.0;
    const qreal spanDeg = -( 75.0 + 135.0 * ( 0.5 - 0.5 * std::cos( norm * TwoPi ) ) );
    painter->setPen( QPen( color, penW, Qt::SolidLine, Qt::RoundCap ) );
    painter->drawArc( arcRect, qRound( startDeg * 16.0 ), qRound( spanDeg * 16.0 ) );
    painter->restore();
}

void drawStatusGlyph( QPainter* painter, const QRectF& rect, bool success, const QColor& color )
{
    painter->save();
    painter->setRenderHint( QPainter::Antialiasing, true );

    const qreal penW = qBound( 1.6, rect.width() * 0.14, 2.4 );
    painter->setPen( QPen( color, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
    painter->setBrush( Qt::NoBrush );

    if ( success )
    {
        QPainterPath check;
        check.moveTo( rect.left() + rect.width() * 0.18, rect.top() + rect.height() * 0.54 );
        check.lineTo( rect.left() + rect.width() * 0.42, rect.top() + rect.height() * 0.78 );
        check.lineTo( rect.left() + rect.width() * 0.84, rect.top() + rect.height() * 0.26 );
        painter->drawPath( check );
    }
    else
    {
        const qreal inset = rect.width() * 0.22;
        painter->drawLine( QPointF( rect.left() + inset, rect.top() + inset ),
                           QPointF( rect.right() - inset, rect.bottom() - inset ) );
        painter->drawLine( QPointF( rect.right() - inset, rect.top() + inset ),
                           QPointF( rect.left() + inset, rect.bottom() - inset ) );
    }
    painter->restore();
}

// 统一的“图标指示器 + 居中省略文案”排版绘制，供 Loading 与 Succeeded/Failed 共享。
void paintIndicatorWithText( QPainter* painter,
                             const QRect& contentsRect,
                             const QFont& font,
                             const QString& text,
                             const QColor& textColor,
                             qreal indicatorSize,
                             bool indicatorOnRight,
                             const std::function<void( const QRectF& )>& drawIndicator )
{
    if ( text.isEmpty() )
    {
        const QRectF rect( contentsRect.center().x() - indicatorSize * 0.5,
                           contentsRect.center().y() - indicatorSize * 0.5,
                           indicatorSize,
                           indicatorSize );
        drawIndicator( rect );
        return;
    }

    const QFontMetrics fm( font );
    const int maxTextW = qMax( 0, contentsRect.width() - qCeil( indicatorSize ) - IndicatorTextSpacing - 4 );
    const QString elided = fm.elidedText( text, Qt::ElideRight, maxTextW );
    const int textW = fm.horizontalAdvance( elided );
    const qreal startX = contentsRect.center().x() - ( indicatorSize + IndicatorTextSpacing + textW ) * 0.5;
    const qreal cy = contentsRect.center().y();

    const QRectF indRect = indicatorOnRight
                               ? QRectF( startX + textW + IndicatorTextSpacing, cy - indicatorSize * 0.5, indicatorSize, indicatorSize )
                               : QRectF( startX, cy - indicatorSize * 0.5, indicatorSize, indicatorSize );
    const QRectF textRect = indicatorOnRight
                                ? QRectF( startX, contentsRect.top(), textW + 2, contentsRect.height() )
                                : QRectF( indRect.right() + IndicatorTextSpacing, contentsRect.top(), textW + 2, contentsRect.height() );

    drawIndicator( indRect );
    painter->setPen( textColor );
    painter->setFont( font );
    painter->drawText( textRect, Qt::AlignVCenter | Qt::AlignLeft, elided );
}

} // namespace

class ExProgressButtonPrivate
{
public:
    explicit ExProgressButtonPrivate( ExProgressButton* qPtr )
        : q( qPtr )
    {
    }

    void init();
    void clearTransientState( bool clearLoading );
    void setState( ExProgressButton::State newState );
    void setLoadingFlag( bool value );
    void setProgressInternal( qreal value, bool animate );
    void updateFrameTimer();
    void tickFrame();
    void completeCooldown();
    void enterFeedback( ExProgressButton::State target, const QString& text, int durationMs );
    void resetAll();

    [[nodiscard]] int resolvedIndicatorSize() const;
    [[nodiscard]] int remainingMs() const;
    [[nodiscard]] qreal visualProgressRatio() const;
    [[nodiscard]] QString displayText() const;

    ExProgressButton* q = nullptr;

    ExProgressButton::State state = ExProgressButton::Idle;
    ExProgressButton::LoadingPosition loadingPosition = ExProgressButton::Start;
    ExProgressButton::ProgressStyle progressStyle = ExProgressButton::Fill;
    ExProgressButton::CooldownDirection cooldownDirection = ExProgressButton::Drain;

    bool loading = false;
    bool loadingPending = false;
    int loadingDelay = 0;
    QString loadingText;

    qreal progress = 0.0;
    qreal visualProgress = 0.0;
    QColor progressColor;
    QString progressTextFormat;

    int cooldownDuration = 60000;
    int activeCooldownTotalMs = 60000;
    bool autoCooldown = false;
    bool cooldownConfigured = false;
    QString cooldownTextFormat = QStringLiteral( "%1 (%2s)" );

    int feedbackDuration = 1500;
    QString feedbackText;

    QTimer* frameTimer = nullptr;
    QTimer* loadingDelayTimer = nullptr;
    QTimer* cooldownFinishTimer = nullptr;
    QTimer* feedbackTimer = nullptr;
    QVariantAnimation* progressAnim = nullptr;

    QElapsedTimer spinnerElapsed;
    qreal spinnerPhase = 0.0;
    QElapsedTimer cooldownElapsed;
};

void ExProgressButtonPrivate::init()
{
    frameTimer = new QTimer( q );
    frameTimer->setInterval( FrameIntervalMs );
    frameTimer->setTimerType( Qt::PreciseTimer );
    QObject::connect( frameTimer, &QTimer::timeout, q, [this] { tickFrame(); } );

    loadingDelayTimer = new QTimer( q );
    loadingDelayTimer->setSingleShot( true );
    QObject::connect( loadingDelayTimer, &QTimer::timeout, q, [this]
                      {
                          if ( loadingPending && loading )
                          {
                              loadingPending = false;
                              spinnerPhase = 0.0;
                              spinnerElapsed.start();
                              setState( ExProgressButton::Loading );
                          }
                      } );

    cooldownFinishTimer = new QTimer( q );
    cooldownFinishTimer->setSingleShot( true );
    QObject::connect( cooldownFinishTimer, &QTimer::timeout, q, [this]
                      {
                          if ( state == ExProgressButton::Cooldown )
                          {
                              completeCooldown();
                          }
                      } );

    feedbackTimer = new QTimer( q );
    feedbackTimer->setSingleShot( true );
    QObject::connect( feedbackTimer, &QTimer::timeout, q, [this]
                      {
                          if ( state == ExProgressButton::Succeeded || state == ExProgressButton::Failed )
                          {
                              resetAll();
                          }
                      } );

    progressAnim = new QVariantAnimation( q );
    progressAnim->setDuration( ProgressSmoothDurationMs );
    progressAnim->setEasingCurve( QEasingCurve::OutCubic );
    QObject::connect( progressAnim, &QVariantAnimation::valueChanged, q, [this]( const QVariant& v )
                      {
                          visualProgress = qBound( 0.0, v.toReal(), 1.0 );
                          q->update();
                      } );
}

void ExProgressButtonPrivate::clearTransientState( bool clearLoading )
{
    loadingDelayTimer->stop();
    cooldownFinishTimer->stop();
    feedbackTimer->stop();
    progressAnim->stop();
    loadingPending = false;
    feedbackText.clear();
    q->setDown( false );
    if ( clearLoading )
    {
        setLoadingFlag( false );
    }
}

void ExProgressButtonPrivate::setState( ExProgressButton::State newState )
{
    if ( state == newState )
    {
        return;
    }
    state = newState;
    updateFrameTimer();
    q->update();
    emit q->stateChanged( state );
}

void ExProgressButtonPrivate::setLoadingFlag( bool value )
{
    if ( loading == value )
    {
        return;
    }
    loading = value;
    emit q->loadingChanged( loading );
}

void ExProgressButtonPrivate::setProgressInternal( qreal value, bool animate )
{
    value = qBound( 0.0, value, 1.0 );
    const bool changed = !qFuzzyCompare( progress + 1.0, value + 1.0 );
    progress = value;

    if ( animate && q->isVisible() && state == ExProgressButton::Progress )
    {
        if ( !qFuzzyCompare( visualProgress + 1.0, progress + 1.0 ) )
        {
            progressAnim->stop();
            progressAnim->setStartValue( visualProgress );
            progressAnim->setEndValue( progress );
            progressAnim->start();
        }
    }
    else
    {
        progressAnim->stop();
        if ( !qFuzzyCompare( visualProgress + 1.0, progress + 1.0 ) || changed )
        {
            visualProgress = progress;
            q->update();
        }
    }

    if ( changed )
    {
        emit q->progressChanged( progress );
    }
}

void ExProgressButtonPrivate::updateFrameTimer()
{
    const bool needsFrames = q->isVisible()
                             && ( ( state == ExProgressButton::Loading && q->isEnabled() )
                                  || state == ExProgressButton::Cooldown );
    if ( needsFrames && !frameTimer->isActive() )
    {
        if ( state == ExProgressButton::Loading )
        {
            spinnerElapsed.restart();
        }
        frameTimer->start();
    }
    else if ( !needsFrames && frameTimer->isActive() )
    {
        frameTimer->stop();
    }
}

void ExProgressButtonPrivate::tickFrame()
{
    if ( state == ExProgressButton::Loading )
    {
        const qint64 dt = qMax<qint64>( 0, spinnerElapsed.restart() );
        spinnerPhase += static_cast<qreal>( dt ) / SpinnerCycleMs;
        spinnerPhase -= std::floor( spinnerPhase );
        q->update();
    }
    else if ( state == ExProgressButton::Cooldown )
    {
        if ( remainingMs() <= 0 )
        {
            completeCooldown();
        }
        else
        {
            q->update();
        }
    }
}

void ExProgressButtonPrivate::completeCooldown()
{
    cooldownFinishTimer->stop();
    frameTimer->stop();
    setState( ExProgressButton::Idle );

    QPointer<ExProgressButton> guard( q );
    emit q->cooldownFinished();
    if ( guard )
    {
        q->update();
    }
}

void ExProgressButtonPrivate::enterFeedback( ExProgressButton::State target, const QString& text, int durationMs )
{
    clearTransientState( true );
    feedbackText = text;
    setState( target );

    const int ms = ( durationMs >= 0 ) ? qMin( durationMs, MaxFeedbackDurationMs ) : feedbackDuration;
    if ( ms > 0 )
    {
        feedbackTimer->start( ms );
    }
}

void ExProgressButtonPrivate::resetAll()
{
    frameTimer->stop();
    clearTransientState( true );
    setProgressInternal( 0.0, false );
    setState( ExProgressButton::Idle );
}

int ExProgressButtonPrivate::resolvedIndicatorSize() const
{
    return qBound( 12, QFontMetrics( q->font() ).height(), 16 );
}

int ExProgressButtonPrivate::remainingMs() const
{
    if ( state != ExProgressButton::Cooldown )
    {
        return 0;
    }
    return qMax( 0, activeCooldownTotalMs - static_cast<int>( qMax<qint64>( 0, cooldownElapsed.elapsed() ) ) );
}

qreal ExProgressButtonPrivate::visualProgressRatio() const
{
    switch ( state )
    {
    case ExProgressButton::Progress:
        return qBound( 0.0, visualProgress, 1.0 );
    case ExProgressButton::Cooldown:
    {
        if ( activeCooldownTotalMs <= 0 )
        {
            return 0.0;
        }
        const qreal remainRatio = qBound( 0.0, static_cast<qreal>( remainingMs() ) / activeCooldownTotalMs, 1.0 );
        return ( cooldownDirection == ExProgressButton::Drain ) ? remainRatio : ( 1.0 - remainRatio );
    }
    case ExProgressButton::Succeeded:
    case ExProgressButton::Failed:
        return 1.0;
    default:
        return 0.0;
    }
}

QString ExProgressButtonPrivate::displayText() const
{
    const QString base = q->text();
    switch ( state )
    {
    case ExProgressButton::Loading:
        return ( loadingPosition == ExProgressButton::Center ) ? QString() : ( loadingText.isEmpty() ? base : loadingText );
    case ExProgressButton::Progress:
        return progressTextFormat.isEmpty()
                   ? base
                   : ExButtonOverlay::formatPlaceholders(
                         progressTextFormat, QString::number( qBound( 0, qRound( visualProgress * 100.0 ), 100 ) ), base );
    case ExProgressButton::Cooldown:
        return cooldownTextFormat.isEmpty()
                   ? base
                   : ExButtonOverlay::formatPlaceholders(
                         cooldownTextFormat,
                         base,
                         QString::number( qMax( 1, qCeil( static_cast<qreal>( remainingMs() ) / 1000.0 ) ) ) );
    case ExProgressButton::Succeeded:
    case ExProgressButton::Failed:
        return feedbackText.isEmpty() ? base : feedbackText;
    default:
        return base;
    }
}

ExProgressButton::ExProgressButton( QWidget* parent )
    : QPushButton( parent )
    , d_ptr( new ExProgressButtonPrivate( this ) )
{
    d_ptr->init();
}

ExProgressButton::ExProgressButton( const QString& text, QWidget* parent )
    : QPushButton( text, parent )
    , d_ptr( new ExProgressButtonPrivate( this ) )
{
    d_ptr->init();
}

ExProgressButton::ExProgressButton( const QIcon& icon, const QString& text, QWidget* parent )
    : QPushButton( icon, text, parent )
    , d_ptr( new ExProgressButtonPrivate( this ) )
{
    d_ptr->init();
}

ExProgressButton::~ExProgressButton() = default;

bool ExProgressButton::isLoading() const
{
    Q_D( const ExProgressButton );
    return d->loading;
}

void ExProgressButton::setLoading( bool value )
{
    Q_D( ExProgressButton );
    if ( d->loading == value && ( !value || d->state == Loading || d->loadingPending ) )
    {
        return;
    }

    if ( value )
    {
        d->clearTransientState( false );
        d->setLoadingFlag( true );
        if ( d->loadingDelay > 0 )
        {
            d->loadingPending = true;
            d->loadingDelayTimer->start( d->loadingDelay );
        }
        else
        {
            d->spinnerPhase = 0.0;
            d->spinnerElapsed.start();
            d->setState( Loading );
        }
    }
    else
    {
        d->loadingDelayTimer->stop();
        d->loadingPending = false;
        d->setLoadingFlag( false );
        if ( d->state == Loading )
        {
            d->setState( Idle );
        }
    }
}

int ExProgressButton::loadingDelay() const
{
    Q_D( const ExProgressButton );
    return d->loadingDelay;
}

void ExProgressButton::setLoadingDelay( int value )
{
    Q_D( ExProgressButton );
    value = qBound( 0, value, MaxLoadingDelayMs );
    if ( d->loadingDelay == value )
    {
        return;
    }
    d->loadingDelay = value;
    emit loadingDelayChanged( value );
}

ExProgressButton::LoadingPosition ExProgressButton::loadingPosition() const
{
    Q_D( const ExProgressButton );
    return d->loadingPosition;
}

void ExProgressButton::setLoadingPosition( LoadingPosition value )
{
    Q_D( ExProgressButton );
    if ( value < Start || value > End || d->loadingPosition == value )
    {
        return;
    }
    d->loadingPosition = value;
    updateGeometry();
    update();
    emit loadingPositionChanged( value );
}

QString ExProgressButton::loadingText() const
{
    Q_D( const ExProgressButton );
    return d->loadingText;
}

void ExProgressButton::setLoadingText( QString value )
{
    Q_D( ExProgressButton );
    if ( d->loadingText == value )
    {
        return;
    }
    d->loadingText = value;
    updateGeometry();
    update();
    emit loadingTextChanged( value );
}

qreal ExProgressButton::progress() const
{
    Q_D( const ExProgressButton );
    return d->progress;
}

void ExProgressButton::setProgress( qreal value )
{
    Q_D( ExProgressButton );
    if ( !qIsFinite( value ) )
    {
        return;
    }
    value = qBound( 0.0, value, 1.0 );

    if ( d->state != Cooldown && value > 0.0 && d->state != Progress )
    {
        d->clearTransientState( true );
        d->visualProgress = 0.0;
        d->setState( Progress );
    }
    d->setProgressInternal( value, true );
}

ExProgressButton::ProgressStyle ExProgressButton::progressStyle() const
{
    Q_D( const ExProgressButton );
    return d->progressStyle;
}

void ExProgressButton::setProgressStyle( ProgressStyle value )
{
    Q_D( ExProgressButton );
    if ( value < Fill || value > BottomBar || d->progressStyle == value )
    {
        return;
    }
    d->progressStyle = value;
    update();
    emit progressStyleChanged( value );
}

QColor ExProgressButton::progressColor() const
{
    Q_D( const ExProgressButton );
    return d->progressColor;
}

void ExProgressButton::setProgressColor( QColor value )
{
    Q_D( ExProgressButton );
    if ( d->progressColor == value )
    {
        return;
    }
    d->progressColor = value;
    update();
    emit progressColorChanged( value );
}

QString ExProgressButton::progressTextFormat() const
{
    Q_D( const ExProgressButton );
    return d->progressTextFormat;
}

void ExProgressButton::setProgressTextFormat( QString value )
{
    Q_D( ExProgressButton );
    if ( d->progressTextFormat == value )
    {
        return;
    }
    d->progressTextFormat = value;
    updateGeometry();
    update();
    emit progressTextFormatChanged( value );
}

int ExProgressButton::cooldownDuration() const
{
    Q_D( const ExProgressButton );
    return d->cooldownDuration;
}

void ExProgressButton::setCooldownDuration( int value )
{
    Q_D( ExProgressButton );
    value = qBound( MinCooldownMs, value, MaxCooldownMs );
    const bool firstConfigure = !d->cooldownConfigured;
    d->cooldownConfigured = true;
    if ( d->cooldownDuration == value )
    {
        if ( firstConfigure )
        {
            updateGeometry();
        }
        return;
    }
    d->cooldownDuration = value;
    updateGeometry();
    emit cooldownDurationChanged( value );
}

bool ExProgressButton::isAutoCooldown() const
{
    Q_D( const ExProgressButton );
    return d->autoCooldown;
}

void ExProgressButton::setAutoCooldown( bool value )
{
    Q_D( ExProgressButton );
    if ( d->autoCooldown == value )
    {
        return;
    }
    d->autoCooldown = value;
    updateGeometry();
    emit autoCooldownChanged( value );
}

ExProgressButton::CooldownDirection ExProgressButton::cooldownDirection() const
{
    Q_D( const ExProgressButton );
    return d->cooldownDirection;
}

void ExProgressButton::setCooldownDirection( CooldownDirection value )
{
    Q_D( ExProgressButton );
    if ( value < Drain || value > FillUp || d->cooldownDirection == value )
    {
        return;
    }
    d->cooldownDirection = value;
    update();
    emit cooldownDirectionChanged( value );
}

QString ExProgressButton::cooldownTextFormat() const
{
    Q_D( const ExProgressButton );
    return d->cooldownTextFormat;
}

void ExProgressButton::setCooldownTextFormat( QString value )
{
    Q_D( ExProgressButton );
    const bool firstConfigure = !d->cooldownConfigured;
    d->cooldownConfigured = true;
    if ( d->cooldownTextFormat == value )
    {
        if ( firstConfigure )
        {
            updateGeometry();
        }
        return;
    }
    d->cooldownTextFormat = value;
    updateGeometry();
    update();
    emit cooldownTextFormatChanged( value );
}

int ExProgressButton::feedbackDuration() const
{
    Q_D( const ExProgressButton );
    return d->feedbackDuration;
}

void ExProgressButton::setFeedbackDuration( int value )
{
    Q_D( ExProgressButton );
    value = qBound( 0, value, MaxFeedbackDurationMs );
    if ( d->feedbackDuration == value )
    {
        return;
    }
    d->feedbackDuration = value;
    if ( d->feedbackDuration == 0 )
    {
        d->feedbackTimer->stop();
    }
    emit feedbackDurationChanged( value );
}

ExProgressButton::State ExProgressButton::state() const
{
    Q_D( const ExProgressButton );
    return d->state;
}

bool ExProgressButton::isBusy() const
{
    Q_D( const ExProgressButton );
    return d->state != Idle || d->loadingPending;
}

int ExProgressButton::remainingMilliseconds() const
{
    Q_D( const ExProgressButton );
    return d->remainingMs();
}

QSize ExProgressButton::sizeHint() const
{
    Q_D( const ExProgressButton );
    QSize hint = QPushButton::sizeHint();
    const QFontMetrics fm( font() );
    const int baseW = fm.horizontalAdvance( text() );
    const int indW = d->resolvedIndicatorSize() + IndicatorTextSpacing;
    int extraW = 0;

    auto considerW = [&]( int w )
    {
        extraW = qMax( extraW, w - baseW );
    };

    if ( d->loadingPosition != Center )
    {
        const QString loadStr = d->loadingText.isEmpty() ? text() : d->loadingText;
        const bool hasNativeIcon = !icon().isNull() || property( IconGlyphProperty ).isValid();
        considerW( fm.horizontalAdvance( loadStr ) + ( hasNativeIcon ? 0 : indW ) );
    }
    if ( !d->progressTextFormat.isEmpty() )
    {
        considerW( fm.horizontalAdvance(
            ExButtonOverlay::formatPlaceholders( d->progressTextFormat, QStringLiteral( "100" ), text() ) ) );
    }
    if ( !d->cooldownTextFormat.isEmpty() && ( d->autoCooldown || d->cooldownConfigured || d->state == Cooldown ) )
    {
        const int totalMs = ( d->state == Cooldown ) ? d->activeCooldownTotalMs : d->cooldownDuration;
        const int maxSec = qMax( 1, qCeil( static_cast<qreal>( totalMs ) / 1000.0 ) );
        considerW( fm.horizontalAdvance(
            ExButtonOverlay::formatPlaceholders( d->cooldownTextFormat, text(), QString::number( maxSec ) ) ) );
    }
    if ( !d->feedbackText.isEmpty() )
    {
        considerW( fm.horizontalAdvance( d->feedbackText ) + indW );
    }

    hint.rwidth() += extraW;
    return hint;
}

QSize ExProgressButton::minimumSizeHint() const
{
    return sizeHint();
}

void ExProgressButton::startProgress( qreal initialProgress )
{
    Q_D( ExProgressButton );
    initialProgress = qIsFinite( initialProgress ) ? qBound( 0.0, initialProgress, 1.0 ) : 0.0;

    d->clearTransientState( true );
    d->setProgressInternal( initialProgress, false );
    d->setState( Progress );
}

void ExProgressButton::startCooldown( int durationMs )
{
    Q_D( ExProgressButton );
    const int ms = ( durationMs >= 0 ) ? qBound( MinCooldownMs, durationMs, MaxCooldownMs ) : d->cooldownDuration;

    d->clearTransientState( true );
    d->activeCooldownTotalMs = ms;
    d->cooldownElapsed.start();
    d->setState( Cooldown );
    d->cooldownFinishTimer->start( ms );
    if ( !d->cooldownConfigured && !d->autoCooldown )
    {
        updateGeometry();
    }

    emit cooldownStarted( ms );
}

void ExProgressButton::stopCooldown()
{
    Q_D( ExProgressButton );
    if ( d->state != Cooldown )
    {
        return;
    }
    d->cooldownFinishTimer->stop();
    d->frameTimer->stop();
    d->setState( Idle );
}

void ExProgressButton::finishWithSuccess( const QString& text, int durationMs )
{
    Q_D( ExProgressButton );
    d->enterFeedback( Succeeded, text, durationMs );
}

void ExProgressButton::finishWithError( const QString& text, int durationMs )
{
    Q_D( ExProgressButton );
    d->enterFeedback( Failed, text, durationMs );
}

void ExProgressButton::reset()
{
    Q_D( ExProgressButton );
    d->resetAll();
}

void ExProgressButton::paintEvent( QPaintEvent* event )
{
    Q_UNUSED( event )
    Q_D( ExProgressButton );

    QStyleOptionButton option;
    initStyleOption( &option );
    if ( isBusy() )
    {
        option.state &= ~( QStyle::State_Sunken | QStyle::State_MouseOver );
    }

    QPainter painter( this );
    painter.setRenderHint( QPainter::Antialiasing, true );

    style()->drawControl( QStyle::CE_PushButtonBevel, &option, &painter, this );

    if ( d->state == Progress || d->state == Cooldown || d->state == Succeeded || d->state == Failed )
    {
        const bool isFeedback = ( d->state == Succeeded || d->state == Failed );
        const bool accentSurface = ExButtonOverlay::usesAccentSurface( this );
        // Accent 按钮反馈态保持同色系表面，避免在强调色上叠出浑浊的绿/红底。
        const QColor color = ( isFeedback && !accentSurface )
                                 ? ExButtonOverlay::semanticColor( this, d->state == Succeeded )
                                 : d->progressColor;
        if ( !( isFeedback && accentSurface && d->progressStyle == Fill ) )
        {
            ExButtonOverlay::paintProgressOverlay( &painter,
                                                   this,
                                                   d->visualProgressRatio(),
                                                   d->progressStyle == BottomBar,
                                                   color,
                                                   !isFeedback );
        }
    }

    const QRect contentsRect = style()->subElementRect( QStyle::SE_PushButtonContents, &option, this );
    const QString text = d->displayText();
    const QColor fgColor = ExButtonOverlay::foregroundColor( this, option );
    const qreal indDim = qMin<qreal>( d->resolvedIndicatorSize(), qMax( 10, contentsRect.height() - 6 ) );

    if ( d->state == Loading )
    {
        paintIndicatorWithText( &painter,
                                contentsRect,
                                font(),
                                text,
                                fgColor,
                                indDim,
                                d->loadingPosition == End,
                                [&]( const QRectF& rect ) { drawSpinner( &painter, rect, d->spinnerPhase, fgColor ); } );
    }
    else if ( d->state == Succeeded || d->state == Failed )
    {
        const bool ok = ( d->state == Succeeded );
        const QColor glyphColor = ExButtonOverlay::usesAccentSurface( this )
                                      ? fgColor
                                      : ExButtonOverlay::semanticColor( this, ok );
        paintIndicatorWithText( &painter,
                                contentsRect,
                                font(),
                                text,
                                fgColor,
                                indDim,
                                false,
                                [&]( const QRectF& rect ) { drawStatusGlyph( &painter, rect, ok, glyphColor ); } );
    }
    else
    {
        QStyleOptionButton labelOpt = option;
        labelOpt.rect = contentsRect;
        labelOpt.text = text;
        style()->drawControl( QStyle::CE_PushButtonLabel, &labelOpt, &painter, this );
    }

    ExButtonOverlay::paintFocusRect( &painter, this, option );
}

void ExProgressButton::mousePressEvent( QMouseEvent* event )
{
    if ( event->button() == Qt::LeftButton && isBusy() )
    {
        event->accept();
        return;
    }
    QPushButton::mousePressEvent( event );
}

void ExProgressButton::mouseReleaseEvent( QMouseEvent* event )
{
    Q_D( ExProgressButton );
    if ( event->button() == Qt::LeftButton && isBusy() )
    {
        event->accept();
        return;
    }

    const bool wasDown = isDown();
    QPointer<ExProgressButton> guard( this );
    QPushButton::mouseReleaseEvent( event );
    if ( guard && wasDown && event->button() == Qt::LeftButton && hitButton( ExButtonOverlay::mousePos( event ) )
         && d->autoCooldown && !isBusy() )
    {
        startCooldown();
    }
}

void ExProgressButton::keyPressEvent( QKeyEvent* event )
{
    Q_D( ExProgressButton );
    const int key = event->key();
    const bool isTrigger = ( key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter );
    if ( isTrigger && isBusy() )
    {
        event->accept();
        return;
    }

    QPointer<ExProgressButton> guard( this );
    QPushButton::keyPressEvent( event );
    if ( guard && ( key == Qt::Key_Return || key == Qt::Key_Enter ) && d->autoCooldown && !isBusy() )
    {
        startCooldown();
    }
}

void ExProgressButton::keyReleaseEvent( QKeyEvent* event )
{
    Q_D( ExProgressButton );
    if ( event->key() == Qt::Key_Space )
    {
        if ( isBusy() )
        {
            event->accept();
            return;
        }
        const bool wasDown = isDown();
        QPointer<ExProgressButton> guard( this );
        QPushButton::keyReleaseEvent( event );
        if ( guard && wasDown && d->autoCooldown && !isBusy() )
        {
            startCooldown();
        }
        return;
    }
    QPushButton::keyReleaseEvent( event );
}

void ExProgressButton::showEvent( QShowEvent* event )
{
    Q_D( ExProgressButton );
    QPushButton::showEvent( event );
    if ( d->state == Cooldown )
    {
        d->tickFrame();
    }
    d->updateFrameTimer();
}

void ExProgressButton::hideEvent( QHideEvent* event )
{
    Q_D( ExProgressButton );
    QPushButton::hideEvent( event );
    if ( d->progressAnim->state() != QAbstractAnimation::Stopped )
    {
        d->progressAnim->stop();
        d->visualProgress = d->progress;
    }
    d->updateFrameTimer();
}

void ExProgressButton::changeEvent( QEvent* event )
{
    Q_D( ExProgressButton );
    QPushButton::changeEvent( event );
    if ( event->type() == QEvent::EnabledChange )
    {
        d->updateFrameTimer();
    }
    if ( event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange
         || event->type() == QEvent::StyleChange )
    {
        update();
    }
}
