#include "excombobox.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QBoxLayout>
#include <QEasingCurve>
#include <QEvent>
#include <QGuiApplication>
#include <QHideEvent>
#include <QScreen>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMath>

#include "fluentui3styleproperties.h"

namespace {
constexpr const char* PopupOpensAboveProperty = "_q_fluent_combo_popup_opens_above";
constexpr const char* PopupAnimRectProperty   = "_q_fluent_combo_popup_anim_rect";
constexpr int AnimationDuration               = 300;
constexpr int CenteredOpenAnimationDuration   = 200;
constexpr int CenteredCloseAnimationDuration  = 160;

QScreen* screenForWidget( const QWidget* widget )
{
    if ( !widget )
    {
        return nullptr;
    }
#if QT_VERSION >= QT_VERSION_CHECK( 5, 14, 0 )
    return widget->screen();
#else
    return QGuiApplication::screenAt( widget->mapToGlobal( widget->rect().center() ) );
#endif
}
}  // namespace

ExComboBox::ExComboBox( QWidget* parent )
    : QComboBox( parent )
{
    connect( qApp,
             &QGuiApplication::applicationStateChanged,
             this,
             [ this ]( Qt::ApplicationState state )
             {
                 if ( state != Qt::ApplicationActive && m_state != AnimationState::Idle )
                 {
                     stopAnimation();
                     hidePopupImmediately();
                 }
             } );
}

ExComboBox::~ExComboBox()
{
    if ( m_popup )
    {
        m_popup->removeEventFilter( this );
    }
    if ( m_state != AnimationState::Idle )
    {
        stopAnimation();
    }
}

void ExComboBox::showPopup()
{
#ifdef Q_OS_ANDROID
    QComboBox::showPopup();
    return;
#endif

    if ( m_state != AnimationState::Idle )
    {
        stopAnimation();
        hidePopupImmediately();
    }

    // 提前挂上事件过滤器，确保在 popup 收到 QEvent::Show（尚未绘制首帧）时
    // 完成定位与动画初始化，避免先闪现一帧完整弹窗再缩回展开。
    if ( QWidget* popup = popupContainer(); popup && popup != m_popup )
    {
        if ( m_popup )
        {
            m_popup->removeEventFilter( this );
        }
        m_popup = popup;
        m_popup->installEventFilter( this );
    }

    const bool oldEffect = qApp->isEffectEnabled( Qt::UI_AnimateCombo );
    qApp->setEffectEnabled( Qt::UI_AnimateCombo, false );
    QComboBox::showPopup();
    qApp->setEffectEnabled( Qt::UI_AnimateCombo, oldEffect );
}

void ExComboBox::hidePopup()
{
#ifdef Q_OS_ANDROID
    QComboBox::hidePopup();
    return;
#endif

    if ( m_state == AnimationState::Opening )
    {
        stopAnimation();
        hidePopupImmediately();
        return;
    }

    if ( m_state == AnimationState::Closing )
    {
        return;
    }

    QWidget* popup = popupContainer();
    const bool canAnimate =
        popup && popup->isVisible() && window()->isVisible() && QGuiApplication::applicationState() == Qt::ApplicationActive;

    if ( canAnimate && startAnimation( popup, AnimationState::Closing ) )
    {
        return;
    }

    QComboBox::hidePopup();
}

bool ExComboBox::eventFilter( QObject* watched, QEvent* event )
{
    if ( watched == m_popup )
    {
        if ( event->type() == QEvent::Show && m_state == AnimationState::Idle )
        {
            positionPopup( m_popup );
            startAnimation( m_popup, AnimationState::Opening );
        }
        else if ( event->type() == QEvent::Hide && m_state != AnimationState::Idle )
        {
            stopAnimation();
        }
    }

    return QComboBox::eventFilter( watched, event );
}

void ExComboBox::hideEvent( QHideEvent* event )
{
    if ( m_state != AnimationState::Idle )
    {
        stopAnimation();
        hidePopupImmediately();
    }

    QComboBox::hideEvent( event );
}

void ExComboBox::paintEvent( QPaintEvent* )
{
    QStyleOptionComboBox opt;
    initStyleOption( &opt );
    if ( m_state == AnimationState::Closing )
    {
        opt.state &= ~QStyle::State_On;
    }

    QStylePainter painter( this );
    painter.setPen( palette().color( QPalette::Text ) );

    // draw the combobox frame, focusrect and selected etc.
    painter.drawComplexControl( QStyle::CC_ComboBox, opt );

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    if ( currentIndex() < 0 && !placeholderText().isEmpty() )
    {
        opt.palette.setBrush( QPalette::ButtonText, opt.palette.placeholderText() );
        opt.currentText = placeholderText();
    }
#endif

    // draw the icon and text
    painter.drawControl( QStyle::CE_ComboBoxLabel, opt );
}

QWidget* ExComboBox::popupContainer() const
{
    QAbstractItemView* popupView = view();
    QWidget* popup               = popupView ? popupView->window() : nullptr;
    return popup && popup->inherits( "QComboBoxPrivateContainer" ) ? popup : nullptr;
}

void ExComboBox::positionPopup( QWidget* popup )
{
    if ( !popup )
    {
        return;
    }

    QRect geometry = popup->geometry();
    if ( !geometry.isValid() )
    {
        return;
    }

    const QPoint above        = mapToGlobal( QPoint( 0, 0 ) );
    const QPoint below        = mapToGlobal( QPoint( 0, height() ) );
    const int comboBoxCenterY = ( above.y() + below.y() ) / 2;
    bool opensAbove           = geometry.center().y() < comboBoxCenterY;

    QScreen* targetScreen = screenForWidget( this );
    if ( !targetScreen )
    {
        targetScreen = screenForWidget( popup );
    }
    const QRect available = targetScreen ? targetScreen->availableGeometry() : QRect();

    const bool useCenteredPopup = !isEditable() && qApp && qApp->property( "_q_scrollHint_center" ).toBool();
    if ( useCenteredPopup )
    {
        if ( QLayout* layout = popup->layout() )
        {
            layout->activate();
        }
        if ( QAbstractItemView* popupView = view(); popupView && popupView->viewport() && popupView->currentIndex().isValid() )
        {
            popupView->scrollTo( popupView->currentIndex(), QAbstractItemView::PositionAtCenter );
            const QRect currentItemRect = popupView->visualRect( popupView->currentIndex() );
            if ( currentItemRect.isValid() )
            {
                const int itemCenterInPopupY = popupView->viewport()->mapTo( popup, currentItemRect.center() ).y();
                geometry.moveTop( comboBoxCenterY - itemCenterInPopupY );
            }
        }
    }
    else if ( popup->testAttribute( Qt::WA_TranslucentBackground ) )
    {
        const int shadow   = FlyoutShadowBorderWidth;
        const int belowTop = below.y() + FlyoutPopupOffset - shadow;
        const int aboveTop = above.y() - FlyoutPopupOffset + shadow - geometry.height();

        if ( available.isValid() )
        {
            const bool fitsBelow = ( belowTop + geometry.height() - 1 ) <= available.bottom();
            const bool fitsAbove = aboveTop >= available.top();

            if ( !opensAbove && !fitsBelow && fitsAbove )
            {
                opensAbove = true;
            }
            else if ( opensAbove && !fitsAbove && fitsBelow )
            {
                opensAbove = false;
            }
        }

        geometry.moveTop( opensAbove ? aboveTop : belowTop );
    }

    if ( available.isValid() && geometry.height() <= available.height() )
    {
        geometry.moveTop( qBound( available.top(), geometry.top(), available.bottom() - geometry.height() + 1 ) );
    }

    popup->setGeometry( geometry );
    if ( !useCenteredPopup )
    {
        popup->setProperty( PopupOpensAboveProperty, opensAbove );
    }
    popup->update();
}

bool ExComboBox::startAnimation( QWidget* popup, AnimationState state )
{
    auto* popupView           = view();
    auto* popupLayout         = popup->layout();
    auto* popupBoxLayout      = qobject_cast<QBoxLayout*>( popupLayout );
    const int viewLayoutIndex = popupLayout ? popupLayout->indexOf( popupView ) : -1;
    if ( !popupView || !popupBoxLayout || viewLayoutIndex < 0 )
    {
        return false;
    }

    m_popup             = popup;
    m_state             = state;
    m_finalGeometry     = popup->geometry();
    m_centeredAnimation = !isEditable() && qApp && qApp->property( "_q_scrollHint_center" ).toBool();

    if ( popup->property( PopupOpensAboveProperty ).isValid() )
    {
        m_opensAbove = popup->property( PopupOpensAboveProperty ).toBool();
    }
    else
    {
        const QPoint comboCenter = mapToGlobal( rect().center() );
        m_opensAbove             = m_finalGeometry.center().y() < comboCenter.y();
    }

    if ( state == AnimationState::Opening )
    {
        if ( !m_centeredAnimation )
        {
            popup->setProperty( PopupOpensAboveProperty, m_opensAbove );
        }
        popup->update();
    }
    else
    {
        update();
    }

    m_viewLayoutIndex   = viewLayoutIndex;
    m_finalViewPosition = popupView->pos();
    m_viewBottomMargin  = qMax( 0, m_finalGeometry.height() - ( popupView->geometry().bottom() + 1 ) );
    m_originalViewMask  = popupView->mask();

    if ( m_centeredAnimation )
    {
        // WinUI 3 SplitOpen/SplitClose：顶层窗口与 view 保持静止，避免 resize+move 抖动，
        // 仅在透明窗口内同步缩放面板绘制矩形和 view 裁剪区。
        const int comboTop    = mapToGlobal( QPoint( 0, 0 ) ).y();
        const int comboBottom = mapToGlobal( QPoint( 0, height() ) ).y() - 1;
        const int startTop    = qBound( m_finalGeometry.top(), comboTop - m_finalViewPosition.y(), m_finalGeometry.bottom() );
        const int startBottom = qBound( startTop, comboBottom + m_viewBottomMargin, m_finalGeometry.bottom() );
        if ( startTop == m_finalGeometry.top() && startBottom == m_finalGeometry.bottom() )
        {
            m_centeredAnimation = false;
            m_state             = AnimationState::Idle;
            return false;
        }
        m_localStartTop    = startTop - m_finalGeometry.top();
        m_localStartBottom = startBottom - m_finalGeometry.top();
    }
    else
    {
        m_collapsedViewPosition = m_finalViewPosition;
        if ( m_opensAbove )
        {
            m_collapsedViewPosition.setY( 1 );
        }
        else
        {
            m_collapsedViewPosition.ry() -= popupView->height();
        }

        popupLayout->removeWidget( popupView );
        m_viewDetached = true;
    }

    const bool opening        = state == AnimationState::Opening;
    const qreal startProgress = opening ? 0.0 : 1.0;
    const qreal endProgress   = opening ? 1.0 : 0.0;

    setAnimationProgress( popup, startProgress );

    auto* animation = new QVariantAnimation( popup );
    animation->setStartValue( startProgress );
    animation->setEndValue( endProgress );
    animation->setDuration( m_centeredAnimation ? ( opening ? CenteredOpenAnimationDuration : CenteredCloseAnimationDuration )
                                                : AnimationDuration );
    animation->setEasingCurve( opening ? QEasingCurve::OutCubic : QEasingCurve::InCubic );

    connect( animation,
             &QVariantAnimation::valueChanged,
             this,
             [ this ]( const QVariant& value )
             {
                 if ( m_popup )
                 {
                     setAnimationProgress( m_popup, value.toReal() );
                 }
             } );
    connect( animation,
             &QVariantAnimation::finished,
             this,
             [ this ]
             {
                 if ( m_popup )
                 {
                     finishAnimation( m_popup );
                 }
             } );

    m_animation = animation;
    animation->start( QAbstractAnimation::DeleteWhenStopped );
    return true;
}

void ExComboBox::setAnimationProgress( QWidget* popup, qreal progress )
{
    if ( m_centeredAnimation )
    {
        const int maxBottom = qMax( 0, m_finalGeometry.height() - 1 );
        const int top       = qRound( m_localStartTop * ( 1.0 - progress ) );
        const int bottom    = qRound( m_localStartBottom + ( maxBottom - m_localStartBottom ) * progress );
        const int height    = qMax( 1, bottom - top + 1 );
        const QRect animRect( 0, top, m_finalGeometry.width(), height );

        popup->setProperty( PopupAnimRectProperty, animRect );
        updateViewClip( popup, view(), top + m_finalViewPosition.y(), height - m_finalViewPosition.y() - m_viewBottomMargin );
        popup->update();
        return;
    }

    const int finalHeight = m_finalGeometry.height();
    const int height      = qRound( 1 + ( finalHeight - 1 ) * progress );
    popup->setFixedHeight( height );

    if ( m_opensAbove )
    {
        popup->move( m_finalGeometry.x(), m_finalGeometry.bottom() - height + 1 );
    }
    else
    {
        popup->move( m_finalGeometry.topLeft() );
    }

    view()->move( m_collapsedViewPosition + ( m_finalViewPosition - m_collapsedViewPosition ) * progress );
    updateViewClip( popup, view(), m_finalViewPosition.y(), popup->height() - m_finalViewPosition.y() - m_viewBottomMargin );
}

void ExComboBox::finishAnimation( QWidget* popup )
{
    const bool closing = m_state == AnimationState::Closing;
    m_animation.clear();
    m_state = AnimationState::Idle;

    if ( closing )
    {
        hidePopupImmediately();
    }

    restorePopup( popup );
}

void ExComboBox::stopAnimation()
{
    if ( m_animation )
    {
        m_animation->disconnect( this );
        m_animation->stop();
        m_animation.clear();
    }

    m_state = AnimationState::Idle;
    if ( m_popup )
    {
        restorePopup( m_popup );
    }
}

void ExComboBox::restorePopup( QWidget* popup )
{
    if ( popup->property( PopupAnimRectProperty ).isValid() )
    {
        popup->setProperty( PopupAnimRectProperty, QVariant() );
        popup->update();
    }

    if ( m_viewDetached )
    {
        popup->setMinimumHeight( 0 );
        popup->setMaximumHeight( QWIDGETSIZE_MAX );
        if ( m_finalGeometry.isValid() )
        {
            popup->setGeometry( m_finalGeometry );
        }

        if ( auto* boxLayout = qobject_cast<QBoxLayout*>( popup->layout() ) )
        {
            auto* popupView = view();
            popupView->move( m_finalViewPosition );
            boxLayout->insertWidget( m_viewLayoutIndex, popupView );
        }
        m_viewDetached = false;
    }

    if ( auto* popupView = view() )
    {
        if ( m_originalViewMask.isEmpty() )
        {
            popupView->clearMask();
        }
        else
        {
            popupView->setMask( m_originalViewMask );
        }
    }

    m_centeredAnimation = false;
}

void ExComboBox::updateViewClip( QWidget* popup, QWidget* popupView, int contentTop, int contentHeight )
{
    if ( !popup || !popupView || ( !m_viewDetached && !m_centeredAnimation ) )
    {
        return;
    }

    // 仅露出当前面板内容区域，避免列表内容画入上下透明阴影预留区。
    const QRect visibleRect = contentHeight > 0
                                  ? QRect( m_finalViewPosition.x(), contentTop, popupView->width(), contentHeight )
                                        .intersected( popupView->geometry() )
                                  : QRect();
    if ( visibleRect.isEmpty() )
    {
        popupView->setMask( QRegion( QRect( -1, -1, 1, 1 ) ) );
        return;
    }

    const QRect localVisibleRect = visibleRect.translated( -popupView->pos() );
    if ( localVisibleRect == popupView->rect() )
    {
        popupView->clearMask();
    }
    else
    {
        popupView->setMask( QRegion( localVisibleRect ) );
    }
}

void ExComboBox::hidePopupImmediately()
{
    const bool oldEffect = qApp->isEffectEnabled( Qt::UI_AnimateCombo );
    qApp->setEffectEnabled( Qt::UI_AnimateCombo, false );
    QComboBox::hidePopup();
    qApp->setEffectEnabled( Qt::UI_AnimateCombo, oldEffect );
}
