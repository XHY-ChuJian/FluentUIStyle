#include "comboboxpopupanimation_p.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QBoxLayout>
#include <QComboBox>
#include <QEasingCurve>
#include <QEvent>
#include <QGraphicsProxyWidget>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QRegion>
#include <QScreen>
#include <QVariant>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMath>

#include "fluentui3styleproperties.h"

static constexpr int AnimationDuration                       = 300;
static constexpr int CenteredAnimationDuration               = 200;
static constexpr const char* ComboBoxPopupOpensAboveProperty = "_q_fluent_combo_popup_opens_above";

static QGraphicsProxyWidget* comboBoxGraphicsProxy( const QComboBox* comboBox )
{
    for ( const QWidget* ancestor = comboBox; ancestor; ancestor = ancestor->parentWidget() )
    {
        if ( QGraphicsProxyWidget* proxy = ancestor->graphicsProxyWidget() )
        {
            return proxy;
        }
    }
    return nullptr;
}

static QWidget* findExistingPopup( const QComboBox* comboBox )
{
    if ( !comboBox )
    {
        return nullptr;
    }

    // 只查找已存在的 popup 容器，避免在 polish 阶段提前触发 QComboBox::view() 的懒创建。
    for ( QObject* child : comboBox->children() )
    {
        auto* widget = qobject_cast<QWidget*>( child );
        if ( widget && widget->inherits( "QComboBoxPrivateContainer" ) )
        {
            return widget;
        }
    }
    return nullptr;
}

static QScreen* screenForWidget( const QWidget* widget )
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

static QPoint mouseEventGlobalPos( const QMouseEvent* event )
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

static void clearPopupViewMasks( const QPointer<QAbstractItemView>& popupView )
{
    // 必须用已持有的 QPointer：析构期 comboBox->view() 可能返回悬空裸指针。
    if ( !popupView )
    {
        return;
    }

    popupView->clearMask();
    if ( QWidget* viewport = popupView->viewport() )
    {
        viewport->clearMask();
    }
}

static bool isCenteredComboPopup( const QComboBox* comboBox )
{
    return comboBox && !comboBox->isEditable() && qApp && qApp->property( "_q_scrollHint_center" ).toBool();
}

static bool isPopupAnimationEnabled( const QComboBox* comboBox )
{
    // QGraphicsView 缩放场景下不启用自定义展开动画。
    if ( comboBoxGraphicsProxy( comboBox ) )
    {
        return false;
    }

    const QVariant globalValue = qApp ? qApp->property( ComboBoxPopupDropDownAnimationEnabledProperty ) : QVariant();
    if ( globalValue.isValid() && !globalValue.toBool() )
    {
        return false;
    }

    if ( comboBox )
    {
        const QVariant localValue = comboBox->property( ComboBoxPopupDropDownAnimationEnabledProperty );
        if ( localValue.isValid() )
        {
            return localValue.toBool();
        }
    }

    return true;
}

// 普通 QComboBox 无法在 hidePopup() 前接管关闭过程，因此这里只通过
// QComboBoxPrivateContainer 的 Show 事件实现展开动画，关闭完全交还 Qt。
ComboBoxPopupAnimator::ComboBoxPopupAnimator( QComboBox* comboBox, QObject* parent )
    : QObject( parent ? parent : comboBox )
    , m_comboBox( comboBox )
{
    attachPopup( findExistingPopup( comboBox ) );
}

ComboBoxPopupAnimator::~ComboBoxPopupAnimator()
{
    stop();
}

void ComboBoxPopupAnimator::attachPopup( QWidget* popup )
{
    if ( !popup || !popup->inherits( "QComboBoxPrivateContainer" ) || m_popup == popup )
    {
        return;
    }

    if ( m_popup )
    {
        m_popup->removeEventFilter( this );
    }
    m_popup      = popup;
    m_popupShown = popup->isVisible();
    m_popup->installEventFilter( this );
}

void ComboBoxPopupAnimator::stop()
{
    setAppFilterEnabled( false );
    if ( m_popup )
    {
        m_popup->removeEventFilter( this );
        if ( isAnimating() )
        {
            stopAnimation();
        }
    }
    m_animation.clear();
    m_viewDetached    = false;
    m_centeredOpening = false;
}

bool ComboBoxPopupAnimator::eventFilter( QObject* watched, QEvent* event )
{
    if ( !m_comboBox || !m_popup )
    {
        return false;
    }

    const QEvent::Type type = event->type();

    if ( watched == m_popup )
    {
        // popup 正在销毁：只清状态与过滤器，绝不再碰 view/mask。
        if ( type == QEvent::Destroy || type == QEvent::DeferredDelete )
        {
            m_popupShown      = false;
            m_viewDetached    = false;
            m_centeredOpening = false;
            m_animation.clear();
            setAppFilterEnabled( false );
            m_popup.clear();
            return false;
        }

        if ( type == QEvent::Show )
        {
            if ( !m_popupShown )
            {
                m_popupShown = true;
                m_view       = m_comboBox->view();
                positionPopupForShadow( m_popup );
                if ( isPopupAnimationEnabled( m_comboBox ) )
                {
                    startAnimation();
                }
            }
            return false;
        }

        if ( type == QEvent::Hide )
        {
            m_popupShown = false;
            m_popup->setProperty( ComboBoxPopupShadowPositionedProperty, QVariant() );
            if ( isAnimating() )
            {
                stopAnimation();
            }
            setAppFilterEnabled( false );
            return false;
        }
    }

    if ( !isAnimating() )
    {
        return false;
    }

    // 动画进行中遇到关闭、失活或动画开关被关掉：立即收尾还原。
    if ( !isPopupAnimationEnabled( m_comboBox ) || type == QEvent::ApplicationDeactivate
         || ( watched == m_comboBox->window() && ( type == QEvent::Hide || type == QEvent::Close ) ) )
    {
        stopAnimation();
        return false;
    }

    // 展开期间遇到新的鼠标按下或确认/取消按键：立即结束动画并还原几何；
    // 点在滑入中的菜单内部时消费本次点击，防止误选中错位项。
    if ( type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick )
    {
        const QPoint globalPos = mouseEventGlobalPos( static_cast<QMouseEvent*>( event ) );
        const bool insidePopup = m_popup->geometry().contains( globalPos );
        stopAnimation();
        return insidePopup;
    }

    if ( type == QEvent::KeyPress )
    {
        const int key = static_cast<QKeyEvent*>( event )->key();
        if ( key == Qt::Key_Escape || key == Qt::Key_Enter || key == Qt::Key_Return || key == Qt::Key_Space )
        {
            stopAnimation();
        }
    }

    return false;
}

bool ComboBoxPopupAnimator::isAnimating() const
{
    return m_viewDetached || m_animation;
}

void ComboBoxPopupAnimator::setAppFilterEnabled( bool enabled )
{
    if ( !qApp || m_applicationFilterInstalled == enabled )
    {
        return;
    }

    if ( enabled )
    {
        qApp->installEventFilter( this );
    }
    else
    {
        qApp->removeEventFilter( this );
    }
    m_applicationFilterInstalled = enabled;
}

void ComboBoxPopupAnimator::startAnimation()
{
    stopAnimation();

    if ( !m_popup || !m_comboBox )
    {
        return;
    }

    m_view                    = m_comboBox->view();
    auto* popupView           = m_view.data();
    auto* popupBoxLayout      = qobject_cast<QBoxLayout*>( m_popup->layout() );
    const int viewLayoutIndex = popupBoxLayout && popupView ? popupBoxLayout->indexOf( popupView ) : -1;
    if ( !popupView || !popupBoxLayout || viewLayoutIndex < 0 )
    {
        return;
    }

    m_finalGeometry     = m_popup->geometry();
    m_centeredOpening   = isCenteredComboPopup( m_comboBox );
    m_opensAbove        = m_popup->property( ComboBoxPopupOpensAboveProperty ).toBool();
    m_popupLayout       = popupBoxLayout;
    m_viewLayoutIndex   = viewLayoutIndex;
    m_finalViewPosition = popupView->pos();
    m_viewBottomMargin  = qMax( 0, m_finalGeometry.height() - ( popupView->geometry().bottom() + 1 ) );

    if ( m_centeredOpening )
    {
        // WinUI 3 SplitOpen：顶层窗口与 view 保持静止不动（避免 Windows 下 resize+move 抖动），
        // 仅在透明窗口内同步扩大面板绘制矩形和 view 裁剪区域。
        const int comboTop    = m_comboBox->mapToGlobal( QPoint( 0, 0 ) ).y();
        const int comboBottom = m_comboBox->mapToGlobal( QPoint( 0, m_comboBox->height() ) ).y() - 1;
        const int startTop    = qBound( m_finalGeometry.top(), comboTop - m_finalViewPosition.y(), m_finalGeometry.bottom() );
        const int startBottom = qBound( startTop, comboBottom + m_viewBottomMargin, m_finalGeometry.bottom() );
        if ( startTop == m_finalGeometry.top() && startBottom == m_finalGeometry.bottom() )
        {
            m_centeredOpening = false;
            return;
        }
        m_localStartTop    = startTop - m_finalGeometry.top();
        m_localStartBottom = startBottom - m_finalGeometry.top();
        clearPopupViewMasks( m_view );
    }
    else
    {
        m_startViewY = m_opensAbove ? 1 : ( m_finalViewPosition.y() - popupView->height() );
        clearPopupViewMasks( m_view );
        popupBoxLayout->removeWidget( popupView );
        m_viewDetached = true;
    }

    setAppFilterEnabled( true );
    applyAnimationProgress( 0.0 );

    auto* animation = new QVariantAnimation( m_popup );
    animation->setStartValue( 0.0 );
    animation->setEndValue( 1.0 );
    animation->setDuration( m_centeredOpening ? CenteredAnimationDuration : AnimationDuration );
    animation->setEasingCurve( QEasingCurve::OutCubic );

    connect( animation,
             &QVariantAnimation::valueChanged,
             this,
             [ this ]( const QVariant& value ) { applyAnimationProgress( value.toReal() ); } );
    connect( animation,
             &QVariantAnimation::finished,
             this,
             [ this ]
             {
                 m_animation.clear();
                 restorePopup();
                 setAppFilterEnabled( false );
             } );

    m_animation = animation;
    animation->start( QAbstractAnimation::DeleteWhenStopped );
}

void ComboBoxPopupAnimator::applyAnimationProgress( qreal progress )
{
    if ( !m_popup || !m_view )
    {
        return;
    }

    if ( m_centeredOpening )
    {
        const int maxBottom = qMax( 0, m_finalGeometry.height() - 1 );
        const int top       = qRound( m_localStartTop * ( 1.0 - progress ) );
        const int bottom    = qRound( m_localStartBottom + ( maxBottom - m_localStartBottom ) * progress );
        const int height    = qMax( 1, bottom - top + 1 );
        const QRect animRect( 0, top, m_finalGeometry.width(), height );

        m_popup->setProperty( ComboBoxPopupAnimRectProperty, animRect );
        updateViewClip( top + m_finalViewPosition.y(), height - m_finalViewPosition.y() - m_viewBottomMargin );
        m_popup->update();
        return;
    }

    if ( !m_viewDetached )
    {
        return;
    }

    const int targetHeight = qMax( 1, m_finalGeometry.height() );
    const int height       = qBound( 1, qRound( 1.0 + ( targetHeight - 1 ) * progress ), targetHeight );
    const int popupY       = m_opensAbove ? ( m_finalGeometry.bottom() - height + 1 ) : m_finalGeometry.y();
    const int viewY        = qRound( m_startViewY + ( m_finalViewPosition.y() - m_startViewY ) * progress );

    const QPoint targetPos( m_finalGeometry.x(), popupY );
    m_popup->setFixedHeight( height );
    if ( m_popup->pos() != targetPos )
    {
        m_popup->move( targetPos );
    }
    m_view->move( m_finalViewPosition.x(), viewY );
    updateViewClip( m_finalViewPosition.y(), m_popup->height() - m_finalViewPosition.y() - m_viewBottomMargin );
}

void ComboBoxPopupAnimator::stopAnimation()
{
    const bool needRestore = isAnimating();
    if ( m_animation )
    {
        m_animation->disconnect( this );
        m_animation->stop();
        m_animation.clear();
    }

    setAppFilterEnabled( false );
    if ( needRestore )
    {
        restorePopup();
    }
}

void ComboBoxPopupAnimator::restorePopup()
{
    if ( m_popup )
    {
        if ( m_popup->property( ComboBoxPopupAnimRectProperty ).isValid() )
        {
            m_popup->setProperty( ComboBoxPopupAnimRectProperty, QVariant() );
            m_popup->update();
        }
        if ( m_viewDetached )
        {
            m_popup->setMinimumHeight( 0 );
            m_popup->setMaximumHeight( QWIDGETSIZE_MAX );
            if ( m_finalGeometry.isValid() )
            {
                m_popup->setGeometry( m_finalGeometry );
            }
        }
    }

    clearPopupViewMasks( m_view );
    if ( m_viewDetached && m_view && m_popupLayout )
    {
        m_view->move( m_finalViewPosition );
        if ( auto* boxLayout = qobject_cast<QBoxLayout*>( m_popupLayout.data() ) )
        {
            boxLayout->insertWidget( m_viewLayoutIndex, m_view.data() );
        }
    }
    m_viewDetached    = false;
    m_centeredOpening = false;
}

void ComboBoxPopupAnimator::updateViewClip( int contentTop, int contentHeight )
{
    if ( !m_popup || !m_view )
    {
        return;
    }

    auto* popupView         = m_view.data();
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

QComboBox* ComboBoxPopupAnimator::comboBoxForPopup( const QWidget* popup )
{
    for ( const QWidget* parent = popup; parent; parent = parent->parentWidget() )
    {
        if ( auto* comboBox = qobject_cast<const QComboBox*>( parent ) )
        {
            return const_cast<QComboBox*>( comboBox );
        }
    }
    return nullptr;
}

void ComboBoxPopupAnimator::positionPopupForShadow( QWidget* popup )
{
    QComboBox* comboBox = comboBoxForPopup( popup );
    if ( !popup || !comboBox )
    {
        return;
    }

    const bool useCenteredPopup = isCenteredComboPopup( comboBox );
    if ( !useCenteredPopup && popup->property( ComboBoxPopupShadowPositionedProperty ).toBool() )
    {
        return;
    }

    QRect geometry = popup->geometry();
    if ( !geometry.isValid() )
    {
        return;
    }

    // 与 QComboBox::showPopup() 相同：锚点用角点 mapToGlobal，避免 GraphicsView 缩放下混入未缩放高度。
    const QPoint above        = comboBox->mapToGlobal( QPoint( 0, 0 ) );
    const QPoint below        = comboBox->mapToGlobal( QPoint( 0, comboBox->height() ) );
    const int comboBoxCenterY = ( above.y() + below.y() ) / 2;
    bool opensAbove           = geometry.center().y() < comboBoxCenterY;

    // QGraphicsProxyWidget 场景保留 Qt 自身几何，仅抬高 zValue 并记录方向。
    if ( QGraphicsProxyWidget* comboProxy = comboBoxGraphicsProxy( comboBox ) )
    {
        if ( QGraphicsProxyWidget* popupProxy = popup->graphicsProxyWidget() )
        {
            popupProxy->setZValue( comboProxy->zValue() + 1.0 );
        }
        if ( !useCenteredPopup )
        {
            popup->setProperty( ComboBoxPopupOpensAboveProperty, opensAbove );
            popup->setProperty( ComboBoxPopupShadowPositionedProperty, true );
        }
        popup->update();
        return;
    }

    QScreen* targetScreen = screenForWidget( comboBox );
    if ( !targetScreen )
    {
        targetScreen = screenForWidget( popup );
    }
    const QRect available = targetScreen ? targetScreen->availableGeometry() : QRect();

    if ( useCenteredPopup )
    {
        // 居中模式：先将当前项滚到列表中部，再按 popup 内部相对坐标计算当前项中心，
        // 避免隐藏窗口刚 setGeometry、尚未 show_sys 时 mapToGlobal 读到上一次停留的旧屏幕坐标。
        if ( QLayout* layout = popup->layout() )
        {
            layout->activate();
        }
        QAbstractItemView* view = comboBox->view();
        if ( view && view->viewport() && view->currentIndex().isValid() )
        {
            view->scrollTo( view->currentIndex(), QAbstractItemView::PositionAtCenter );
            const QRect currentItemRect = view->visualRect( view->currentIndex() );
            if ( currentItemRect.isValid() )
            {
                const int itemCenterInPopupY = view->viewport()->mapTo( popup, currentItemRect.center() ).y();
                geometry.moveTop( comboBoxCenterY - itemCenterInPopupY );
            }
        }
    }
    else
    {
        // 普通下拉模式：补齐 FlyoutPopupOffset 与阴影预留；若目标侧放不下而另一侧放得下则直接翻转，
        // 避免末尾 qBound 把 popup 往回推从而盖住 ComboBox。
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
        popup->setProperty( ComboBoxPopupOpensAboveProperty, opensAbove );
        popup->setProperty( ComboBoxPopupShadowPositionedProperty, true );
    }
    popup->update();
}
