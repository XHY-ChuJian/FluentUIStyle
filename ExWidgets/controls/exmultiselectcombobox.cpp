#include "exmultiselectcombobox.h"

#include "exbuttonoverlay_p.h"
#include "exfonticon.h"
#include "fluentui3styleproperties.h"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCursor>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QPen>
#include <QProxyStyle>
#include <QRegion>
#include <QScreen>
#include <QSet>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyleOption>
#include <QStyleOptionComboBox>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QtMath>

#include <functional>

namespace
{

constexpr auto FluentFlyoutSurfaceElement = QStyle::PrimitiveElement( QStyle::PE_CustomBase + 1 );
constexpr int ChipSpacing = 4;
constexpr int ChipHPadding = 6;
constexpr qreal ChipCornerRadius = 2.0;
constexpr int ChipCloseSize = 14;
constexpr int ClearButtonSize = 18;
constexpr int PopupItemHeight = 32;
constexpr int PopupPadding = 6;
constexpr int PopupOpenDurationMs = 300;
constexpr int PopupCloseDurationMs = 300;

struct OptionEntry
{
    QString text;
    QVariant data;
    bool enabled = true;
    bool selected = false;
};

struct ChipVisual
{
    int itemIndex = -1; // -1 表示 +N 溢出汇总芯片
    QString label;
    QRectF rect;
    QRectF closeRect;
    bool overflow = false;
};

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

void drawCloseGlyph( QPainter* painter, const QRectF& rect, const QColor& color, qreal penWidth = 1.3 )
{
    painter->save();
    painter->setRenderHint( QPainter::Antialiasing, true );
    painter->setPen( QPen( color, penWidth, Qt::SolidLine, Qt::RoundCap ) );
    const qreal inset = rect.width() * 0.30;
    painter->drawLine( QPointF( rect.left() + inset, rect.top() + inset ),
                       QPointF( rect.right() - inset, rect.bottom() - inset ) );
    painter->drawLine( QPointF( rect.right() - inset, rect.top() + inset ),
                       QPointF( rect.left() + inset, rect.bottom() - inset ) );
    painter->restore();
}

bool hasFluentFlyoutSurface( const QStyle* style )
{
    for ( const QStyle* s = style; s; )
    {
        if ( s->inherits( "FluentUI3Style" ) )
        {
            return true;
        }
        const auto* proxy = qobject_cast<const QProxyStyle*>( s );
        s = proxy ? proxy->baseStyle() : nullptr;
    }
    return false;
}

// 复用 PE_FluentFlyoutSurface 绘制阴影与边框，并内置与 ExComboBox 一致的滑出裁剪动画。
class MultiSelectPopup final : public QWidget
{
public:
    explicit MultiSelectPopup( ExMultiSelectComboBox* owner )
        : QWidget( owner, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint )
        , m_owner( owner )
    {
        setAttribute( Qt::WA_TranslucentBackground, true );
        setFocusPolicy( Qt::StrongFocus );

        m_contentHost = new QWidget( this );
        m_contentHost->setAutoFillBackground( false );
        m_contentHost->setAttribute( Qt::WA_StyledBackground, false );

        m_anim = new QVariantAnimation( this );
        QObject::connect( m_anim, &QVariantAnimation::valueChanged, this, [this]( const QVariant& v )
                          {
                              applyAnimProgress( v.toReal() );
                          } );
        QObject::connect( m_anim, &QVariantAnimation::finished, this, [this]
                          {
                              const bool wasClosing = m_closing;
                              m_closing = false;
                              m_animating = false;
                              if ( wasClosing )
                              {
                                  m_progress = 0.0;
                                  if ( onProgressChanged )
                                  {
                                      onProgressChanged( 0.0 );
                                  }
                                  QWidget::hide();
                              }
                              else
                              {
                                  m_progress = 1.0;
                                  restoreContentGeometry();
                                  if ( onProgressChanged )
                                  {
                                      onProgressChanged( 1.0 );
                                  }
                              }
                          } );
    }

    [[nodiscard]] QWidget* contentHost() const { return m_contentHost; }
    [[nodiscard]] bool isClosing() const { return m_closing; }
    [[nodiscard]] qreal animProgress() const { return m_progress; }

    void prepareAndOpen( const QPoint& globalPos, int panelWidth, int contentHeight, bool opensAbove )
    {
        stopAnimation();
        m_opensAbove = opensAbove;
        m_closing = false;

        const int shadow = FlyoutShadowBorderWidth;
        const int totalW = panelWidth + shadow * 2;
        const int totalH = contentHeight + PopupPadding * 2 + shadow * 2;
        setFixedSize( totalW, totalH );

        m_finalHostRect = QRect( shadow + PopupPadding,
                                 shadow + PopupPadding,
                                 panelWidth - PopupPadding * 2,
                                 contentHeight );
        m_contentHost->setGeometry( m_finalHostRect );
        move( globalPos );

        m_animating = true;
        applyAnimProgress( 0.0 );
        show();

        m_anim->setDuration( PopupOpenDurationMs );
        m_anim->setEasingCurve( QEasingCurve::OutCubic );
        m_anim->setStartValue( 0.0 );
        m_anim->setEndValue( 1.0 );
        m_anim->start();
    }

    void closeAnimated()
    {
        if ( !isVisible() || m_closing )
        {
            return;
        }

        const qreal startVal = m_animating ? m_progress : 1.0;
        m_anim->stop();
        m_closing = true;
        m_animating = true;
        if ( onClosing )
        {
            onClosing();
        }

        m_anim->setDuration( qMax( 90, qRound( PopupCloseDurationMs * startVal ) ) );
        m_anim->setEasingCurve( QEasingCurve::InCubic );
        m_anim->setStartValue( startVal );
        m_anim->setEndValue( 0.0 );
        m_anim->start();
    }

    void closeImmediately()
    {
        stopAnimation();
        if ( isVisible() )
        {
            QWidget::hide();
        }
    }

    void stopAnimation()
    {
        if ( m_anim->state() != QAbstractAnimation::Stopped )
        {
            m_anim->stop();
        }
        m_animating = false;
        m_closing = false;
        restoreContentGeometry();
    }

    std::function<void( qreal )> onProgressChanged;
    std::function<void()> onClosing;
    std::function<void()> onHidden;

protected:
    void paintEvent( QPaintEvent* ) override
    {
        const QRect panel = currentPanelRect();
        if ( !panel.isValid() || panel.height() <= 0 )
        {
            return;
        }

        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );

        QStyleOption opt;
        opt.initFrom( this );
        opt.rect = panel;
        if ( hasFluentFlyoutSurface( style() ) )
        {
            style()->drawPrimitive( FluentFlyoutSurfaceElement, &opt, &painter, this );
        }
        else
        {
            style()->drawPrimitive( QStyle::PE_PanelMenu, &opt, &painter, this );
        }
    }

    void hideEvent( QHideEvent* event ) override
    {
        stopAnimation();
        m_progress = 0.0;
        QWidget::hideEvent( event );
        if ( onProgressChanged )
        {
            onProgressChanged( 0.0 );
        }
        if ( onHidden )
        {
            onHidden();
        }
    }

    void keyPressEvent( QKeyEvent* event ) override
    {
        if ( event->key() == Qt::Key_Escape )
        {
            closeAnimated();
            event->accept();
            return;
        }
        QWidget::keyPressEvent( event );
    }

private:
    [[nodiscard]] QRect currentPanelRect() const
    {
        const QRect full = rect().adjusted( FlyoutShadowBorderWidth,
                                            FlyoutShadowBorderWidth,
                                            -FlyoutShadowBorderWidth,
                                            -FlyoutShadowBorderWidth );
        if ( !m_animating )
        {
            return full;
        }
        const int h = qMax( 2, qRound( full.height() * m_progress ) );
        return m_opensAbove
                   ? QRect( full.left(), full.bottom() - h + 1, full.width(), h )
                   : QRect( full.left(), full.top(), full.width(), h );
    }

    void applyAnimProgress( qreal progress )
    {
        m_progress = qBound( 0.0, progress, 1.0 );
        const QRect panel = currentPanelRect();

        // 内容容器随展开方向平滑滑出，同时裁剪至当前面板可见区，不侵占阴影透明边距。
        const int slideOffset = qRound( m_finalHostRect.height() * ( 1.0 - m_progress ) );
        const int hostY = m_opensAbove ? ( m_finalHostRect.top() + slideOffset )
                                       : ( m_finalHostRect.top() - slideOffset );
        m_contentHost->move( m_finalHostRect.left(), hostY );

        const QRect clipInPopup = panel.adjusted( 1, PopupPadding, -1, -PopupPadding )
                                       .intersected( m_contentHost->geometry() );
        if ( clipInPopup.isEmpty() )
        {
            m_contentHost->setMask( QRegion( QRect( -1, -1, 1, 1 ) ) );
        }
        else
        {
            const QRect localClip = clipInPopup.translated( -m_contentHost->pos() );
            if ( localClip == m_contentHost->rect() )
            {
                m_contentHost->clearMask();
            }
            else
            {
                m_contentHost->setMask( QRegion( localClip ) );
            }
        }
        update();
        if ( onProgressChanged )
        {
            onProgressChanged( m_progress );
        }
    }

    void restoreContentGeometry()
    {
        if ( m_finalHostRect.isValid() )
        {
            m_contentHost->setGeometry( m_finalHostRect );
        }
        m_contentHost->clearMask();
    }

    ExMultiSelectComboBox* m_owner = nullptr;
    QWidget* m_contentHost = nullptr;
    QVariantAnimation* m_anim = nullptr;
    QRect m_finalHostRect;
    qreal m_progress = 0.0;
    bool m_opensAbove = false;
    bool m_animating = false;
    bool m_closing = false;
};

} // namespace

class ExMultiSelectComboBoxPrivate : public QObject
{
public:
    explicit ExMultiSelectComboBoxPrivate( ExMultiSelectComboBox* qPtr )
        : QObject( nullptr )
        , q( qPtr )
    {
    }

    ~ExMultiSelectComboBoxPrivate() override
    {
        setAppFilterInstalled( false );
    }

    void init();
    void ensurePopup();
    void setAppFilterInstalled( bool installed );
    void rebuildPopupList();
    void applyFilter();
    void syncSelectAllBox();
    void syncItemCheckStates();
    void toggleRowSelection( int entryIndex );
    void emitSelectionSignals();
    void updateChipLayout();
    [[nodiscard]] QSize comboBoxSize( int contentWidth ) const;
    [[nodiscard]] QRect editFieldRect() const;
    [[nodiscard]] QRectF clearButtonRect() const;
    [[nodiscard]] bool shouldShowClearButton() const;
    [[nodiscard]] int selectedCount() const;
    [[nodiscard]] QStringList overflowTooltipItems() const;

    bool eventFilter( QObject* watched, QEvent* event ) override;

    ExMultiSelectComboBox* q = nullptr;

    QString placeholderText;
    ExMultiSelectComboBox::DisplayMode displayMode = ExMultiSelectComboBox::Tags;
    int maxTagCount = -1;
    int maxSelectionCount = 0;
    bool searchable = false;
    bool clearable = true;
    bool selectAllVisible = false;
    QString separator = QStringLiteral( ", " );
    int maxVisibleItems = 8;

    QVector<OptionEntry> items;
    QVector<ChipVisual> chips;
    int hoveredCloseChip = -1;
    bool clearHovered = false;
    bool popupVisible = false;
    bool appFilterInstalled = false;
    bool closedByOwnerClick = false;
    qreal popupProgress = 0.0;
    QElapsedTimer lastPopupHideTime;

    MultiSelectPopup* popup = nullptr;
    QLineEdit* searchEdit = nullptr;
    QAction* searchAction = nullptr;
    QWidget* selectAllRow = nullptr;
    QCheckBox* selectAllCheck = nullptr;
    QLabel* countLabel = nullptr;
    QListWidget* listWidget = nullptr;
    QLabel* emptyLabel = nullptr;
};

void ExMultiSelectComboBoxPrivate::init()
{
    q->setAttribute( Qt::WA_Hover, true );
    q->setMouseTracking( true );
    q->setFocusPolicy( Qt::StrongFocus );
    q->setSizePolicy( QSizePolicy::Preferred, QSizePolicy::Fixed );

    QObject::connect( qApp, &QGuiApplication::applicationStateChanged, this, [this]( Qt::ApplicationState state )
                      {
                          if ( state != Qt::ApplicationActive && popup && popup->isVisible() )
                          {
                              popup->closeImmediately();
                          }
                      } );
}

void ExMultiSelectComboBoxPrivate::setAppFilterInstalled( bool installed )
{
    if ( appFilterInstalled == installed || !qApp )
    {
        return;
    }
    appFilterInstalled = installed;
    if ( installed )
    {
        qApp->installEventFilter( this );
    }
    else
    {
        qApp->removeEventFilter( this );
    }
}

void ExMultiSelectComboBoxPrivate::ensurePopup()
{
    if ( popup )
    {
        return;
    }

    popup = new MultiSelectPopup( q );
    popup->onProgressChanged = [this]( qreal p )
    {
        popupProgress = p;
        q->update();
    };
    popup->onClosing = [this]
    {
        q->update();
    };
    popup->onHidden = [this]
    {
        setAppFilterInstalled( false );
        popupVisible = false;
        popupProgress = 0.0;
        const QPoint cursorLocal = q->mapFromGlobal( QCursor::pos() );
        closedByOwnerClick = q->rect().contains( cursorLocal );
        lastPopupHideTime.restart();
        q->update();
        emit q->popupAboutToHide();
    };

    QWidget* host = popup->contentHost();
    auto* layout = new QVBoxLayout( host );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->setSpacing( 6 );

    searchEdit = new QLineEdit( host );
    searchEdit->setPlaceholderText( ExMultiSelectComboBox::tr( "搜索选项..." ) );
    searchEdit->setClearButtonEnabled( true );
    searchAction = searchEdit->addAction( EXFONTICON->getIcon( SegoeIcon::Search, 16 ), QLineEdit::LeadingPosition );
    searchEdit->installEventFilter( this );
    QObject::connect( searchEdit, &QLineEdit::textChanged, this, [this] { applyFilter(); } );
    layout->addWidget( searchEdit );

    selectAllRow = new QWidget( host );
    auto* selectAllLayout = new QHBoxLayout( selectAllRow );
    selectAllLayout->setContentsMargins( 6, 0, 6, 0 );
    selectAllLayout->setSpacing( 8 );
    selectAllCheck = new QCheckBox( ExMultiSelectComboBox::tr( "全选" ), selectAllRow );
    selectAllCheck->setTristate( false );
    QObject::connect( selectAllCheck, &QCheckBox::clicked, this, [this]
                      {
                          // 针对当前可见且可用的选项执行全选或清空。
                          bool hasUnselected = false;
                          for ( int i = 0; i < listWidget->count(); ++i )
                          {
                              QListWidgetItem* item = listWidget->item( i );
                              const int idx = item->data( Qt::UserRole ).toInt();
                              if ( !item->isHidden() && idx >= 0 && idx < items.size()
                                   && items.at( idx ).enabled && !items.at( idx ).selected )
                              {
                                  hasUnselected = true;
                                  break;
                              }
                          }

                          bool changed = false;
                          int curSelected = selectedCount();
                          for ( int i = 0; i < listWidget->count(); ++i )
                          {
                              QListWidgetItem* item = listWidget->item( i );
                              const int idx = item->data( Qt::UserRole ).toInt();
                              if ( item->isHidden() || idx < 0 || idx >= items.size() || !items.at( idx ).enabled )
                              {
                                  continue;
                              }
                              if ( hasUnselected )
                              {
                                  if ( !items[ idx ].selected )
                                  {
                                      if ( maxSelectionCount > 0 && curSelected >= maxSelectionCount )
                                      {
                                          break;
                                      }
                                      items[ idx ].selected = true;
                                      ++curSelected;
                                      changed = true;
                                  }
                              }
                              else if ( items[ idx ].selected )
                              {
                                  items[ idx ].selected = false;
                                  --curSelected;
                                  changed = true;
                              }
                          }

                          syncItemCheckStates();
                          syncSelectAllBox();
                          if ( changed )
                          {
                              updateChipLayout();
                              q->update();
                              emitSelectionSignals();
                          }
                      } );
    countLabel = new QLabel( selectAllRow );
    QPalette pal = countLabel->palette();
    pal.setColor( QPalette::WindowText, pal.color( QPalette::Mid ) );
    countLabel->setPalette( pal );
    selectAllLayout->addWidget( selectAllCheck );
    selectAllLayout->addStretch();
    selectAllLayout->addWidget( countLabel );
    layout->addWidget( selectAllRow );

    listWidget = new QListWidget( host );
    listWidget->setFrameShape( QFrame::NoFrame );
    listWidget->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    listWidget->setSelectionMode( QAbstractItemView::NoSelection );
    listWidget->setFocusPolicy( Qt::StrongFocus );
    listWidget->setAutoFillBackground( false );
    listWidget->setAttribute( Qt::WA_StyledBackground, false );
    listWidget->viewport()->setAutoFillBackground( false );
    listWidget->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    listWidget->viewport()->installEventFilter( this );
    listWidget->installEventFilter( this );
    layout->addWidget( listWidget );

    emptyLabel = new QLabel( ExMultiSelectComboBox::tr( "无匹配项" ), host );
    emptyLabel->setAlignment( Qt::AlignCenter );
    emptyLabel->setMinimumHeight( PopupItemHeight * 2 );
    emptyLabel->setPalette( pal );
    emptyLabel->setVisible( false );
    layout->addWidget( emptyLabel );
}

void ExMultiSelectComboBoxPrivate::rebuildPopupList()
{
    if ( !listWidget )
    {
        return;
    }

    QSignalBlocker blocker( listWidget );
    listWidget->clear();
    for ( int i = 0; i < items.size(); ++i )
    {
        const OptionEntry& entry = items.at( i );
        auto* item = new QListWidgetItem( entry.text, listWidget );
        item->setData( Qt::UserRole, i );
        item->setSizeHint( QSize( 0, PopupItemHeight ) );
        item->setCheckState( entry.selected ? Qt::Checked : Qt::Unchecked );
        Qt::ItemFlags flags = Qt::ItemIsUserCheckable | Qt::ItemIsSelectable;
        if ( entry.enabled )
        {
            flags |= Qt::ItemIsEnabled;
        }
        item->setFlags( flags );
    }
    applyFilter();
    syncItemCheckStates();
    syncSelectAllBox();
}

void ExMultiSelectComboBoxPrivate::applyFilter()
{
    if ( !listWidget )
    {
        return;
    }
    const QString keyword = ( searchable && searchEdit ) ? searchEdit->text().trimmed() : QString();
    int visibleRows = 0;
    for ( int i = 0; i < listWidget->count(); ++i )
    {
        QListWidgetItem* item = listWidget->item( i );
        const bool match = keyword.isEmpty() || item->text().contains( keyword, Qt::CaseInsensitive );
        item->setHidden( !match );
        if ( match )
        {
            ++visibleRows;
        }
    }
    listWidget->setVisible( visibleRows > 0 );
    emptyLabel->setVisible( visibleRows == 0 );
    syncSelectAllBox();
}

void ExMultiSelectComboBoxPrivate::syncItemCheckStates()
{
    if ( !listWidget )
    {
        return;
    }
    const bool limitReached = ( maxSelectionCount > 0 && selectedCount() >= maxSelectionCount );
    QSignalBlocker blocker( listWidget );
    for ( int i = 0; i < listWidget->count(); ++i )
    {
        QListWidgetItem* item = listWidget->item( i );
        const int idx = item->data( Qt::UserRole ).toInt();
        if ( idx < 0 || idx >= items.size() )
        {
            continue;
        }
        const OptionEntry& entry = items.at( idx );
        item->setCheckState( entry.selected ? Qt::Checked : Qt::Unchecked );
        const bool canInteract = entry.enabled && ( entry.selected || !limitReached );
        Qt::ItemFlags flags = Qt::ItemIsUserCheckable | Qt::ItemIsSelectable;
        if ( canInteract )
        {
            flags |= Qt::ItemIsEnabled;
        }
        item->setFlags( flags );
    }
}

void ExMultiSelectComboBoxPrivate::syncSelectAllBox()
{
    if ( !selectAllRow )
    {
        return;
    }
    const bool showRow = selectAllVisible && !items.isEmpty();
    selectAllRow->setVisible( showRow );
    if ( !showRow )
    {
        return;
    }

    int visibleEnabled = 0;
    int visibleChecked = 0;
    for ( int i = 0; i < listWidget->count(); ++i )
    {
        QListWidgetItem* item = listWidget->item( i );
        const int idx = item->data( Qt::UserRole ).toInt();
        if ( item->isHidden() || idx < 0 || idx >= items.size() || !items.at( idx ).enabled )
        {
            continue;
        }
        ++visibleEnabled;
        if ( items.at( idx ).selected )
        {
            ++visibleChecked;
        }
    }

    QSignalBlocker blocker( selectAllCheck );
    if ( visibleEnabled == 0 || visibleChecked == 0 )
    {
        selectAllCheck->setCheckState( Qt::Unchecked );
    }
    else if ( visibleChecked == visibleEnabled )
    {
        selectAllCheck->setCheckState( Qt::Checked );
    }
    else
    {
        selectAllCheck->setCheckState( Qt::PartiallyChecked );
    }
    countLabel->setText( QStringLiteral( "%1 / %2" ).arg( selectedCount() ).arg( items.size() ) );
}

void ExMultiSelectComboBoxPrivate::toggleRowSelection( int entryIndex )
{
    if ( entryIndex < 0 || entryIndex >= items.size() || !items.at( entryIndex ).enabled )
    {
        return;
    }
    const bool wantSelect = !items.at( entryIndex ).selected;
    if ( wantSelect && maxSelectionCount > 0 && selectedCount() >= maxSelectionCount )
    {
        return;
    }
    items[ entryIndex ].selected = wantSelect;
    syncItemCheckStates();
    syncSelectAllBox();
    updateChipLayout();
    q->update();
    emitSelectionSignals();
}

void ExMultiSelectComboBoxPrivate::emitSelectionSignals()
{
    emit q->selectionChanged();
    emit q->selectedIndexesChanged( q->selectedIndexes() );
    emit q->selectedTextsChanged( q->selectedTexts() );
}

QSize ExMultiSelectComboBoxPrivate::comboBoxSize( int contentWidth ) const
{
    QStyleOptionComboBox opt;
    opt.initFrom( q );
    opt.subControls = QStyle::SC_All;
    opt.editable = false;
    opt.frame = true;
    const QSize contents( contentWidth, QFontMetrics( q->font() ).height() );
    return q->style()->sizeFromContents( QStyle::CT_ComboBox, &opt, contents, q );
}

QRect ExMultiSelectComboBoxPrivate::editFieldRect() const
{
    QStyleOptionComboBox opt;
    opt.initFrom( q );
    opt.rect = q->rect();
    opt.subControls = QStyle::SC_All;
    opt.frame = true;
    const QRect arrowRect = q->style()->subControlRect( QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxArrow, q );
    const int left = ComboBoxControlFrameHorizontalInset + 4;
    const int right = arrowRect.isValid() ? ( arrowRect.left() - 2 ) : ( q->width() - 26 );
    QRect field( left, 2, qMax( 0, right - left ), qMax( 0, q->height() - 4 ) );
    if ( shouldShowClearButton() )
    {
        field.setRight( field.right() - ClearButtonSize - 2 );
    }
    return field;
}

QRectF ExMultiSelectComboBoxPrivate::clearButtonRect() const
{
    QStyleOptionComboBox opt;
    opt.initFrom( q );
    opt.rect = q->rect();
    opt.subControls = QStyle::SC_All;
    opt.frame = true;
    const QRect arrowRect = q->style()->subControlRect( QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxArrow, q );
    const int right = arrowRect.isValid() ? ( arrowRect.left() - 2 ) : ( q->width() - 26 );
    const qreal cy = q->rect().center().y();
    return QRectF( right - ClearButtonSize, cy - ClearButtonSize * 0.5, ClearButtonSize, ClearButtonSize );
}

bool ExMultiSelectComboBoxPrivate::shouldShowClearButton() const
{
    return clearable && q->isEnabled() && selectedCount() > 0 && ( q->underMouse() || popupVisible );
}

int ExMultiSelectComboBoxPrivate::selectedCount() const
{
    int n = 0;
    for ( const OptionEntry& e : items )
    {
        if ( e.selected )
        {
            ++n;
        }
    }
    return n;
}

QStringList ExMultiSelectComboBoxPrivate::overflowTooltipItems() const
{
    QStringList result;
    QSet<int> shown;
    for ( const ChipVisual& chip : chips )
    {
        if ( !chip.overflow && chip.itemIndex >= 0 )
        {
            shown.insert( chip.itemIndex );
        }
    }
    for ( int i = 0; i < items.size(); ++i )
    {
        if ( items.at( i ).selected && !shown.contains( i ) )
        {
            result.append( items.at( i ).text );
        }
    }
    return result;
}

void ExMultiSelectComboBoxPrivate::updateChipLayout()
{
    chips.clear();
    if ( displayMode != ExMultiSelectComboBox::Tags )
    {
        return;
    }

    QVector<int> selIdx;
    for ( int i = 0; i < items.size(); ++i )
    {
        if ( items.at( i ).selected )
        {
            selIdx.append( i );
        }
    }
    if ( selIdx.isEmpty() )
    {
        return;
    }

    const QRect field = editFieldRect();
    if ( field.width() <= 10 )
    {
        return;
    }

    const QFontMetrics fm( q->font() );
    const qreal chipH = qBound<qreal>( 22.0, q->height() - 8.0, 26.0 );
    const qreal chipTop = ( q->height() - chipH ) * 0.5;
    const qreal maxX = field.right();
    qreal cursorX = field.left();

    auto measureOverflowWidth = [&]( int hiddenCount ) -> qreal
    {
        const QString badge = QStringLiteral( "+%1" ).arg( hiddenCount );
        return fm.horizontalAdvance( badge ) + ChipHPadding * 2.0;
    };

    if ( maxTagCount == 0 )
    {
        const QString badge = ExMultiSelectComboBox::tr( "已选 %1 项" ).arg( selIdx.size() );
        const qreal w = qMin<qreal>( fm.horizontalAdvance( badge ) + ChipHPadding * 2.0, field.width() );
        chips.append( { -1, badge, QRectF( cursorX, chipTop, w, chipH ), QRectF(), true } );
        return;
    }

    const int hardLimit = ( maxTagCount > 0 ) ? qMin( maxTagCount, selIdx.size() ) : selIdx.size();
    int placed = 0;

    for ( int k = 0; k < hardLimit; ++k )
    {
        const int idx = selIdx.at( k );
        const QString& label = items.at( idx ).text;
        const int remainingAfter = selIdx.size() - ( k + 1 );
        const qreal reserveOverflow = ( remainingAfter > 0 ) ? ( ChipSpacing + measureOverflowWidth( remainingAfter ) ) : 0.0;
        const qreal desiredW = ChipHPadding + fm.horizontalAdvance( label ) + 3.0 + ChipCloseSize + 3.0;
        const qreal availableW = maxX - cursorX - reserveOverflow;

        if ( desiredW <= availableW )
        {
            const QRectF r( cursorX, chipTop, desiredW, chipH );
            const QRectF closeR( r.right() - ChipCloseSize - 3.0, chipTop + ( chipH - ChipCloseSize ) * 0.5, ChipCloseSize, ChipCloseSize );
            chips.append( { idx, label, r, closeR, false } );
            cursorX = r.right() + ChipSpacing;
            ++placed;
        }
        else if ( placed == 0 )
        {
            // 至少展示第 1 个标签（自动省略），避免宽标签直接变成光秃秃的 +N。
            const qreal minOverflow = ( selIdx.size() > 1 ) ? ( ChipSpacing + measureOverflowWidth( selIdx.size() - 1 ) ) : 0.0;
            const qreal chipW = qMax<qreal>( 40.0, maxX - cursorX - minOverflow );
            const int textBudget = qMax( 12, qFloor( chipW - ChipHPadding - 3.0 - ChipCloseSize - 3.0 ) );
            const QString elided = fm.elidedText( label, Qt::ElideRight, textBudget );
            const QRectF r( cursorX, chipTop, qMin( chipW, maxX - cursorX ), chipH );
            const QRectF closeR( r.right() - ChipCloseSize - 3.0, chipTop + ( chipH - ChipCloseSize ) * 0.5, ChipCloseSize, ChipCloseSize );
            chips.append( { idx, elided, r, closeR, false } );
            cursorX = r.right() + ChipSpacing;
            ++placed;
            break;
        }
        else
        {
            break;
        }
    }

    const int omitted = selIdx.size() - placed;
    if ( omitted > 0 && cursorX < maxX )
    {
        const QString badge = QStringLiteral( "+%1" ).arg( omitted );
        const qreal w = qMin<qreal>( measureOverflowWidth( omitted ), maxX - cursorX );
        if ( w >= 18.0 )
        {
            chips.append( { -1, badge, QRectF( cursorX, chipTop, w, chipH ), QRectF(), true } );
        }
    }
}

bool ExMultiSelectComboBoxPrivate::eventFilter( QObject* watched, QEvent* event )
{
    // 拦截弹窗外部鼠标按下/双击（快速连点会发 MouseButtonDblClick），改由 closeAnimated() 播放平滑收起动画。
    if ( appFilterInstalled && popup && popup->isVisible() )
    {
        const QEvent::Type et = event->type();
        if ( et == QEvent::MouseButtonPress || et == QEvent::MouseButtonDblClick
             || ( et == QEvent::MouseButtonRelease && popup->isClosing() ) )
        {
            const auto* me = static_cast<QMouseEvent*>( event );
            const QPoint globalPos =
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
                me->globalPosition().toPoint();
#else
                me->globalPos();
#endif
            const QRect visiblePanel = popup->rect().adjusted( FlyoutShadowBorderWidth,
                                                               FlyoutShadowBorderWidth,
                                                               -FlyoutShadowBorderWidth,
                                                               -FlyoutShadowBorderWidth );
            if ( !visiblePanel.contains( popup->mapFromGlobal( globalPos ) ) )
            {
                if ( et != QEvent::MouseButtonRelease && !popup->isClosing() )
                {
                    popup->closeAnimated();
                }
                return true;
            }
        }
    }

    if ( watched == searchEdit && event->type() == QEvent::KeyPress )
    {
        const auto* ke = static_cast<QKeyEvent*>( event );
        if ( ke->key() == Qt::Key_Down && listWidget && listWidget->isVisible() )
        {
            listWidget->setFocus();
            return true;
        }
    }
    if ( listWidget && watched == listWidget->viewport()
         && ( event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonDblClick ) )
    {
        const auto* me = static_cast<QMouseEvent*>( event );
        if ( me->button() == Qt::LeftButton )
        {
            if ( event->type() == QEvent::MouseButtonRelease )
            {
                if ( QListWidgetItem* item = listWidget->itemAt( ExButtonOverlay::mousePos( me ) ) )
                {
                    if ( item->flags().testFlag( Qt::ItemIsEnabled ) )
                    {
                        toggleRowSelection( item->data( Qt::UserRole ).toInt() );
                    }
                }
            }
            return true;
        }
    }
    if ( watched == listWidget && event->type() == QEvent::KeyPress )
    {
        const auto* ke = static_cast<QKeyEvent*>( event );
        if ( ke->key() == Qt::Key_Space || ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter )
        {
            if ( QListWidgetItem* item = listWidget->currentItem() )
            {
                if ( item->flags().testFlag( Qt::ItemIsEnabled ) )
                {
                    toggleRowSelection( item->data( Qt::UserRole ).toInt() );
                }
                return true;
            }
        }
    }
    return QObject::eventFilter( watched, event );
}

ExMultiSelectComboBox::ExMultiSelectComboBox( QWidget* parent )
    : QWidget( parent )
    , d_ptr( new ExMultiSelectComboBoxPrivate( this ) )
{
    d_ptr->init();
}

ExMultiSelectComboBox::~ExMultiSelectComboBox() = default;

QString ExMultiSelectComboBox::placeholderText() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->placeholderText;
}

void ExMultiSelectComboBox::setPlaceholderText( QString value )
{
    Q_D( ExMultiSelectComboBox );
    if ( d->placeholderText == value )
    {
        return;
    }
    d->placeholderText = value;
    update();
    emit placeholderTextChanged( value );
}

ExMultiSelectComboBox::DisplayMode ExMultiSelectComboBox::displayMode() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->displayMode;
}

void ExMultiSelectComboBox::setDisplayMode( DisplayMode value )
{
    Q_D( ExMultiSelectComboBox );
    if ( value < Tags || value > Text || d->displayMode == value )
    {
        return;
    }
    d->displayMode = value;
    d->updateChipLayout();
    update();
    emit displayModeChanged( value );
}

int ExMultiSelectComboBox::maxTagCount() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->maxTagCount;
}

void ExMultiSelectComboBox::setMaxTagCount( int value )
{
    Q_D( ExMultiSelectComboBox );
    value = qMax( -1, value );
    if ( d->maxTagCount == value )
    {
        return;
    }
    d->maxTagCount = value;
    d->updateChipLayout();
    update();
    emit maxTagCountChanged( value );
}

int ExMultiSelectComboBox::maxSelectionCount() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->maxSelectionCount;
}

void ExMultiSelectComboBox::setMaxSelectionCount( int value )
{
    Q_D( ExMultiSelectComboBox );
    value = qMax( 0, value );
    if ( d->maxSelectionCount == value )
    {
        return;
    }
    d->maxSelectionCount = value;

    bool trimmed = false;
    if ( value > 0 )
    {
        int kept = 0;
        for ( OptionEntry& e : d->items )
        {
            if ( e.selected )
            {
                if ( kept < value )
                {
                    ++kept;
                }
                else
                {
                    e.selected = false;
                    trimmed = true;
                }
            }
        }
    }
    d->syncItemCheckStates();
    d->syncSelectAllBox();
    d->updateChipLayout();
    update();
    emit maxSelectionCountChanged( value );
    if ( trimmed )
    {
        d->emitSelectionSignals();
    }
}

bool ExMultiSelectComboBox::isSearchable() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->searchable;
}

void ExMultiSelectComboBox::setSearchable( bool value )
{
    Q_D( ExMultiSelectComboBox );
    if ( d->searchable == value )
    {
        return;
    }
    d->searchable = value;
    if ( d->searchEdit )
    {
        d->searchEdit->setVisible( value );
        if ( !value )
        {
            d->searchEdit->clear();
        }
    }
    emit searchableChanged( value );
}

bool ExMultiSelectComboBox::isClearable() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->clearable;
}

void ExMultiSelectComboBox::setClearable( bool value )
{
    Q_D( ExMultiSelectComboBox );
    if ( d->clearable == value )
    {
        return;
    }
    d->clearable = value;
    d->updateChipLayout();
    update();
    emit clearableChanged( value );
}

bool ExMultiSelectComboBox::isSelectAllVisible() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->selectAllVisible;
}

void ExMultiSelectComboBox::setSelectAllVisible( bool value )
{
    Q_D( ExMultiSelectComboBox );
    if ( d->selectAllVisible == value )
    {
        return;
    }
    d->selectAllVisible = value;
    d->syncSelectAllBox();
    emit selectAllVisibleChanged( value );
}

QString ExMultiSelectComboBox::separator() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->separator;
}

void ExMultiSelectComboBox::setSeparator( QString value )
{
    Q_D( ExMultiSelectComboBox );
    if ( d->separator == value )
    {
        return;
    }
    d->separator = value;
    update();
    emit separatorChanged( value );
}

int ExMultiSelectComboBox::maxVisibleItems() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->maxVisibleItems;
}

void ExMultiSelectComboBox::setMaxVisibleItems( int value )
{
    Q_D( ExMultiSelectComboBox );
    value = qBound( 2, value, 30 );
    if ( d->maxVisibleItems == value )
    {
        return;
    }
    d->maxVisibleItems = value;
    emit maxVisibleItemsChanged( value );
}

void ExMultiSelectComboBox::addItem( const QString& text, const QVariant& userData )
{
    insertItem( count(), text, userData );
}

void ExMultiSelectComboBox::addItems( const QStringList& texts )
{
    Q_D( ExMultiSelectComboBox );
    for ( const QString& t : texts )
    {
        d->items.append( { t, QVariant(), true, false } );
    }
    d->rebuildPopupList();
    updateGeometry();
}

void ExMultiSelectComboBox::insertItem( int index, const QString& text, const QVariant& userData )
{
    Q_D( ExMultiSelectComboBox );
    index = qBound( 0, index, d->items.size() );
    d->items.insert( index, { text, userData, true, false } );
    d->rebuildPopupList();
    updateGeometry();
}

void ExMultiSelectComboBox::removeItem( int index )
{
    Q_D( ExMultiSelectComboBox );
    if ( index < 0 || index >= d->items.size() )
    {
        return;
    }
    const bool wasSelected = d->items.at( index ).selected;
    d->items.removeAt( index );
    d->rebuildPopupList();
    d->updateChipLayout();
    update();
    if ( wasSelected )
    {
        d->emitSelectionSignals();
    }
}

void ExMultiSelectComboBox::clear()
{
    Q_D( ExMultiSelectComboBox );
    const bool hadSelected = d->selectedCount() > 0;
    d->items.clear();
    d->rebuildPopupList();
    d->updateChipLayout();
    update();
    if ( hadSelected )
    {
        d->emitSelectionSignals();
    }
}

int ExMultiSelectComboBox::count() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->items.size();
}

QString ExMultiSelectComboBox::itemText( int index ) const
{
    Q_D( const ExMultiSelectComboBox );
    return ( index >= 0 && index < d->items.size() ) ? d->items.at( index ).text : QString();
}

void ExMultiSelectComboBox::setItemText( int index, const QString& text )
{
    Q_D( ExMultiSelectComboBox );
    if ( index < 0 || index >= d->items.size() || d->items.at( index ).text == text )
    {
        return;
    }
    d->items[ index ].text = text;
    d->rebuildPopupList();
    d->updateChipLayout();
    update();
}

QVariant ExMultiSelectComboBox::itemData( int index ) const
{
    Q_D( const ExMultiSelectComboBox );
    return ( index >= 0 && index < d->items.size() ) ? d->items.at( index ).data : QVariant();
}

void ExMultiSelectComboBox::setItemData( int index, const QVariant& data )
{
    Q_D( ExMultiSelectComboBox );
    if ( index >= 0 && index < d->items.size() )
    {
        d->items[ index ].data = data;
    }
}

bool ExMultiSelectComboBox::isItemEnabled( int index ) const
{
    Q_D( const ExMultiSelectComboBox );
    return ( index >= 0 && index < d->items.size() ) && d->items.at( index ).enabled;
}

void ExMultiSelectComboBox::setItemEnabled( int index, bool enabled )
{
    Q_D( ExMultiSelectComboBox );
    if ( index < 0 || index >= d->items.size() || d->items.at( index ).enabled == enabled )
    {
        return;
    }
    d->items[ index ].enabled = enabled;
    d->syncItemCheckStates();
    d->syncSelectAllBox();
}

int ExMultiSelectComboBox::findText( const QString& text, Qt::MatchFlags flags ) const
{
    Q_D( const ExMultiSelectComboBox );
    const Qt::CaseSensitivity cs = flags.testFlag( Qt::MatchCaseSensitive ) ? Qt::CaseSensitive : Qt::CaseInsensitive;
    for ( int i = 0; i < d->items.size(); ++i )
    {
        const QString& candidate = d->items.at( i ).text;
        if ( flags.testFlag( Qt::MatchContains ) )
        {
            if ( candidate.contains( text, cs ) )
            {
                return i;
            }
        }
        else if ( candidate.compare( text, cs ) == 0 )
        {
            return i;
        }
    }
    return -1;
}

int ExMultiSelectComboBox::findData( const QVariant& data ) const
{
    Q_D( const ExMultiSelectComboBox );
    for ( int i = 0; i < d->items.size(); ++i )
    {
        if ( d->items.at( i ).data == data )
        {
            return i;
        }
    }
    return -1;
}

bool ExMultiSelectComboBox::isSelected( int index ) const
{
    Q_D( const ExMultiSelectComboBox );
    return ( index >= 0 && index < d->items.size() ) && d->items.at( index ).selected;
}

void ExMultiSelectComboBox::setSelected( int index, bool selected )
{
    Q_D( ExMultiSelectComboBox );
    if ( index < 0 || index >= d->items.size() || d->items.at( index ).selected == selected )
    {
        return;
    }
    if ( selected && d->maxSelectionCount > 0 && d->selectedCount() >= d->maxSelectionCount )
    {
        return;
    }
    d->items[ index ].selected = selected;
    d->syncItemCheckStates();
    d->syncSelectAllBox();
    d->updateChipLayout();
    update();
    d->emitSelectionSignals();
}

QList<int> ExMultiSelectComboBox::selectedIndexes() const
{
    Q_D( const ExMultiSelectComboBox );
    QList<int> result;
    for ( int i = 0; i < d->items.size(); ++i )
    {
        if ( d->items.at( i ).selected )
        {
            result.append( i );
        }
    }
    return result;
}

void ExMultiSelectComboBox::setSelectedIndexes( const QList<int>& indexes )
{
    Q_D( ExMultiSelectComboBox );
    QSet<int> target;
    for ( int idx : indexes )
    {
        if ( idx >= 0 && idx < d->items.size() )
        {
            if ( d->maxSelectionCount <= 0 || target.size() < d->maxSelectionCount )
            {
                target.insert( idx );
            }
        }
    }

    bool changed = false;
    for ( int i = 0; i < d->items.size(); ++i )
    {
        const bool want = target.contains( i );
        if ( d->items.at( i ).selected != want )
        {
            d->items[ i ].selected = want;
            changed = true;
        }
    }
    if ( !changed )
    {
        return;
    }
    d->syncItemCheckStates();
    d->syncSelectAllBox();
    d->updateChipLayout();
    update();
    d->emitSelectionSignals();
}

QStringList ExMultiSelectComboBox::selectedTexts() const
{
    Q_D( const ExMultiSelectComboBox );
    QStringList result;
    for ( const OptionEntry& e : d->items )
    {
        if ( e.selected )
        {
            result.append( e.text );
        }
    }
    return result;
}

void ExMultiSelectComboBox::setSelectedTexts( const QStringList& texts )
{
    Q_D( ExMultiSelectComboBox );
    QList<int> idxs;
    for ( int i = 0; i < d->items.size(); ++i )
    {
        if ( texts.contains( d->items.at( i ).text ) )
        {
            idxs.append( i );
        }
    }
    setSelectedIndexes( idxs );
}

QVariantList ExMultiSelectComboBox::selectedData() const
{
    Q_D( const ExMultiSelectComboBox );
    QVariantList result;
    for ( const OptionEntry& e : d->items )
    {
        if ( e.selected )
        {
            result.append( e.data );
        }
    }
    return result;
}

void ExMultiSelectComboBox::setSelectedData( const QVariantList& values )
{
    Q_D( ExMultiSelectComboBox );
    QList<int> idxs;
    for ( int i = 0; i < d->items.size(); ++i )
    {
        if ( values.contains( d->items.at( i ).data ) )
        {
            idxs.append( i );
        }
    }
    setSelectedIndexes( idxs );
}

QSize ExMultiSelectComboBox::sizeHint() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->comboBoxSize( 180 );
}

QSize ExMultiSelectComboBox::minimumSizeHint() const
{
    Q_D( const ExMultiSelectComboBox );
    return d->comboBoxSize( 90 );
}

void ExMultiSelectComboBox::selectAll()
{
    Q_D( ExMultiSelectComboBox );
    QList<int> all;
    for ( int i = 0; i < d->items.size(); ++i )
    {
        if ( d->items.at( i ).enabled )
        {
            all.append( i );
        }
    }
    setSelectedIndexes( all );
}

void ExMultiSelectComboBox::clearSelection()
{
    setSelectedIndexes( {} );
}

void ExMultiSelectComboBox::showPopup()
{
    Q_D( ExMultiSelectComboBox );
    if ( !isEnabled() || d->popupVisible )
    {
        return;
    }

    d->ensurePopup();
    if ( d->searchAction )
    {
        d->searchAction->setIcon( EXFONTICON->getIcon( SegoeIcon::Search, 16 ) );
    }
    if ( d->countLabel )
    {
        QPalette pal = palette();
        pal.setColor( QPalette::WindowText,
                      ExButtonOverlay::usesDarkScheme( this ) ? QColor( 176, 176, 176 ) : pal.color( QPalette::Mid ) );
        d->countLabel->setPalette( pal );
        d->emptyLabel->setPalette( pal );
    }
    d->searchEdit->setVisible( d->searchable );
    d->searchEdit->clear();
    d->rebuildPopupList();

    emit popupAboutToShow();

    const int visibleCount = qBound( 1, qMin( d->items.size(), d->maxVisibleItems ), d->maxVisibleItems );
    const int listH = d->items.isEmpty() ? PopupItemHeight * 2 : visibleCount * PopupItemHeight + 4;
    d->listWidget->setFixedHeight( listH );

    // 面板水平边框与 QComboBox 可见边框对齐（左右各收进 ComboBoxControlFrameHorizontalInset）。
    const int panelW = qMax( width() - ComboBoxControlFrameHorizontalInset * 2, 180 );
    const int shadow = FlyoutShadowBorderWidth;
    QWidget* host = d->popup->contentHost();
    host->setFixedWidth( panelW - PopupPadding * 2 );
    if ( QLayout* hostLayout = host->layout() )
    {
        hostLayout->activate();
    }
    const int contentH = host->sizeHint().height();
    const int totalW = panelW + shadow * 2;
    const int totalH = contentH + PopupPadding * 2 + shadow * 2;

    bool opensAbove = false;
    QPoint globalPos = mapToGlobal( QPoint( ComboBoxControlFrameHorizontalInset - shadow,
                                            height() + FlyoutPopupOffset - shadow ) );
    if ( QScreen* scr = screenForWidget( this ) )
    {
        const QRect avail = scr->availableGeometry();
        if ( globalPos.y() + totalH > avail.bottom() )
        {
            const int aboveY = mapToGlobal( QPoint( 0, 0 ) ).y() - totalH - FlyoutPopupOffset + shadow;
            if ( aboveY >= avail.top() )
            {
                globalPos.setY( aboveY );
                opensAbove = true;
            }
        }
        globalPos.setX( qBound( avail.left(), globalPos.x(), qMax( avail.left(), avail.right() - totalW ) ) );
    }

    d->popupVisible = true;
    d->setAppFilterInstalled( true );
    d->popup->prepareAndOpen( globalPos, panelW, contentH, opensAbove );

    if ( d->searchable )
    {
        d->searchEdit->setFocus();
    }
    else
    {
        d->listWidget->setFocus();
    }
    update();
}

void ExMultiSelectComboBox::hidePopup()
{
    Q_D( ExMultiSelectComboBox );
    if ( d->popup && d->popup->isVisible() )
    {
        d->popup->closeAnimated();
    }
}

void ExMultiSelectComboBox::paintEvent( QPaintEvent* event )
{
    Q_UNUSED( event )
    Q_D( ExMultiSelectComboBox );

    QStyleOptionComboBox opt;
    opt.initFrom( this );
    opt.rect = rect();
    opt.subControls = QStyle::SC_ComboBoxFrame;
    opt.editable = false;
    opt.frame = true;

    QPainter painter( this );
    painter.setRenderHint( QPainter::Antialiasing, true );

    // 1. 复用 FluentUI3Style 绘制 WinUI 3 标准 ComboBox 底板与边框。
    style()->drawComplexControl( QStyle::CC_ComboBox, &opt, &painter, this );

    const bool dark = ExButtonOverlay::usesDarkScheme( this );
    const bool enabled = isEnabled();
    const QColor accent = ExButtonOverlay::accentColor( palette(), enabled ? QPalette::Active : QPalette::Disabled );

    // 1.1 与弹窗展开/收起同步的 0°~180° 旋转下拉箭头。
    opt.subControls = QStyle::SC_All;
    const QRectF arrowRect =
        QRectF( style()->subControlRect( QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxArrow, this ) )
            .adjusted( 4.0, 0.0, -4.0, 0.0 );
    if ( arrowRect.isValid() )
    {
        painter.save();
        painter.setFont( ExFontIcon::iconFont( 15 ) );
        painter.setPen( palette().color( enabled ? QPalette::Active : QPalette::Disabled, QPalette::Text ) );
        painter.translate( arrowRect.center() );
        painter.rotate( d->popupProgress * 180.0 );
        const QRectF localArrow( -arrowRect.width() * 0.5, -arrowRect.height() * 0.5, arrowRect.width(), arrowRect.height() );
        painter.drawText( localArrow, Qt::AlignCenter, ExFontIcon::iconString( SegoeIcon::ChevronDownMed ) );
        painter.restore();
    }

    const QRect field = d->editFieldRect();

    // 2. 绘制占位提示 / 拼接文本 / 胶囊标签芯片。
    const int selCount = d->selectedCount();
    if ( selCount == 0 )
    {
        if ( !d->placeholderText.isEmpty() )
        {
            QColor phColor = palette().color( enabled ? QPalette::Active : QPalette::Disabled, QPalette::PlaceholderText );
            if ( !phColor.isValid() || phColor == palette().color( QPalette::Text ) )
            {
                phColor = palette().color( QPalette::Mid );
            }
            painter.setPen( phColor );
            painter.setFont( font() );
            const QString elided = QFontMetrics( font() ).elidedText( d->placeholderText, Qt::ElideRight, field.width() );
            painter.drawText( field, Qt::AlignVCenter | Qt::AlignLeft, elided );
        }
    }
    else if ( d->displayMode == Text )
    {
        const QString joined = selectedTexts().join( d->separator );
        painter.setPen( palette().color( enabled ? QPalette::Active : QPalette::Disabled, QPalette::Text ) );
        painter.setFont( font() );
        const QString elided = QFontMetrics( font() ).elidedText( joined, Qt::ElideRight, field.width() );
        painter.drawText( field, Qt::AlignVCenter | Qt::AlignLeft, elided );
    }
    else
    {
        d->updateChipLayout();
        // 贴近 ComboBox 默认表面的极轻透 WinUI 3 Subtle 填充与细描边。
        const QColor chipBg = dark ? QColor( 255, 255, 255, 13 ) : QColor( 0, 0, 0, 9 );
        const QColor chipBorder = dark ? QColor( 255, 255, 255, 20 ) : QColor( 0, 0, 0, 16 );
        const QColor textColor = palette().color( enabled ? QPalette::Active : QPalette::Disabled, QPalette::Text );

        painter.setFont( font() );
        for ( int i = 0; i < d->chips.size(); ++i )
        {
            const ChipVisual& chip = d->chips.at( i );
            QColor bg = chipBg;
            QColor border = chipBorder;
            QColor fg = textColor;
            if ( chip.overflow )
            {
                bg = accent;
                bg.setAlphaF( dark ? 0.22 : 0.12 );
                border = accent;
                border.setAlphaF( dark ? 0.38 : 0.26 );
                fg = dark ? accent.lighter( 125 ) : accent.darker( 115 );
            }

            painter.setBrush( bg );
            painter.setPen( QPen( border, 1.0 ) );
            painter.drawRoundedRect( chip.rect.adjusted( 0.5, 0.5, -0.5, -0.5 ), ChipCornerRadius, ChipCornerRadius );

            if ( chip.overflow )
            {
                painter.setPen( fg );
                painter.drawText( chip.rect, Qt::AlignCenter, chip.label );
            }
            else
            {
                const QRectF textR( chip.rect.left() + ChipHPadding,
                                    chip.rect.top(),
                                    chip.closeRect.left() - chip.rect.left() - ChipHPadding - 2.0,
                                    chip.rect.height() );
                painter.setPen( fg );
                painter.drawText( textR, Qt::AlignVCenter | Qt::AlignLeft, chip.label );

                if ( i == d->hoveredCloseChip && enabled )
                {
                    painter.setPen( Qt::NoPen );
                    painter.setBrush( dark ? QColor( 255, 255, 255, 34 ) : QColor( 0, 0, 0, 22 ) );
                    painter.drawEllipse( chip.closeRect );
                }
                QColor xColor = fg;
                xColor.setAlphaF( i == d->hoveredCloseChip ? 0.95 : 0.58 );
                drawCloseGlyph( &painter, chip.closeRect, xColor, 1.25 );
            }
        }
    }

    // 3. 悬停且有选中项时绘制右侧一键清除按钮。
    if ( d->shouldShowClearButton() )
    {
        const QRectF clearR = d->clearButtonRect();
        QColor xColor = palette().color( QPalette::Text );
        xColor.setAlphaF( d->clearHovered ? 0.95 : 0.55 );
        drawCloseGlyph( &painter, clearR, xColor, 1.35 );
    }
}

void ExMultiSelectComboBox::mousePressEvent( QMouseEvent* event )
{
    Q_D( ExMultiSelectComboBox );
    if ( event->button() != Qt::LeftButton || !isEnabled() )
    {
        QWidget::mousePressEvent( event );
        return;
    }

    const QPointF pos = ExButtonOverlay::mousePos( event );

    // 1. 优先命中一键清除按钮。
    if ( d->shouldShowClearButton() && d->clearButtonRect().contains( pos ) )
    {
        clearSelection();
        event->accept();
        return;
    }

    // 2. 命中单个胶囊芯片上的 × 按钮直接移除该选项，不触发弹窗。
    if ( d->displayMode == Tags )
    {
        d->updateChipLayout();
        for ( const ChipVisual& chip : d->chips )
        {
            if ( !chip.overflow && chip.closeRect.contains( pos ) )
            {
                setSelected( chip.itemIndex, false );
                event->accept();
                return;
            }
        }
    }

    // 3. 防止点击本体关闭弹窗的瞬间又重新打开。
    if ( d->closedByOwnerClick && d->lastPopupHideTime.isValid() && d->lastPopupHideTime.elapsed() < 200 )
    {
        d->closedByOwnerClick = false;
        event->accept();
        return;
    }

    if ( d->popupVisible )
    {
        hidePopup();
    }
    else
    {
        showPopup();
    }
    event->accept();
}

void ExMultiSelectComboBox::mouseMoveEvent( QMouseEvent* event )
{
    Q_D( ExMultiSelectComboBox );
    const QPointF pos = ExButtonOverlay::mousePos( event );

    const bool newClearHover = d->shouldShowClearButton() && d->clearButtonRect().contains( pos );
    int newCloseHover = -1;
    if ( d->displayMode == Tags )
    {
        for ( int i = 0; i < d->chips.size(); ++i )
        {
            if ( !d->chips.at( i ).overflow && d->chips.at( i ).closeRect.contains( pos ) )
            {
                newCloseHover = i;
                break;
            }
        }
    }

    if ( newClearHover != d->clearHovered || newCloseHover != d->hoveredCloseChip )
    {
        d->clearHovered = newClearHover;
        d->hoveredCloseChip = newCloseHover;
        update();
    }
    QWidget::mouseMoveEvent( event );
}

void ExMultiSelectComboBox::leaveEvent( QEvent* event )
{
    Q_D( ExMultiSelectComboBox );
    d->clearHovered = false;
    d->hoveredCloseChip = -1;
    d->updateChipLayout();
    update();
    QWidget::leaveEvent( event );
}

void ExMultiSelectComboBox::keyPressEvent( QKeyEvent* event )
{
    if ( event->key() == Qt::Key_Space || event->key() == Qt::Key_Down
         || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter )
    {
        showPopup();
        event->accept();
        return;
    }
    if ( event->key() == Qt::Key_Backspace && isClearable() )
    {
        const QList<int> sel = selectedIndexes();
        if ( !sel.isEmpty() )
        {
            setSelected( sel.last(), false );
            event->accept();
            return;
        }
    }
    QWidget::keyPressEvent( event );
}

void ExMultiSelectComboBox::resizeEvent( QResizeEvent* event )
{
    Q_D( ExMultiSelectComboBox );
    QWidget::resizeEvent( event );
    d->updateChipLayout();
}

void ExMultiSelectComboBox::changeEvent( QEvent* event )
{
    Q_D( ExMultiSelectComboBox );
    QWidget::changeEvent( event );
    if ( event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange )
    {
        updateGeometry();
        d->updateChipLayout();
    }
    if ( event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange
         || event->type() == QEvent::StyleChange || event->type() == QEvent::EnabledChange )
    {
        update();
    }
}

bool ExMultiSelectComboBox::event( QEvent* event )
{
    Q_D( ExMultiSelectComboBox );
    if ( event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave )
    {
        d->updateChipLayout();
        update();
    }
    else if ( event->type() == QEvent::ToolTip && d->displayMode == Tags )
    {
        const auto* help = static_cast<QHelpEvent*>( event );
        for ( const ChipVisual& chip : d->chips )
        {
            if ( chip.overflow && chip.rect.contains( help->pos() ) )
            {
                const QStringList hidden = d->overflowTooltipItems();
                if ( !hidden.isEmpty() )
                {
                    QToolTip::showText( help->globalPos(), hidden.join( QStringLiteral( "\n" ) ), this );
                    return true;
                }
            }
        }
        QToolTip::hideText();
    }
    return QWidget::event( event );
}
