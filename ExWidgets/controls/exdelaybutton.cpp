#include "exdelaybutton.h"

#include "exbuttonoverlay_p.h"

#include <QEasingCurve>
#include <QEvent>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QHideEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPointer>
#include <QStyle>
#include <QStyleOptionButton>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>

namespace
{

constexpr int MinDelayMs = 100;
constexpr int MaxDelayMs = 600000;
constexpr int CancelReboundMs = 220;

QString formatActivePattern( const QString& pattern, int remainingMs, const QString& baseText, qreal progress )
{
    const int seconds = qMax( 1, qCeil( static_cast<qreal>( qMax( 0, remainingMs ) ) / 1000.0 ) );
    const int percent = qBound( 0, qRound( progress * 100.0 ), 100 );
    return ExButtonOverlay::formatPlaceholders( pattern, QString::number( seconds ), baseText, QString::number( percent ) );
}

} // namespace

class ExDelayButtonPrivate
{
public:
    explicit ExDelayButtonPrivate( ExDelayButton* qPtr )
        : q( qPtr )
    {
    }

    void init();
    void clearInteractionState();
    void setState( ExDelayButton::State newState );
    void setProgressInternal( qreal value );
    void startForward();
    void cancelActive( bool emitSignal, bool animate );
    void completeActivation();
    void resetImmediate();
    [[nodiscard]] int remainingMs() const;
    [[nodiscard]] QString displayText() const;

    ExDelayButton* q = nullptr;

    ExDelayButton::TriggerMode triggerMode = ExDelayButton::HoldToConfirm;
    ExDelayButton::ProgressStyle progressStyle = ExDelayButton::Fill;
    ExDelayButton::State state = ExDelayButton::Idle;

    int delay = 1500;
    int resetDelay = 1200;
    QString activeText;
    QString confirmedText;
    QColor progressColor;
    qreal progress = 0.0;

    QVariantAnimation* progressAnim = nullptr;
    QTimer* resetTimer = nullptr;

    bool animatingForward = false;
    bool holdingByPointer = false;
    bool holdingByKey = false;
    bool clickPressInside = false;
};

void ExDelayButtonPrivate::init()
{
    progressAnim = new QVariantAnimation( q );
    QObject::connect( progressAnim, &QVariantAnimation::valueChanged, q, [this]( const QVariant& v )
                      {
                          setProgressInternal( v.toReal() );
                      } );
    QObject::connect( progressAnim, &QVariantAnimation::finished, q, [this]
                      {
                          const bool finishedForward = animatingForward && state == ExDelayButton::Active;
                          animatingForward = false;
                          if ( finishedForward )
                          {
                              completeActivation();
                          }
                          else if ( state == ExDelayButton::Idle )
                          {
                              setProgressInternal( 0.0 );
                          }
                      } );

    resetTimer = new QTimer( q );
    resetTimer->setSingleShot( true );
    QObject::connect( resetTimer, &QTimer::timeout, q, [this]
                      {
                          if ( state == ExDelayButton::Confirmed )
                          {
                              resetImmediate();
                          }
                      } );
}

void ExDelayButtonPrivate::clearInteractionState()
{
    animatingForward = false;
    holdingByPointer = false;
    holdingByKey = false;
    clickPressInside = false;
    q->setDown( false );
}

void ExDelayButtonPrivate::setState( ExDelayButton::State newState )
{
    if ( state == newState )
    {
        return;
    }
    state = newState;
    q->update();
    emit q->stateChanged( state );
}

void ExDelayButtonPrivate::setProgressInternal( qreal value )
{
    value = qBound( 0.0, value, 1.0 );
    if ( qFuzzyCompare( progress + 1.0, value + 1.0 ) )
    {
        return;
    }
    progress = value;
    q->update();
    emit q->progressChanged( progress );
}

void ExDelayButtonPrivate::startForward()
{
    resetTimer->stop();
    progressAnim->stop();

    // HoldToConfirm 允许从回弹残余平滑续接；ClickToDelay 每次重新完整计时。
    const qreal startVal = ( triggerMode == ExDelayButton::HoldToConfirm ) ? qBound( 0.0, progress, 1.0 ) : 0.0;
    if ( triggerMode == ExDelayButton::ClickToDelay )
    {
        setProgressInternal( 0.0 );
    }

    animatingForward = true;
    setState( ExDelayButton::Active );

    progressAnim->setEasingCurve( QEasingCurve::Linear );
    progressAnim->setDuration( qMax( 16, qRound( delay * ( 1.0 - startVal ) ) ) );
    progressAnim->setStartValue( startVal );
    progressAnim->setEndValue( 1.0 );
    progressAnim->start();
}

void ExDelayButtonPrivate::cancelActive( bool emitSignal, bool animate )
{
    const bool wasActive = ( state == ExDelayButton::Active );
    clearInteractionState();

    progressAnim->stop();
    setState( ExDelayButton::Idle );

    if ( animate && progress > 0.001 )
    {
        progressAnim->setEasingCurve( QEasingCurve::OutCubic );
        progressAnim->setDuration( qMax( 30, qRound( CancelReboundMs * progress ) ) );
        progressAnim->setStartValue( progress );
        progressAnim->setEndValue( 0.0 );
        progressAnim->start();
    }
    else
    {
        setProgressInternal( 0.0 );
    }

    if ( wasActive && emitSignal )
    {
        emit q->canceled();
    }
}

void ExDelayButtonPrivate::completeActivation()
{
    clearInteractionState();

    setProgressInternal( 1.0 );
    setState( ExDelayButton::Confirmed );

    if ( q->isCheckable() && !q->isChecked() )
    {
        q->setChecked( true );
    }

    QPointer<ExDelayButton> guard( q );
    emit q->activated();
    if ( !guard )
    {
        return;
    }

    if ( state == ExDelayButton::Confirmed && !q->isCheckable() && resetDelay > 0 )
    {
        resetTimer->start( resetDelay );
    }
}

void ExDelayButtonPrivate::resetImmediate()
{
    resetTimer->stop();
    progressAnim->stop();
    clearInteractionState();

    if ( q->isCheckable() && q->isChecked() )
    {
        q->setChecked( false );
    }

    setProgressInternal( 0.0 );
    setState( ExDelayButton::Idle );
}

int ExDelayButtonPrivate::remainingMs() const
{
    return ( state == ExDelayButton::Active ) ? qMax( 0, qRound( ( 1.0 - progress ) * delay ) ) : 0;
}

QString ExDelayButtonPrivate::displayText() const
{
    const QString base = q->text();
    if ( state == ExDelayButton::Active )
    {
        if ( !activeText.isEmpty() )
        {
            return formatActivePattern( activeText, remainingMs(), base, progress );
        }
        if ( triggerMode == ExDelayButton::ClickToDelay )
        {
            const int seconds = qMax( 1, qCeil( static_cast<qreal>( remainingMs() ) / 1000.0 ) );
            return ExDelayButton::tr( "取消 (%1s)" ).arg( seconds );
        }
    }
    else if ( state == ExDelayButton::Confirmed && !confirmedText.isEmpty() )
    {
        return confirmedText;
    }
    return base;
}

ExDelayButton::ExDelayButton( QWidget* parent )
    : QPushButton( parent )
    , d_ptr( new ExDelayButtonPrivate( this ) )
{
    d_ptr->init();
}

ExDelayButton::ExDelayButton( const QString& text, QWidget* parent )
    : QPushButton( text, parent )
    , d_ptr( new ExDelayButtonPrivate( this ) )
{
    d_ptr->init();
}

ExDelayButton::ExDelayButton( const QIcon& icon, const QString& text, QWidget* parent )
    : QPushButton( icon, text, parent )
    , d_ptr( new ExDelayButtonPrivate( this ) )
{
    d_ptr->init();
}

ExDelayButton::~ExDelayButton() = default;

ExDelayButton::TriggerMode ExDelayButton::triggerMode() const
{
    Q_D( const ExDelayButton );
    return d->triggerMode;
}

void ExDelayButton::setTriggerMode( TriggerMode value )
{
    Q_D( ExDelayButton );
    if ( value < HoldToConfirm || value > ClickToDelay || d->triggerMode == value )
    {
        return;
    }
    if ( d->state == Active )
    {
        d->cancelActive( false, false );
    }
    d->triggerMode = value;
    updateGeometry();
    update();
    emit triggerModeChanged( value );
}

ExDelayButton::ProgressStyle ExDelayButton::progressStyle() const
{
    Q_D( const ExDelayButton );
    return d->progressStyle;
}

void ExDelayButton::setProgressStyle( ProgressStyle value )
{
    Q_D( ExDelayButton );
    if ( value < Fill || value > BottomBar || d->progressStyle == value )
    {
        return;
    }
    d->progressStyle = value;
    update();
    emit progressStyleChanged( value );
}

int ExDelayButton::delay() const
{
    Q_D( const ExDelayButton );
    return d->delay;
}

void ExDelayButton::setDelay( int value )
{
    Q_D( ExDelayButton );
    value = qBound( MinDelayMs, value, MaxDelayMs );
    if ( d->delay == value )
    {
        return;
    }
    d->delay = value;
    updateGeometry();
    emit delayChanged( value );
}

int ExDelayButton::resetDelay() const
{
    Q_D( const ExDelayButton );
    return d->resetDelay;
}

void ExDelayButton::setResetDelay( int value )
{
    Q_D( ExDelayButton );
    value = qBound( 0, value, MaxDelayMs );
    if ( d->resetDelay == value )
    {
        return;
    }
    d->resetDelay = value;
    if ( d->resetDelay == 0 )
    {
        d->resetTimer->stop();
    }
    emit resetDelayChanged( value );
}

QString ExDelayButton::activeText() const
{
    Q_D( const ExDelayButton );
    return d->activeText;
}

void ExDelayButton::setActiveText( QString value )
{
    Q_D( ExDelayButton );
    if ( d->activeText == value )
    {
        return;
    }
    d->activeText = value;
    updateGeometry();
    update();
    emit activeTextChanged( value );
}

QString ExDelayButton::confirmedText() const
{
    Q_D( const ExDelayButton );
    return d->confirmedText;
}

void ExDelayButton::setConfirmedText( QString value )
{
    Q_D( ExDelayButton );
    if ( d->confirmedText == value )
    {
        return;
    }
    d->confirmedText = value;
    updateGeometry();
    update();
    emit confirmedTextChanged( value );
}

QColor ExDelayButton::progressColor() const
{
    Q_D( const ExDelayButton );
    return d->progressColor;
}

void ExDelayButton::setProgressColor( QColor value )
{
    Q_D( ExDelayButton );
    if ( d->progressColor == value )
    {
        return;
    }
    d->progressColor = value;
    update();
    emit progressColorChanged( value );
}

qreal ExDelayButton::progress() const
{
    Q_D( const ExDelayButton );
    return d->progress;
}

ExDelayButton::State ExDelayButton::state() const
{
    Q_D( const ExDelayButton );
    return d->state;
}

int ExDelayButton::remainingMilliseconds() const
{
    Q_D( const ExDelayButton );
    return d->remainingMs();
}

QSize ExDelayButton::sizeHint() const
{
    Q_D( const ExDelayButton );
    QSize hint = QPushButton::sizeHint();
    const QFontMetrics fm( font() );
    const int baseW = fm.horizontalAdvance( text() );
    int extraW = 0;

    auto consider = [&]( const QString& s )
    {
        if ( !s.isEmpty() )
        {
            extraW = qMax( extraW, fm.horizontalAdvance( s ) - baseW );
        }
    };

    if ( !d->activeText.isEmpty() )
    {
        consider( formatActivePattern( d->activeText, d->delay, text(), 1.0 ) );
    }
    else if ( d->triggerMode == ClickToDelay )
    {
        consider( tr( "取消 (%1s)" ).arg( qMax( 1, qCeil( static_cast<qreal>( d->delay ) / 1000.0 ) ) ) );
    }
    consider( d->confirmedText );

    hint.rwidth() += extraW;
    return hint;
}

QSize ExDelayButton::minimumSizeHint() const
{
    return sizeHint();
}

void ExDelayButton::cancel()
{
    Q_D( ExDelayButton );
    if ( d->state == Active )
    {
        d->cancelActive( true, true );
    }
}

void ExDelayButton::reset()
{
    Q_D( ExDelayButton );
    d->resetImmediate();
}

void ExDelayButton::paintEvent( QPaintEvent* event )
{
    Q_UNUSED( event )
    Q_D( ExDelayButton );

    QStyleOptionButton option;
    initStyleOption( &option );

    QPainter painter( this );
    painter.setRenderHint( QPainter::Antialiasing, true );

    style()->drawControl( QStyle::CE_PushButtonBevel, &option, &painter, this );

    if ( d->progress > 0.001 || d->state == Confirmed )
    {
        const bool isConfirmed = ( d->state == Confirmed );
        const bool accentSurface = ExButtonOverlay::usesAccentSurface( this );
        // Accent 按钮（含 checkable 已勾选态）完成态保持同色系配色，不在强调色表面叠绿色。
        const QColor color = ( isConfirmed && !accentSurface )
                                 ? ExButtonOverlay::semanticColor( this, true )
                                 : d->progressColor;
        ExButtonOverlay::paintProgressOverlay( &painter,
                                               this,
                                               isConfirmed ? 1.0 : d->progress,
                                               d->progressStyle == BottomBar,
                                               color,
                                               !isConfirmed );
    }

    QStyleOptionButton labelOpt = option;
    labelOpt.rect = style()->subElementRect( QStyle::SE_PushButtonContents, &option, this );
    labelOpt.text = d->displayText();
    style()->drawControl( QStyle::CE_PushButtonLabel, &labelOpt, &painter, this );

    ExButtonOverlay::paintFocusRect( &painter, this, option );
}

void ExDelayButton::mousePressEvent( QMouseEvent* event )
{
    Q_D( ExDelayButton );
    if ( event->button() != Qt::LeftButton )
    {
        QPushButton::mousePressEvent( event );
        return;
    }
    if ( !isEnabled() )
    {
        event->ignore();
        return;
    }
    if ( focusPolicy() & Qt::ClickFocus )
    {
        setFocus( Qt::MouseFocusReason );
    }

    if ( d->state == Confirmed )
    {
        if ( isCheckable() && isChecked() )
        {
            d->resetImmediate();
        }
        event->accept();
        return;
    }

    if ( d->triggerMode == HoldToConfirm )
    {
        d->holdingByPointer = true;
        setDown( true );
        d->startForward();
    }
    else
    {
        d->clickPressInside = true;
        setDown( true );
    }
    event->accept();
}

void ExDelayButton::mouseMoveEvent( QMouseEvent* event )
{
    Q_D( ExDelayButton );
    const bool inside = rect().contains( ExButtonOverlay::mousePos( event ) );
    if ( d->triggerMode == HoldToConfirm )
    {
        if ( d->holdingByPointer && !inside )
        {
            d->cancelActive( true, true );
        }
        event->accept();
        return;
    }
    if ( d->clickPressInside )
    {
        setDown( inside );
        event->accept();
        return;
    }
    QPushButton::mouseMoveEvent( event );
}

void ExDelayButton::mouseReleaseEvent( QMouseEvent* event )
{
    Q_D( ExDelayButton );
    if ( event->button() != Qt::LeftButton )
    {
        QPushButton::mouseReleaseEvent( event );
        return;
    }

    const bool inside = rect().contains( ExButtonOverlay::mousePos( event ) );
    if ( d->triggerMode == HoldToConfirm )
    {
        const bool wasHolding = d->holdingByPointer;
        d->holdingByPointer = false;
        setDown( false );
        if ( wasHolding && d->state == Active )
        {
            d->cancelActive( true, true );
        }
    }
    else
    {
        const bool wasPressed = d->clickPressInside;
        d->clickPressInside = false;
        setDown( false );
        if ( wasPressed && inside )
        {
            if ( d->state == Active )
            {
                d->cancelActive( true, true );
            }
            else if ( d->state == Idle )
            {
                d->startForward();
            }
        }
    }
    event->accept();
}

void ExDelayButton::keyPressEvent( QKeyEvent* event )
{
    Q_D( ExDelayButton );
    const int key = event->key();
    if ( key == Qt::Key_Escape && d->state == Active )
    {
        d->cancelActive( true, true );
        event->accept();
        return;
    }

    if ( key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter )
    {
        if ( event->isAutoRepeat() )
        {
            event->accept();
            return;
        }
        if ( d->state == Confirmed )
        {
            if ( isCheckable() && isChecked() )
            {
                d->resetImmediate();
            }
        }
        else if ( d->triggerMode == HoldToConfirm )
        {
            if ( !d->holdingByKey )
            {
                d->holdingByKey = true;
                setDown( true );
                d->startForward();
            }
        }
        else if ( d->state == Active )
        {
            d->cancelActive( true, true );
        }
        else if ( d->state == Idle )
        {
            d->startForward();
        }
        event->accept();
        return;
    }

    QPushButton::keyPressEvent( event );
}

void ExDelayButton::keyReleaseEvent( QKeyEvent* event )
{
    Q_D( ExDelayButton );
    const int key = event->key();
    if ( key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter )
    {
        if ( !event->isAutoRepeat() && d->triggerMode == HoldToConfirm && d->holdingByKey )
        {
            d->holdingByKey = false;
            setDown( false );
            if ( d->state == Active )
            {
                d->cancelActive( true, true );
            }
        }
        event->accept();
        return;
    }
    QPushButton::keyReleaseEvent( event );
}

void ExDelayButton::focusOutEvent( QFocusEvent* event )
{
    Q_D( ExDelayButton );
    QPushButton::focusOutEvent( event );
    if ( d->triggerMode == HoldToConfirm && d->state == Active )
    {
        d->cancelActive( true, true );
    }
}

void ExDelayButton::hideEvent( QHideEvent* event )
{
    Q_D( ExDelayButton );
    QPushButton::hideEvent( event );
    if ( d->state == Active )
    {
        d->cancelActive( true, false );
    }
}

void ExDelayButton::changeEvent( QEvent* event )
{
    Q_D( ExDelayButton );
    QPushButton::changeEvent( event );
    if ( event->type() == QEvent::EnabledChange && !isEnabled() && d->state == Active )
    {
        d->cancelActive( true, false );
    }
    if ( event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange
         || event->type() == QEvent::StyleChange )
    {
        update();
    }
}
