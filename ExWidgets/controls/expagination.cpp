#include "expagination.h"

#include "exfonticon.h"
#include "fluentui3styleproperties.h"

#include <QComboBox>
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
#    include <QEnterEvent>
#endif
#include <QEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVector>

namespace
{

constexpr int ButtonHeight = 30;
constexpr int ChevronIconPx = 15;
constexpr int SecondaryIconPx = 14;
constexpr int MaxSiblingCount = 5;
constexpr int MaxBoundaryCount = 3;

struct PageToken
{
    enum Kind
    {
        Page,
        PrevEllipsis,
        NextEllipsis
    };
    Kind kind = Page;
    int page = 1;
};

// 标准 MUI usePagination 折叠算法：始终保持可见槽位数稳定，且绝不为仅 1 页空缺显示省略号。
QVector<PageToken> buildPageTokens( int pageCount, int currentPage, int siblingCount, int boundaryCount )
{
    QVector<PageToken> tokens;
    if ( pageCount <= 0 )
    {
        return tokens;
    }

    const int maxDirect = boundaryCount * 2 + siblingCount * 2 + 3;
    if ( pageCount <= maxDirect )
    {
        tokens.reserve( pageCount );
        for ( int p = 1; p <= pageCount; ++p )
        {
            tokens.append( { PageToken::Page, p } );
        }
        return tokens;
    }

    const int startEnd = qMin( boundaryCount, pageCount );
    for ( int p = 1; p <= startEnd; ++p )
    {
        tokens.append( { PageToken::Page, p } );
    }

    const int siblingsStart = qMax(
        qMin( currentPage - siblingCount, pageCount - boundaryCount - siblingCount * 2 - 1 ),
        boundaryCount + 2 );
    const int siblingsEnd = qMin(
        qMax( currentPage + siblingCount, boundaryCount + siblingCount * 2 + 2 ),
        pageCount - boundaryCount - 1 );

    if ( siblingsStart > boundaryCount + 2 )
    {
        tokens.append( { PageToken::PrevEllipsis, 0 } );
    }
    else if ( boundaryCount + 1 < pageCount - boundaryCount )
    {
        tokens.append( { PageToken::Page, boundaryCount + 1 } );
    }

    for ( int p = siblingsStart; p <= siblingsEnd; ++p )
    {
        tokens.append( { PageToken::Page, p } );
    }

    if ( siblingsEnd < pageCount - boundaryCount - 1 )
    {
        tokens.append( { PageToken::NextEllipsis, 0 } );
    }
    else if ( pageCount - boundaryCount > boundaryCount )
    {
        tokens.append( { PageToken::Page, pageCount - boundaryCount } );
    }

    const int endStart = qMax( pageCount - boundaryCount + 1, boundaryCount + 1 );
    for ( int p = endStart; p <= pageCount; ++p )
    {
        tokens.append( { PageToken::Page, p } );
    }

    return tokens;
}

QToolButton* makeIconNavButton( QWidget* parent, SegoeIcon::Type glyph, int iconPx, const QString& toolTip )
{
    auto* btn = new QToolButton( parent );
    btn->setAutoRaise( true );
    btn->setFixedSize( ButtonHeight, ButtonHeight );
    btn->setIconSize( QSize( iconPx, iconPx ) );
    btn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( glyph ) );
    btn->setToolTip( toolTip );
    btn->setFocusPolicy( Qt::NoFocus );
    return btn;
}

// 支持省略号悬停切换为快退/快进图标（« / »）的轻量页码按钮。
class PageCellButton final : public QToolButton
{
public:
    explicit PageCellButton( QWidget* parent = nullptr )
        : QToolButton( parent )
    {
        setFixedHeight( ButtonHeight );
        setIconSize( QSize( SecondaryIconPx, SecondaryIconPx ) );
        setFocusPolicy( Qt::NoFocus );
    }

    void configurePage( int page, bool current )
    {
        m_kind = PageToken::Page;
        m_page = page;
        setProperty( IconGlyphProperty, QVariant() );
        setProperty( ButtonAccentStyleProperty, current );
        setAutoRaise( !current );
        setText( QString::number( page ) );
        setToolTip( QString() );

        const int textW = QFontMetrics( font() ).horizontalAdvance( text() );
        setFixedWidth( qMax( ButtonHeight, textW + 14 ) );
        update();
    }

    void configureEllipsis( PageToken::Kind kind, int jumpStep )
    {
        m_kind = kind;
        m_page = 0;
        setProperty( ButtonAccentStyleProperty, false );
        setAutoRaise( true );
        setText( QString() );
        setFixedWidth( ButtonHeight );
        setToolTip( kind == PageToken::PrevEllipsis
                        ? ExPagination::tr( "向前 %1 页" ).arg( jumpStep )
                        : ExPagination::tr( "向后 %1 页" ).arg( jumpStep ) );
        updateEllipsisGlyph( underMouse() );
    }

    [[nodiscard]] PageToken::Kind kind() const { return m_kind; }
    [[nodiscard]] int page() const { return m_page; }

protected:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    void enterEvent( QEnterEvent* event ) override
#else
    void enterEvent( QEvent* event ) override
#endif
    {
        QToolButton::enterEvent( event );
        if ( m_kind != PageToken::Page )
        {
            updateEllipsisGlyph( true );
        }
    }

    void leaveEvent( QEvent* event ) override
    {
        QToolButton::leaveEvent( event );
        if ( m_kind != PageToken::Page )
        {
            updateEllipsisGlyph( false );
        }
    }

private:
    void updateEllipsisGlyph( bool hovered )
    {
        const SegoeIcon::Type icon = !hovered
                                         ? SegoeIcon::More
                                         : ( m_kind == PageToken::PrevEllipsis ? SegoeIcon::Rewind : SegoeIcon::FastForward );
        setProperty( IconGlyphProperty, ExFontIcon::iconChar( icon ) );
        update();
    }

    PageToken::Kind m_kind = PageToken::Page;
    int m_page = 1;
};

} // namespace

class ExPaginationPrivate
{
public:
    explicit ExPaginationPrivate( ExPagination* qPtr )
        : q( qPtr )
    {
    }

    void init();
    void rebuildSizeCombo();
    void rebuildPagerButtons();
    void syncUi();
    void applyStateChange( int newTotal, int newPageSize, int newPageCount, int newCurrentPage, bool explicitCount );
    [[nodiscard]] int jumpStep() const;
    void commitQuickJump();

    ExPagination* q = nullptr;

    int total = 0;
    int pageSize = 10;
    int pageCount = 1;
    int currentPage = 1;
    int siblingCount = 1;
    int boundaryCount = 1;
    bool explicitPageCount = false;
    bool hideOnSinglePage = false;
    ExPagination::Features features = ExPagination::DefaultFeatures;
    QList<int> pageSizes = { 10, 20, 50, 100 };

    QHBoxLayout* rootLayout = nullptr;
    QLabel* totalLabel = nullptr;
    QComboBox* sizeCombo = nullptr;
    QToolButton* firstButton = nullptr;
    QToolButton* prevButton = nullptr;
    QWidget* pagerContainer = nullptr;
    QHBoxLayout* pagerLayout = nullptr;
    QVector<PageCellButton*> cellPool;
    QLabel* compactLabel = nullptr;
    QToolButton* nextButton = nullptr;
    QToolButton* lastButton = nullptr;
    QWidget* jumperContainer = nullptr;
    QLineEdit* jumperEdit = nullptr;
    QIntValidator* jumperValidator = nullptr;
};

void ExPaginationPrivate::init()
{
    q->setFocusPolicy( Qt::StrongFocus );
    q->setSizePolicy( QSizePolicy::Maximum, QSizePolicy::Fixed );

    rootLayout = new QHBoxLayout( q );
    rootLayout->setContentsMargins( 0, 0, 0, 0 );
    rootLayout->setSpacing( 6 );

    totalLabel = new QLabel( q );
    rootLayout->addWidget( totalLabel );

    sizeCombo = new QComboBox( q );
    sizeCombo->setFixedHeight( ButtonHeight );
    sizeCombo->setFocusPolicy( Qt::ClickFocus );
    QObject::connect( sizeCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), q, [this]( int idx )
                      {
                          if ( idx >= 0 )
                          {
                              const int selectedSize = sizeCombo->itemData( idx ).toInt();
                              if ( selectedSize > 0 )
                              {
                                  q->setPageSize( selectedSize );
                              }
                          }
                      } );
    rootLayout->addWidget( sizeCombo );

    firstButton = makeIconNavButton( q, SegoeIcon::Previous, SecondaryIconPx, ExPagination::tr( "首页" ) );
    QObject::connect( firstButton, &QToolButton::clicked, q, &ExPagination::firstPage );
    rootLayout->addWidget( firstButton );

    prevButton = makeIconNavButton( q, SegoeIcon::ChevronLeft, ChevronIconPx, ExPagination::tr( "上一页" ) );
    QObject::connect( prevButton, &QToolButton::clicked, q, &ExPagination::previousPage );
    rootLayout->addWidget( prevButton );

    pagerContainer = new QWidget( q );
    pagerLayout = new QHBoxLayout( pagerContainer );
    pagerLayout->setContentsMargins( 0, 0, 0, 0 );
    pagerLayout->setSpacing( 4 );
    rootLayout->addWidget( pagerContainer );

    compactLabel = new QLabel( q );
    compactLabel->setAlignment( Qt::AlignCenter );
    compactLabel->setMinimumWidth( 52 );
    rootLayout->addWidget( compactLabel );

    nextButton = makeIconNavButton( q, SegoeIcon::ChevronRight, ChevronIconPx, ExPagination::tr( "下一页" ) );
    QObject::connect( nextButton, &QToolButton::clicked, q, &ExPagination::nextPage );
    rootLayout->addWidget( nextButton );

    lastButton = makeIconNavButton( q, SegoeIcon::Next, SecondaryIconPx, ExPagination::tr( "尾页" ) );
    QObject::connect( lastButton, &QToolButton::clicked, q, &ExPagination::lastPage );
    rootLayout->addWidget( lastButton );

    jumperContainer = new QWidget( q );
    auto* jumperLayout = new QHBoxLayout( jumperContainer );
    jumperLayout->setContentsMargins( 4, 0, 0, 0 );
    jumperLayout->setSpacing( 6 );
    jumperLayout->addWidget( new QLabel( ExPagination::tr( "跳至" ), jumperContainer ) );

    jumperEdit = new QLineEdit( jumperContainer );
    jumperEdit->setFixedSize( 48, ButtonHeight );
    jumperEdit->setAlignment( Qt::AlignCenter );
    jumperValidator = new QIntValidator( 1, 1, jumperEdit );
    jumperEdit->setValidator( jumperValidator );
    QObject::connect( jumperEdit, &QLineEdit::returnPressed, q, [this] { commitQuickJump(); } );
    jumperLayout->addWidget( jumperEdit );
    jumperLayout->addWidget( new QLabel( ExPagination::tr( "页" ), jumperContainer ) );
    rootLayout->addWidget( jumperContainer );

    rebuildSizeCombo();
    syncUi();
}

void ExPaginationPrivate::rebuildSizeCombo()
{
    QSignalBlocker blocker( sizeCombo );
    sizeCombo->clear();

    QList<int> normalized = pageSizes;
    if ( !normalized.contains( pageSize ) )
    {
        normalized.prepend( pageSize );
    }

    int activeIdx = 0;
    for ( int i = 0; i < normalized.size(); ++i )
    {
        const int sz = normalized.at( i );
        sizeCombo->addItem( ExPagination::tr( "%1 条/页" ).arg( sz ), sz );
        if ( sz == pageSize )
        {
            activeIdx = i;
        }
    }
    sizeCombo->setCurrentIndex( activeIdx );
}

void ExPaginationPrivate::rebuildPagerButtons()
{
    const bool showPager = !features.testFlag( ExPagination::Compact )
                           && features.testFlag( ExPagination::ShowPager );
    pagerContainer->setVisible( showPager );
    if ( !showPager )
    {
        return;
    }

    const QVector<PageToken> tokens = buildPageTokens( pageCount, currentPage, siblingCount, boundaryCount );
    while ( cellPool.size() < tokens.size() )
    {
        auto* cell = new PageCellButton( pagerContainer );
        QObject::connect( cell, &QToolButton::clicked, q, [this, cell]
                          {
                              if ( cell->kind() == PageToken::Page )
                              {
                                  q->setCurrentPage( cell->page() );
                              }
                              else if ( cell->kind() == PageToken::PrevEllipsis )
                              {
                                  q->setCurrentPage( currentPage - jumpStep() );
                              }
                              else
                              {
                                  q->setCurrentPage( currentPage + jumpStep() );
                              }
                          } );
        pagerLayout->addWidget( cell );
        cellPool.append( cell );
    }

    const int step = jumpStep();
    for ( int i = 0; i < cellPool.size(); ++i )
    {
        PageCellButton* cell = cellPool.at( i );
        if ( i < tokens.size() )
        {
            const PageToken& tok = tokens.at( i );
            if ( tok.kind == PageToken::Page )
            {
                cell->configurePage( tok.page, tok.page == currentPage );
            }
            else
            {
                cell->configureEllipsis( tok.kind, step );
            }
            cell->setVisible( true );
        }
        else
        {
            cell->setVisible( false );
        }
    }
}

void ExPaginationPrivate::syncUi()
{
    const bool compact = features.testFlag( ExPagination::Compact );
    totalLabel->setVisible( !compact && features.testFlag( ExPagination::ShowTotal ) );
    totalLabel->setText( ExPagination::tr( "共 %1 条" ).arg( total ) );

    sizeCombo->setVisible( !compact && features.testFlag( ExPagination::ShowSizeChanger ) );
    firstButton->setVisible( features.testFlag( ExPagination::ShowFirstLast ) );
    lastButton->setVisible( features.testFlag( ExPagination::ShowFirstLast ) );
    compactLabel->setVisible( compact );
    compactLabel->setText( QStringLiteral( "%1 / %2" ).arg( currentPage ).arg( pageCount ) );
    jumperContainer->setVisible( !compact && features.testFlag( ExPagination::ShowQuickJumper ) );
    jumperValidator->setTop( qMax( 1, pageCount ) );

    const bool hasPrev = currentPage > 1;
    const bool hasNext = currentPage < pageCount;
    firstButton->setEnabled( hasPrev );
    prevButton->setEnabled( hasPrev );
    nextButton->setEnabled( hasNext );
    lastButton->setEnabled( hasNext );

    rebuildPagerButtons();

    if ( hideOnSinglePage )
    {
        q->setVisible( pageCount > 1 );
    }
    q->updateGeometry();
}

void ExPaginationPrivate::applyStateChange( int newTotal,
                                            int newPageSize,
                                            int newPageCount,
                                            int newCurrentPage,
                                            bool newExplicit )
{
    newTotal = qMax( 0, newTotal );
    newPageSize = qMax( 1, newPageSize );
    newPageCount = newExplicit
                       ? qMax( 1, newPageCount )
                       : qMax( 1, ( newTotal + newPageSize - 1 ) / newPageSize );
    newCurrentPage = qBound( 1, newCurrentPage, newPageCount );

    const bool totalDiff = ( total != newTotal );
    const bool sizeDiff = ( pageSize != newPageSize );
    const bool countDiff = ( pageCount != newPageCount );
    const bool pageDiff = ( currentPage != newCurrentPage );

    explicitPageCount = newExplicit;
    total = newTotal;
    pageSize = newPageSize;
    pageCount = newPageCount;
    currentPage = newCurrentPage;

    if ( sizeDiff )
    {
        rebuildSizeCombo();
    }
    syncUi();

    if ( totalDiff )
    {
        emit q->totalChanged( total );
    }
    if ( sizeDiff )
    {
        emit q->pageSizeChanged( pageSize );
    }
    if ( countDiff )
    {
        emit q->pageCountChanged( pageCount );
    }
    if ( pageDiff )
    {
        emit q->currentPageChanged( currentPage );
    }
    if ( pageDiff || sizeDiff )
    {
        emit q->paginationChanged( currentPage, pageSize );
    }
}

int ExPaginationPrivate::jumpStep() const
{
    return qMax( 5, siblingCount * 2 + 1 );
}

void ExPaginationPrivate::commitQuickJump()
{
    bool ok = false;
    const int target = jumperEdit->text().trimmed().toInt( &ok );
    jumperEdit->clear();
    if ( ok )
    {
        q->setCurrentPage( target );
    }
}

ExPagination::ExPagination( QWidget* parent )
    : QWidget( parent )
    , d_ptr( new ExPaginationPrivate( this ) )
{
    d_ptr->init();
}

ExPagination::~ExPagination() = default;

int ExPagination::total() const
{
    Q_D( const ExPagination );
    return d->total;
}

void ExPagination::setTotal( int value )
{
    Q_D( ExPagination );
    value = qMax( 0, value );
    if ( !d->explicitPageCount && d->total == value )
    {
        return;
    }
    d->applyStateChange( value, d->pageSize, d->pageCount, d->currentPage, false );
}

int ExPagination::pageSize() const
{
    Q_D( const ExPagination );
    return d->pageSize;
}

void ExPagination::setPageSize( int value )
{
    Q_D( ExPagination );
    value = qMax( 1, value );
    if ( d->pageSize == value )
    {
        return;
    }
    d->applyStateChange( d->total, value, d->pageCount, d->currentPage, d->explicitPageCount );
}

int ExPagination::pageCount() const
{
    Q_D( const ExPagination );
    return d->pageCount;
}

void ExPagination::setPageCount( int value )
{
    Q_D( ExPagination );
    value = qMax( 1, value );
    if ( d->explicitPageCount && d->pageCount == value )
    {
        return;
    }
    d->applyStateChange( d->total, d->pageSize, value, d->currentPage, true );
}

int ExPagination::currentPage() const
{
    Q_D( const ExPagination );
    return d->currentPage;
}

void ExPagination::setCurrentPage( int value )
{
    Q_D( ExPagination );
    value = qBound( 1, value, d->pageCount );
    if ( d->currentPage == value )
    {
        return;
    }
    d->applyStateChange( d->total, d->pageSize, d->pageCount, value, d->explicitPageCount );
}

int ExPagination::siblingCount() const
{
    Q_D( const ExPagination );
    return d->siblingCount;
}

void ExPagination::setSiblingCount( int value )
{
    Q_D( ExPagination );
    value = qBound( 0, value, MaxSiblingCount );
    if ( d->siblingCount == value )
    {
        return;
    }
    d->siblingCount = value;
    d->syncUi();
    emit siblingCountChanged( value );
}

int ExPagination::boundaryCount() const
{
    Q_D( const ExPagination );
    return d->boundaryCount;
}

void ExPagination::setBoundaryCount( int value )
{
    Q_D( ExPagination );
    value = qBound( 1, value, MaxBoundaryCount );
    if ( d->boundaryCount == value )
    {
        return;
    }
    d->boundaryCount = value;
    d->syncUi();
    emit boundaryCountChanged( value );
}

ExPagination::Features ExPagination::features() const
{
    Q_D( const ExPagination );
    return d->features;
}

void ExPagination::setFeatures( Features value )
{
    Q_D( ExPagination );
    if ( d->features == value )
    {
        return;
    }
    d->features = value;
    d->syncUi();
    emit featuresChanged( value );
}

bool ExPagination::hideOnSinglePage() const
{
    Q_D( const ExPagination );
    return d->hideOnSinglePage;
}

void ExPagination::setHideOnSinglePage( bool value )
{
    Q_D( ExPagination );
    if ( d->hideOnSinglePage == value )
    {
        return;
    }
    d->hideOnSinglePage = value;
    setVisible( !value || d->pageCount > 1 );
    emit hideOnSinglePageChanged( value );
}

QList<int> ExPagination::pageSizes() const
{
    Q_D( const ExPagination );
    return d->pageSizes;
}

void ExPagination::setPageSizes( const QList<int>& sizes )
{
    Q_D( ExPagination );
    QList<int> cleaned;
    for ( int sz : sizes )
    {
        if ( sz > 0 && !cleaned.contains( sz ) )
        {
            cleaned.append( sz );
        }
    }
    if ( cleaned.isEmpty() || cleaned == d->pageSizes )
    {
        return;
    }
    d->pageSizes = cleaned;
    d->rebuildSizeCombo();
    emit pageSizesChanged( d->pageSizes );
}

int ExPagination::offset() const
{
    Q_D( const ExPagination );
    return ( d->currentPage - 1 ) * d->pageSize;
}

void ExPagination::firstPage()
{
    setCurrentPage( 1 );
}

void ExPagination::previousPage()
{
    Q_D( ExPagination );
    setCurrentPage( d->currentPage - 1 );
}

void ExPagination::nextPage()
{
    Q_D( ExPagination );
    setCurrentPage( d->currentPage + 1 );
}

void ExPagination::lastPage()
{
    Q_D( ExPagination );
    setCurrentPage( d->pageCount );
}

void ExPagination::keyPressEvent( QKeyEvent* event )
{
    Q_D( ExPagination );
    switch ( event->key() )
    {
    case Qt::Key_Left:
        previousPage();
        event->accept();
        return;
    case Qt::Key_Right:
        nextPage();
        event->accept();
        return;
    case Qt::Key_Home:
        firstPage();
        event->accept();
        return;
    case Qt::Key_End:
        lastPage();
        event->accept();
        return;
    case Qt::Key_PageUp:
        setCurrentPage( d->currentPage - d->jumpStep() );
        event->accept();
        return;
    case Qt::Key_PageDown:
        setCurrentPage( d->currentPage + d->jumpStep() );
        event->accept();
        return;
    default:
        QWidget::keyPressEvent( event );
        return;
    }
}
