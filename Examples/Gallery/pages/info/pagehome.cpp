#include "pagehome.h"

#include <exfonticon.h>

#include <QApplication>
#include <QDesktopServices>
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
#    include <QEnterEvent>
#endif
#include <QEvent>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStyle>
#include <QStyleOption>
#include <QStyleOptionFrame>
#include <QVBoxLayout>
#include <QVector>
#include <QtMath>
#include <functional>

namespace
{
/// 判断当前是否处于暗色主题
bool isDarkTheme( const QPalette& pal )
{
    if ( qApp )
    {
        const QVariant scheme = qApp->property( "_q_colorscheme" );
        if ( scheme.isValid() )
        {
            return scheme.toInt() == 1;
        }
    }
    return pal.color( QPalette::Window ).lightness() < 128;
}

/// 读取当前主题强调色（兼容 Qt 5 与 Qt 6.6+）
QColor resolveAccentColor( const QPalette& pal )
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 6, 0 )
    const QColor accent = pal.color( QPalette::Active, QPalette::Accent );
#else
    const QColor accent = pal.color( QPalette::Active, QPalette::Highlight );
#endif
    return accent.isValid() ? accent : QColor( QStringLiteral( "#0078D4" ) );
}

/// 高清图标图片显示控件（直接渲染外部资源 PNG，支持暗色主题可选反色）
class HomeImageIcon final : public QWidget
{
public:
    HomeImageIcon( const QString& iconPath, int boxSize, bool invertInDark = false, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_invertInDark( invertInDark )
    {
        setFixedSize( boxSize, boxSize );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_TransparentForMouseEvents, true );

        m_lightPixmap = QPixmap( iconPath );
        if ( m_invertInDark && !m_lightPixmap.isNull() )
        {
            QImage darkImg = m_lightPixmap.toImage().convertToFormat( QImage::Format_ARGB32 );
            darkImg.invertPixels( QImage::InvertRgb );
            m_darkPixmap = QPixmap::fromImage( darkImg );
        }
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        const bool dark    = isDarkTheme( palette() );
        const QPixmap& pix = ( dark && m_invertInDark && !m_darkPixmap.isNull() ) ? m_darkPixmap : m_lightPixmap;
        if ( pix.isNull() )
        {
            return;
        }

        QPainter painter( this );
        painter.setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );

        const QSizeF targetSize = QSizeF( pix.size() ).scaled( QSizeF( size() ), Qt::KeepAspectRatio );
        const QRectF targetRect( ( width() - targetSize.width() ) / 2.0,
                                 ( height() - targetSize.height() ) / 2.0,
                                 targetSize.width(),
                                 targetSize.height() );
        painter.drawPixmap( targetRect, pix, QRectF( pix.rect() ) );
    }

private:
    QPixmap m_lightPixmap;
    QPixmap m_darkPixmap;
    bool m_invertInDark{ false };
};

/// 卡片右上角精致强调色小圆点（对标 FluentUI Gallery 卡片标记）
class AccentStatusDot final : public QWidget
{
public:
    explicit AccentStatusDot( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setFixedSize( 8, 8 );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_TransparentForMouseEvents, true );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );
        painter.setPen( Qt::NoPen );
        painter.setBrush( resolveAccentColor( palette() ) );
        painter.drawEllipse( QRectF( rect() ).adjusted( 0.5, 0.5, -0.5, -0.5 ) );
    }
};

/// 可点击的原生 isCard 卡片容器：底色/圆角/描边完全由 FluentUI3Style 的 isCard 统一绘制
class ClickableFluentCard : public QWidget
{
public:
    explicit ClickableFluentCard( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setProperty( "isCard", true );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_Hover, true );
        setCursor( Qt::PointingHandCursor );
        setFocusPolicy( Qt::TabFocus );
    }

    std::function<void()> onClicked;

protected:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    void enterEvent( QEnterEvent* event ) override
#else
    void enterEvent( QEvent* event ) override
#endif
    {
        m_hovered = true;
        update();
        QWidget::enterEvent( event );
    }

    void leaveEvent( QEvent* event ) override
    {
        m_hovered = false;
        m_pressed = false;
        update();
        QWidget::leaveEvent( event );
    }

    void mousePressEvent( QMouseEvent* event ) override
    {
        if ( event && event->button() == Qt::LeftButton )
        {
            m_pressed = true;
            update();
            event->accept();
            return;
        }
        QWidget::mousePressEvent( event );
    }

    void mouseReleaseEvent( QMouseEvent* event ) override
    {
        if ( event && event->button() == Qt::LeftButton )
        {
            const bool trigger = m_pressed && rect().contains( event->pos() );
            m_pressed          = false;
            update();
            if ( trigger && onClicked )
            {
                onClicked();
            }
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent( event );
    }

    void keyPressEvent( QKeyEvent* event ) override
    {
        if ( event && ( event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space ) )
        {
            if ( onClicked )
            {
                onClicked();
            }
            event->accept();
            return;
        }
        QWidget::keyPressEvent( event );
    }

    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );

        // 显式调用 FluentUI3Style 的原生 isCard 绘制（PE_Widget），确保浅/暗/高对比度/壁纸模式只画一遍
        QStyleOption opt;
        opt.initFrom( this );
        style()->drawPrimitive( QStyle::PE_Widget, &opt, &painter, this );

        // 悬停或按下时叠一层极淡的高亮交互反馈
        if ( !m_hovered && !m_pressed )
        {
            return;
        }

        painter.setRenderHint( QPainter::Antialiasing, true );
        const bool dark   = isDarkTheme( palette() );
        const QRectF r    = QRectF( rect() ).adjusted( 0.5, 0.5, -0.5, -0.5 );
        const QColor fill = m_pressed ? ( dark ? QColor( 255, 255, 255, 14 ) : QColor( 0, 0, 0, 10 ) )
                                      : ( dark ? QColor( 255, 255, 255, 8 ) : QColor( 0, 0, 0, 5 ) );
        const QColor stroke = dark ? QColor( 255, 255, 255, 36 ) : QColor( 0, 0, 0, 28 );
        painter.setPen( QPen( stroke, 1.0 ) );
        painter.setBrush( fill );
        painter.drawRoundedRect( r, 4.0, 4.0 );
    }

private:
    bool m_hovered{ false };
    bool m_pressed{ false };
};

/// 响应式多列等宽卡片网格
class HomeCardGrid final : public QWidget
{
public:
    HomeCardGrid( int minCardWidth, int maxColumns, int hSpacing, int vSpacing, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_minCardWidth( minCardWidth )
        , m_maxColumns( maxColumns )
        , m_hSpacing( hSpacing )
        , m_vSpacing( vSpacing )
    {
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );

        m_grid = new QGridLayout( this );
        m_grid->setContentsMargins( 0, 0, 0, 0 );
        m_grid->setHorizontalSpacing( hSpacing );
        m_grid->setVerticalSpacing( vSpacing );
    }

    void setCards( const QVector<QWidget*>& cards )
    {
        for ( QWidget* oldCard : m_cards )
        {
            m_grid->removeWidget( oldCard );
            oldCard->deleteLater();
        }
        m_cards       = cards;
        m_currentCols = 0;
        relayout( width() );
    }

protected:
    void resizeEvent( QResizeEvent* event ) override
    {
        QWidget::resizeEvent( event );
        relayout( event->size().width() );
    }

private:
    void relayout( int availableWidth )
    {
        if ( m_cards.isEmpty() )
        {
            return;
        }

        const int effectiveWidth = availableWidth > 0 ? availableWidth : 960;
        const int targetCols =
            qBound( 1, ( effectiveWidth + m_hSpacing ) / qMax( 1, m_minCardWidth + m_hSpacing ), m_maxColumns );

        if ( targetCols == m_currentCols )
        {
            return;
        }

        for ( QWidget* card : m_cards )
        {
            m_grid->removeWidget( card );
        }
        for ( int c = 0; c < m_maxColumns; ++c )
        {
            m_grid->setColumnStretch( c, 0 );
        }

        m_currentCols = targetCols;
        for ( int c = 0; c < targetCols; ++c )
        {
            m_grid->setColumnStretch( c, 1 );
        }

        for ( int i = 0; i < m_cards.size(); ++i )
        {
            m_grid->addWidget( m_cards.at( i ), i / targetCols, i % targetCols );
        }

        updateGeometry();
    }

    QGridLayout* m_grid{ nullptr };
    QVector<QWidget*> m_cards;
    int m_minCardWidth{ 240 };
    int m_maxColumns{ 4 };
    int m_hSpacing{ 12 };
    int m_vSpacing{ 12 };
    int m_currentCols{ 0 };
};

/// 刷新容器内所有次级描述标签的颜色为当前主题的 QPalette::Mid
void refreshMutedLabels( QWidget* root )
{
    if ( !root )
    {
        return;
    }
    const QColor muted = root->palette().color( QPalette::Mid );
    const auto labels  = root->findChildren<QLabel*>( QStringLiteral( "homeMutedText" ) );
    for ( QLabel* label : labels )
    {
        QPalette p = label->palette();
        p.setColor( QPalette::WindowText, muted );
        label->setPalette( p );
    }
}

/// 创建 Hero 横幅上的 isCard 大卡片
ClickableFluentCard* createHeroCard( const PageHome::HeroLinkItem& item, QWidget* parent )
{
    auto* card = new ClickableFluentCard( parent );
    card->setFixedSize( 206, 198 );

    auto* layout = new QVBoxLayout( card );
    layout->setContentsMargins( 18, 18, 16, 14 );
    layout->setSpacing( 0 );

    layout->addWidget( new HomeImageIcon( item.iconPath, 46, item.invertIconInDark, card ), 0, Qt::AlignLeft );
    layout->addSpacing( 14 );

    auto* titleLabel = new QLabel( item.title, card );
    QFont titleFont  = titleLabel->font();
    titleFont.setPixelSize( 14 );
    titleFont.setBold( true );
    titleLabel->setFont( titleFont );
    titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
    layout->addWidget( titleLabel );
    layout->addSpacing( 6 );

    auto* descLabel = new QLabel( item.description, card );
    descLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
    descLabel->setWordWrap( true );
    QFont descFont = descLabel->font();
    descFont.setPixelSize( 12 );
    descLabel->setFont( descFont );
    descLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
    layout->addWidget( descLabel );

    layout->addStretch( 1 );

    // 右下角外链 / 站内跳转小图标
    const bool isExternal = item.externalUrl.isValid() && !item.externalUrl.isEmpty();
    auto* cornerIcon      = new QLabel(
        ExFontIcon::iconString( isExternal ? SegoeIcon::OpenInNewWindow : SegoeIcon::ChevronRight ), card );
    cornerIcon->setObjectName( QStringLiteral( "homeMutedText" ) );
    cornerIcon->setFont( ExFontIcon::iconFont( 12 ) );
    cornerIcon->setAttribute( Qt::WA_TransparentForMouseEvents, true );
    layout->addWidget( cornerIcon, 0, Qt::AlignRight | Qt::AlignBottom );

    return card;
}

/// 创建下方关键控件 isCard 卡片（左侧图标徽章 + 标题/右上角蓝点 + 描述）
ClickableFluentCard* createSampleCard( const PageHome::SampleCardItem& item, QWidget* parent )
{
    auto* card = new ClickableFluentCard( parent );
    card->setFixedHeight( 92 );
    card->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );

    auto* row = new QHBoxLayout( card );
    row->setContentsMargins( 16, 14, 14, 14 );
    row->setSpacing( 14 );

    row->addWidget( new HomeImageIcon( item.iconPath, 44, false, card ), 0, Qt::AlignVCenter );

    auto* textCol = new QVBoxLayout();
    textCol->setContentsMargins( 0, 0, 0, 0 );
    textCol->setSpacing( 4 );

    auto* headerRow = new QHBoxLayout();
    headerRow->setContentsMargins( 0, 0, 0, 0 );
    headerRow->setSpacing( 6 );

    auto* titleLabel = new QLabel( item.title, card );
    QFont titleFont  = titleLabel->font();
    titleFont.setPixelSize( 14 );
    titleFont.setBold( true );
    titleLabel->setFont( titleFont );
    titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
    headerRow->addWidget( titleLabel, 1 );
    headerRow->addWidget( new AccentStatusDot( card ), 0, Qt::AlignTop | Qt::AlignRight );

    auto* descLabel = new QLabel( item.description, card );
    descLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
    descLabel->setWordWrap( true );
    QFont descFont = descLabel->font();
    descFont.setPixelSize( 12 );
    descLabel->setFont( descFont );
    descLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );

    textCol->addLayout( headerRow );
    textCol->addWidget( descLabel, 1 );
    row->addLayout( textCol, 1 );

    return card;
}

/// 顶部 Hero 标题区：整块铺设浅色/暗色 3D 丝绸波浪图，大标题与 3 张 isCard 大卡片完整落在横幅之上
class HomeHeroBanner final : public QWidget
{
public:
    explicit HomeHeroBanner( QWidget* parent = nullptr )
        : QWidget( parent )
        , m_lightPixmap( QStringLiteral( ":/images/home_banner_light.jpg" ) )
        , m_darkPixmap( QStringLiteral( ":/images/home_banner_dark.jpg" ) )
    {
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );

        auto* rootLayout = new QVBoxLayout( this );
        rootLayout->setContentsMargins( 28, 28, 28, 22 );
        rootLayout->setSpacing( 60 );

        auto* titleLabel = new QLabel( QStringLiteral( "FluentUI3 Gallery" ), this );
        QFont titleFont  = titleLabel->font();
        titleFont.setPixelSize( 38 );
        titleFont.setBold( true );
        titleLabel->setFont( titleFont );
        rootLayout->addWidget( titleLabel );

        m_cardRow = new QHBoxLayout();
        m_cardRow->setContentsMargins( 0, 0, 0, 0 );
        m_cardRow->setSpacing( 14 );
        m_cardRow->addStretch( 1 );
        rootLayout->addLayout( m_cardRow );
    }

    void setHeroCards( const QVector<QWidget*>& cards )
    {
        for ( QWidget* oldCard : m_cards )
        {
            m_cardRow->removeWidget( oldCard );
            oldCard->deleteLater();
        }
        m_cards = cards;

        for ( int i = 0; i < m_cards.size(); ++i )
        {
            m_cardRow->insertWidget( i, m_cards.at( i ), 0, Qt::AlignTop );
        }
        refreshMutedLabels( this );
    }

    void invalidateCache()
    {
        m_cachedBanner = QPixmap();
        refreshMutedLabels( this );
        for ( QWidget* card : m_cards )
        {
            if ( card )
            {
                card->update();
                const auto children = card->findChildren<QWidget*>();
                for ( QWidget* child : children )
                {
                    child->update();
                }
            }
        }
        update();
    }

protected:
    void resizeEvent( QResizeEvent* event ) override
    {
        QWidget::resizeEvent( event );
        m_cachedBanner = QPixmap();
    }

    void paintEvent( QPaintEvent* ) override
    {
        const int w = width();
        const int h = height();
        if ( w <= 0 || h <= 0 )
        {
            return;
        }

        const bool dark = isDarkTheme( palette() );
        const qreal dpr = devicePixelRatioF();
        if ( m_cachedBanner.isNull() || m_cachedSize != QSize( w, h ) || m_cachedDark != dark || !qFuzzyCompare( m_cachedDpr, dpr ) )
        {
            rebuildBannerCache( w, h, dark, dpr );
        }

        QPainter painter( this );
        painter.drawPixmap( 0, 0, m_cachedBanner );
    }

private:
    void rebuildBannerCache( int w, int h, bool dark, qreal dpr )
    {
        m_cachedSize = QSize( w, h );
        m_cachedDark = dark;
        m_cachedDpr  = dpr;

        QPixmap out( qCeil( w * dpr ), qCeil( h * dpr ) );
        out.setDevicePixelRatio( dpr );
        out.fill( Qt::transparent );

        QPainter p( &out );
        p.setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );

        const QRectF r( 0.0, 0.0, w, h );
        qreal topRadius = 4.0;
        if ( qApp )
        {
            const QVariant rProp = qApp->property( "secondLevelRoundingRadius" );
            if ( rProp.isValid() )
            {
                topRadius = qMax<qreal>( 0.0, rProp.toReal() );
            }
        }

        // 顶部两角使用与外层 PE_Frame 完全一致的标准圆弧半径裁剪，底部保持直角
        QPainterPath clipPath;
        clipPath.addRoundedRect( QRectF( r.left(), r.top(), r.width(), r.height() + topRadius ), topRadius, topRadius );
        p.setClipPath( clipPath );

        // 按比例铺满并靠右对齐，确保右侧 3D 丝绸波浪完整呈现、左侧留干净空间给标题与卡片
        const QPixmap& src = dark ? m_darkPixmap : m_lightPixmap;
        if ( !src.isNull() )
        {
            const QSizeF scaledSize = QSizeF( src.size() ).scaled( r.size(), Qt::KeepAspectRatioByExpanding );
            const QRectF targetRect( r.right() - scaledSize.width(),
                                     r.center().y() - scaledSize.height() / 2.0,
                                     scaledSize.width(),
                                     scaledSize.height() );
            p.drawPixmap( targetRect, src, QRectF( src.rect() ) );
        }

        // 底部柔和 Alpha 羽化，自然融入下方页面底色或壁纸
        p.setClipping( false );
        p.setCompositionMode( QPainter::CompositionMode_DestinationIn );
        QLinearGradient fadeMask( r.topLeft(), r.bottomLeft() );
        fadeMask.setColorAt( 0.00, QColor( 0, 0, 0, 255 ) );
        fadeMask.setColorAt( 0.80, QColor( 0, 0, 0, 255 ) );
        fadeMask.setColorAt( 1.00, QColor( 0, 0, 0, 0 ) );
        p.fillRect( r, fadeMask );
        p.end();

        m_cachedBanner = out;
    }

    QPixmap m_lightPixmap;
    QPixmap m_darkPixmap;
    QPixmap m_cachedBanner;
    QSize m_cachedSize;
    bool m_cachedDark{ false };
    qreal m_cachedDpr{ 1.0 };

    QHBoxLayout* m_cardRow{ nullptr };
    QVector<QWidget*> m_cards;
};
/// 顶层透明穿透的 1px 圆角边框覆盖层：复用当前 QStyle 的 PE_Frame 原生描边，避免被满幅 Banner 压坏圆角
class HomeFrameBorderOverlay final : public QFrame
{
public:
    explicit HomeFrameBorderOverlay( QWidget* parent = nullptr )
        : QFrame( parent )
    {
        setFrameShape( QFrame::StyledPanel );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_TransparentForMouseEvents, true );
        setFocusPolicy( Qt::NoFocus );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );

        QStyleOptionFrame opt;
        initStyleOption( &opt );
        opt.palette.setBrush( QPalette::Base, Qt::NoBrush );
        style()->drawPrimitive( QStyle::PE_Frame, &opt, &painter, this );
    }
};
}  // namespace

PageHome::PageHome( QWidget* parent )
    : QFrame( parent )
{
    // 自身采用 NoFrame 避免 StyledPanel 默认 4px frameWidth，通过 paintEvent + 顶层边框层标准复用 PE_Frame
    setFrameShape( QFrame::NoFrame );
    setAutoFillBackground( false );
    setAttribute( Qt::WA_StyledBackground, false );

    auto* rootLayout = new QVBoxLayout( this );
    rootLayout->setContentsMargins( 0, 0, 0, 0 );
    rootLayout->setSpacing( 0 );

    m_scrollArea = new QScrollArea( this );
    m_scrollArea->setWidgetResizable( true );
    m_scrollArea->setFrameShape( QFrame::NoFrame );
    m_scrollArea->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    m_scrollArea->setAutoFillBackground( false );
    m_scrollArea->viewport()->setAutoFillBackground( false );
    m_scrollArea->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    rootLayout->addWidget( m_scrollArea );

    m_contentWidget = new QWidget( m_scrollArea );
    m_contentWidget->setAutoFillBackground( false );
    m_contentWidget->setAttribute( Qt::WA_StyledBackground, false );
    m_scrollArea->setWidget( m_contentWidget );

    auto* contentLayout = new QVBoxLayout( m_contentWidget );
    contentLayout->setContentsMargins( 0, 0, 0, 28 );
    contentLayout->setSpacing( 0 );

    // 1. 顶部 3D 丝绸波浪 Hero 横幅（标题 + 3 张 isCard 大卡片落在横幅上）
    m_heroBanner = new HomeHeroBanner( m_contentWidget );
    contentLayout->addWidget( m_heroBanner );

    // 2. 下方两排精简关键卡片区
    auto* bodyContainer = new QWidget( m_contentWidget );
    bodyContainer->setAutoFillBackground( false );
    bodyContainer->setAttribute( Qt::WA_StyledBackground, false );
    auto* bodyLayout = new QVBoxLayout( bodyContainer );
    bodyLayout->setContentsMargins( 28, 16, 28, 0 );
    bodyLayout->setSpacing( 24 );

    QFont sectionFont = font();
    sectionFont.setPixelSize( 18 );
    sectionFont.setBold( true );

    // 分组 1：最近新增
    m_addedSection = new QWidget( bodyContainer );
    m_addedSection->setAutoFillBackground( false );
    m_addedSection->setAttribute( Qt::WA_StyledBackground, false );
    auto* addedLayout = new QVBoxLayout( m_addedSection );
    addedLayout->setContentsMargins( 0, 0, 0, 0 );
    addedLayout->setSpacing( 12 );

    auto* addedTitle = new QLabel( tr( "最近新增" ), m_addedSection );
    addedTitle->setFont( sectionFont );
    addedLayout->addWidget( addedTitle );

    m_addedGrid = new HomeCardGrid( 240, 4, 12, 12, m_addedSection );
    addedLayout->addWidget( m_addedGrid );
    bodyLayout->addWidget( m_addedSection );

    // 分组 2：最近更新
    m_updatedSection = new QWidget( bodyContainer );
    m_updatedSection->setAutoFillBackground( false );
    m_updatedSection->setAttribute( Qt::WA_StyledBackground, false );
    auto* updatedLayout = new QVBoxLayout( m_updatedSection );
    updatedLayout->setContentsMargins( 0, 0, 0, 0 );
    updatedLayout->setSpacing( 12 );

    auto* updatedTitle = new QLabel( tr( "最近更新" ), m_updatedSection );
    updatedTitle->setFont( sectionFont );
    updatedLayout->addWidget( updatedTitle );

    m_updatedGrid = new HomeCardGrid( 240, 4, 12, 12, m_updatedSection );
    updatedLayout->addWidget( m_updatedGrid );
    bodyLayout->addWidget( m_updatedSection );

    bodyLayout->addStretch( 1 );
    contentLayout->addWidget( bodyContainer, 1 );

    // 顶层 1px 原生圆角边框层，始终叠在内容之上保证四角圆角锐利完整
    m_borderOverlay = new HomeFrameBorderOverlay( this );
    m_borderOverlay->setGeometry( rect() );
    m_borderOverlay->raise();
}

void PageHome::setHeroLinks( const QList<HeroLinkItem>& items )
{
    auto* banner = static_cast<HomeHeroBanner*>( m_heroBanner );
    if ( !banner )
    {
        return;
    }

    QVector<QWidget*> cards;
    cards.reserve( items.size() );
    for ( const HeroLinkItem& item : items )
    {
        ClickableFluentCard* card = createHeroCard( item, banner );
        card->onClicked           = [ this, pageIndex = item.pageIndex, url = item.externalUrl ]()
        {
            if ( url.isValid() && !url.isEmpty() )
            {
                QDesktopServices::openUrl( url );
            }
            else if ( pageIndex >= 0 )
            {
                emit navigateRequested( pageIndex );
            }
        };
        cards.push_back( card );
    }
    banner->setHeroCards( cards );
}

void PageHome::setSampleSections( const QList<SampleCardItem>& recentlyAdded, const QList<SampleCardItem>& recentlyUpdated )
{
    auto buildCards = [ this ]( const QList<SampleCardItem>& items, QWidget* parentGrid ) -> QVector<QWidget*>
    {
        QVector<QWidget*> cards;
        cards.reserve( items.size() );
        for ( const SampleCardItem& item : items )
        {
            ClickableFluentCard* card = createSampleCard( item, parentGrid );
            card->onClicked           = [ this, pageIndex = item.pageIndex ]()
            {
                if ( pageIndex >= 0 )
                {
                    emit navigateRequested( pageIndex );
                }
            };
            cards.push_back( card );
        }
        return cards;
    };

    m_addedSection->setVisible( !recentlyAdded.isEmpty() );
    if ( auto* grid = static_cast<HomeCardGrid*>( m_addedGrid ) )
    {
        grid->setCards( buildCards( recentlyAdded, grid ) );
    }

    m_updatedSection->setVisible( !recentlyUpdated.isEmpty() );
    if ( auto* grid = static_cast<HomeCardGrid*>( m_updatedGrid ) )
    {
        grid->setCards( buildCards( recentlyUpdated, grid ) );
    }

    refreshThemeStyles();
}

void PageHome::changeEvent( QEvent* event )
{
    QFrame::changeEvent( event );
    if ( !event )
    {
        return;
    }

    if ( event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange
         || event->type() == QEvent::StyleChange )
    {
        refreshThemeStyles();
    }
}

void PageHome::paintEvent( QPaintEvent* )
{
    QPainter painter( this );
    painter.setRenderHint( QPainter::Antialiasing, true );

    // 底层复用当前 QStyle 的 PE_Frame(NoFrame) 绘制圆角 QPalette::Base 背景，不画边框
    QStyleOptionFrame opt;
    initStyleOption( &opt );
    opt.frameShape = QFrame::NoFrame;
    style()->drawPrimitive( QStyle::PE_Frame, &opt, &painter, this );
}

void PageHome::resizeEvent( QResizeEvent* event )
{
    QFrame::resizeEvent( event );
    if ( m_borderOverlay )
    {
        m_borderOverlay->setGeometry( rect() );
        m_borderOverlay->raise();
    }
}

void PageHome::refreshThemeStyles()
{
    if ( auto* banner = static_cast<HomeHeroBanner*>( m_heroBanner ) )
    {
        banner->invalidateCache();
    }
    refreshMutedLabels( m_contentWidget );
    if ( m_borderOverlay )
    {
        m_borderOverlay->update();
    }
    update();
}
