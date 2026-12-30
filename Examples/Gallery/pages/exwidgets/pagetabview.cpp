#include "pagetabview.h"

#include <excombobox.h>
#include <exfonticon.h>
#include <extabbar.h>
#include <extabview.h>

#include <QAction>
#include <QCheckBox>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

#include <functional>
#include <memory>

namespace
{

QLabel* makeDescriptionLabel( const QString& text, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    label->setWordWrap( true );
    QPalette pal = label->palette();
    pal.setColor( QPalette::WindowText, pal.color( QPalette::Mid ) );
    label->setPalette( pal );
    return label;
}

QAction* addMenuAction( QMenu* menu, const QIcon& icon, const QString& text, QObject* ctx, std::function<void()> fn )
{
    QAction* act = icon.isNull() ? menu->addAction( text ) : menu->addAction( icon, text );
    QObject::connect( act, &QAction::triggered, ctx, std::move( fn ) );
    return act;
}

class TabDemoContentPage final : public QWidget
{
public:
    TabDemoContentPage( const QString& title, const QString& subtitle, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_title( title )
        , m_subtitle( subtitle )
    {
    }

    void setColors( const QColor& bg, const QColor& fg )
    {
        m_bg = bg;
        m_fg = fg;
        update();
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter p( this );
        p.fillRect( rect(), m_bg );

        QFont titleFont = font();
        titleFont.setPointSize( 12 );
        titleFont.setBold( true );
        p.setFont( titleFont );
        p.setPen( m_fg );
        p.drawText( QRect( 20, 18, width() - 40, 26 ), Qt::AlignLeft | Qt::AlignVCenter, m_title );

        QColor subColor = m_fg;
        subColor.setAlpha( 175 );
        p.setFont( font() );
        p.setPen( subColor );
        p.drawText( QRect( 20, 50, width() - 40, height() - 64 ),
                    Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                    m_subtitle );
    }

private:
    QString m_title;
    QString m_subtitle;
    QColor m_bg{ 0x0c, 0x0c, 0x0c };
    QColor m_fg{ Qt::white };
};

class ShieldHeaderBadge final : public QWidget
{
public:
    explicit ShieldHeaderBadge( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setToolTip( tr( "前置槽位示例 (TabStripHeader)" ) );
        setFixedSize( 32, 28 );
    }

    void setIconColor( const QColor& color )
    {
        if ( m_color == color )
            return;
        m_color = color;
        update();
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter p( this );
        p.setRenderHint( QPainter::TextAntialiasing, true );
        p.setFont( ExFontIcon::iconFont( 15 ) );
        p.setPen( m_color );
        p.drawText( rect().adjusted( 4, 0, 0, 0 ), Qt::AlignCenter, ExFontIcon::iconString( SegoeIcon::DefenderApp ) );
    }

private:
    QColor m_color{ 255, 255, 255, 175 };
};

QIcon makeColorBadgeIcon( const QColor& bg, const QString& label )
{
    QPixmap pm( 32, 32 );
    pm.setDevicePixelRatio( 2.0 );
    pm.fill( Qt::transparent );
    QPainter p( &pm );
    p.setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing );
    p.setPen( Qt::NoPen );
    p.setBrush( bg );
    p.drawRoundedRect( QRectF( 1.0, 1.5, 14.0, 13.0 ), 2.5, 2.5 );
    QFont f;
    f.setPixelSize( 8 );
    f.setBold( true );
    p.setFont( f );
    p.setPen( Qt::white );
    p.drawText( QRectF( 1.0, 1.5, 14.0, 13.0 ), Qt::AlignCenter, label );
    return QIcon( pm );
}

void applyThemeOption( ExTabBar* bar, int option )
{
    if ( !bar )
        return;
    switch ( option )
    {
        case 0 :
            bar->setThemePreset( ExTabTheme::Preset::System );
            break;
        case 1 :
            bar->setThemePreset( ExTabTheme::Preset::Dark );
            break;
        case 2 :
            bar->setThemePreset( ExTabTheme::Preset::Light );
            break;
        case 3 :
            bar->setThemePreset( ExTabTheme::Preset::LegacyDark );
            break;
        case 4 :
            bar->setThemePreset( ExTabTheme::Preset::LegacyLight );
            break;
        case 5 :
            bar->setThemePreset( ExTabTheme::Preset::WinUiSystem );
            break;
        default :
            bar->setThemePreset( ExTabTheme::Preset::System );
            break;
    }
}

void syncTabViewDemoPages( ExTabView* view, ShieldHeaderBadge* badge = nullptr )
{
    if ( !view )
        return;
    const ExTabTheme& t = view->theme();
    for ( int i = 0; i < view->count(); ++i )
    {
        if ( auto* page = dynamic_cast<TabDemoContentPage*>( view->widget( i ) ) )
        {
            page->setColors( t.tabActiveBg, t.textActive );
        }
    }
    if ( badge )
    {
        const bool isDark = !ExTabColorUtil::isLightColor( t.barBg );
        badge->setIconColor( isDark ? QColor( 255, 255, 255, 170 ) : QColor( 0, 0, 0, 155 ) );
    }
}

// 被拖出到独立窗口时的轻量承载窗，支持再拖回 Gallery 合入
class TornOutTabWindow final : public QWidget
{
public:
    explicit TornOutTabWindow( const ExTabView* templateView )
        : QWidget( nullptr )
    {
        setAttribute( Qt::WA_DeleteOnClose, true );
        setWindowTitle( tr( "ExTabView 独立窗口" ) );
        resize( 680, 320 );

        auto* root = new QVBoxLayout( this );
        root->setContentsMargins( 0, 0, 0, 0 );
        root->setSpacing( 0 );

        m_view = new ExTabView( this );
        if ( templateView )
        {
            m_view->setTheme( templateView->theme() );
            m_view->setFollowSystemTheme( templateView->followsSystemTheme() );
            m_view->setTabWidthMode( templateView->tabWidthMode() );
            m_view->setCloseButtonOverlayMode( templateView->closeButtonOverlayMode() );
            m_view->setAddButtonMode( templateView->addButtonMode() );
            m_view->setCanTearOutTabs( true );
        }
        root->addWidget( m_view, 1 );

        connect( m_view, &ExTabView::tabCloseRequested, m_view, &ExTabView::removeTab );
        connect( m_view, &ExTabView::lastTabClosed, this, &QWidget::close );
        connect( m_view, &ExTabView::newTabRequested, this, [ this ]() {
            auto* page = new TabDemoContentPage( tr( "新建标签页" ), tr( "可拖回主窗口合并。" ) );
            m_view->addTab( page, makeColorBadgeIcon( QColor( 0x26, 0x4f, 0x86 ), QStringLiteral( ">_" ) ), tr( "Terminal" ) );
            syncTabViewDemoPages( m_view );
        } );
        connect( m_view, &ExTabView::tearOutWindowRequested, this, [ this ]( ExTabViewTearOutWindowRequest* req ) {
            auto* win          = new TornOutTabWindow( m_view );
            req->targetTabView = win->tabView();
        } );
        connect( m_view, &ExTabView::themeChanged, this, [ this ]( const ExTabTheme& ) { syncTabViewDemoPages( m_view ); } );
        connect( m_view, &ExTabView::externalTabDropped, this,
                 [ this ]( QWidget*, ExTabView*, int ) { syncTabViewDemoPages( m_view ); } );
    }

    ExTabView* tabView() const { return m_view; }

private:
    ExTabView* m_view{ nullptr };
};

} // namespace

PageTabView::PageTabView( QWidget* parent )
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

    auto* pageTitle = new QLabel( tr( "标签视图" ), content );
    QFont titleFont = pageTitle->font();
    titleFont.setPointSize( 16 );
    titleFont.setBold( true );
    pageTitle->setFont( titleFont );
    mainLayout->addWidget( pageTitle );
    mainLayout->addWidget( makeDescriptionLabel( tr( "支持拖拽排序、跨窗拖出合并、右键菜单与多种主题预设。" ), content ) );

    auto* ctrlRow1 = new QHBoxLayout();
    ctrlRow1->setSpacing( 10 );

    auto* themeCombo = new ExComboBox( content );
    themeCombo->addItems( { tr( "跟随系统" ),
                            tr( "深色" ),
                            tr( "浅色" ),
                            tr( "深色(旧版)" ),
                            tr( "浅色(旧版)" ),
                            tr( "WinUI 3 (跟随系统)" ) } );
    auto* widthCombo = new ExComboBox( content );
    widthCombo->addItems( { tr( "Equal (等宽)" ), tr( "SizeToContent (自适应)" ), tr( "Compact (紧凑)" ) } );
    auto* closeCombo = new ExComboBox( content );
    closeCombo->addItems( { tr( "Close: Auto" ), tr( "Close: OnPointerOver" ) } );
    auto* addCombo = new ExComboBox( content );
    addCombo->addItems( { tr( "Add: Split" ), tr( "Add: Single" ), tr( "Add: None" ) } );

    ctrlRow1->addWidget( new QLabel( tr( "主题：" ), content ) );
    ctrlRow1->addWidget( themeCombo );
    ctrlRow1->addWidget( new QLabel( tr( "宽度：" ), content ) );
    ctrlRow1->addWidget( widthCombo );
    ctrlRow1->addWidget( closeCombo );
    ctrlRow1->addWidget( addCombo );
    ctrlRow1->addStretch( 1 );
    mainLayout->addLayout( ctrlRow1 );

    auto* ctrlRow2 = new QHBoxLayout();
    ctrlRow2->setSpacing( 16 );
    auto* headerCheck = new QCheckBox( tr( "前置槽位 (TabStripHeader)" ), content );
    headerCheck->setChecked( true );
    auto* tearOutCheck = new QCheckBox( tr( "允许拖出独立成窗与合并" ), content );
    tearOutCheck->setChecked( true );
    auto* viewStatus = new QLabel( content );
    ctrlRow2->addWidget( headerCheck );
    ctrlRow2->addWidget( tearOutCheck );
    ctrlRow2->addStretch( 1 );
    ctrlRow2->addWidget( viewStatus );
    mainLayout->addLayout( ctrlRow2 );

    auto* tabView = new ExTabView( content );
    tabView->setMinimumHeight( 260 );
    tabView->setThemePreset( ExTabTheme::Preset::System );
    tabView->setCanTearOutTabs( true );

    auto* shield = new ShieldHeaderBadge();
    tabView->setTabStripHeader( shield );

    auto tabSeq       = std::make_shared<int>( 0 );
    auto createTabPage = [ tabSeq, tabView ]( const QString& title, const QString& desc ) {
        ++( *tabSeq );
        auto* page = new TabDemoContentPage( QStringLiteral( "%1  #%2" ).arg( title ).arg( *tabSeq ), desc );
        page->setColors( tabView->theme().tabActiveBg, tabView->theme().textActive );
        return page;
    };

    const QIcon psIcon    = makeColorBadgeIcon( QColor( 0x26, 0x4f, 0x86 ), QStringLiteral( ">_" ) );
    const QIcon codeIcon  = makeColorBadgeIcon( QColor( 0x3b, 0x3b, 0x3b ), QStringLiteral( "C:" ) );
    const QIcon cloudIcon = makeColorBadgeIcon( QColor( 0xe9, 0x54, 0x20 ), QStringLiteral( "U" ) );
    const QIcon docIcon   = makeColorBadgeIcon( QColor( 0x00, 0x78, 0xd4 ), QStringLiteral( "C+" ) );

    tabView->addTab( createTabPage( tr( "PowerShell" ), tr( "支持拖拽排序与拖出独立成窗。" ) ),
                     psIcon,
                     tr( "Administrator: PowerShell" ) );
    tabView->addTab( createTabPage( tr( "Command Prompt" ), tr( "右键标签可配色、锁定或批量关闭。" ) ),
                     codeIcon,
                     tr( "Command Prompt" ) );
    tabView->addTab( createTabPage( tr( "Ubuntu" ), tr( "超出宽度时支持左右按钮与滚轮滚动。" ) ),
                     cloudIcon,
                     tr( "Ubuntu-24.04" ) );
    tabView->addTab( createTabPage( tr( "构建输出" ), tr( "支持中键关闭与快捷键切换。" ) ),
                     docIcon,
                     tr( "Build Output" ) );
    tabView->setCurrentIndex( 0 );
    syncTabViewDemoPages( tabView, shield );

    mainLayout->addWidget( tabView, 1 );

    auto refreshStatus = [ tabView, viewStatus ]() {
        const int idx = tabView->currentIndex();
        viewStatus->setText( tr( "共 %1 个标签 · 当前：%2" )
                                 .arg( tabView->count() )
                                 .arg( idx >= 0 ? tabView->tabText( idx ) : QStringLiteral( "-" ) ) );
    };
    refreshStatus();

    connect( tabView, &ExTabView::tabCloseRequested, tabView, &ExTabView::removeTab );
    connect( tabView, &ExTabView::currentChanged, this, [ refreshStatus ]( int ) { refreshStatus(); } );
    connect( tabView, &ExTabView::countChanged, this, [ refreshStatus ]( int ) { refreshStatus(); } );
    connect( tabView, &ExTabView::themeChanged, this, [ tabView, shield ]( const ExTabTheme& ) {
        syncTabViewDemoPages( tabView, shield );
    } );
    connect( tabView, &ExTabView::externalTabDropped, this, [ tabView, shield ]( QWidget*, ExTabView*, int ) {
        syncTabViewDemoPages( tabView, shield );
    } );
    connect( tabView, &ExTabView::tearOutWindowRequested, this, [ tabView ]( ExTabViewTearOutWindowRequest* req ) {
        auto* win          = new TornOutTabWindow( tabView );
        req->targetTabView = win->tabView();
    } );

    connect( tabView, &ExTabView::newTabRequested, this, [ tabView, createTabPage, psIcon ]() {
        tabView->addTab( createTabPage( tr( "PowerShell" ), tr( "通过 + 按钮新建的标签页。" ) ),
                         psIcon,
                         tr( "PowerShell" ) );
    } );

    connect( tabView, &ExTabView::dropdownRequested, this,
             [ this, tabView, createTabPage, psIcon, codeIcon, cloudIcon ]( const QPoint& anchorPos ) {
                 auto* menu = new QMenu( this );
                 menu->setAttribute( Qt::WA_DeleteOnClose );
                 tabView->setDropdownHighlighted( true );
                 connect( menu, &QMenu::aboutToHide, tabView, [ tabView ]() { tabView->setDropdownHighlighted( false ); } );
                 addMenuAction( menu, psIcon, tr( "PowerShell" ), this, [ tabView, createTabPage, psIcon ]() {
                     tabView->addTab( createTabPage( tr( "PowerShell" ), tr( "Windows PowerShell 配置文件。" ) ),
                                      psIcon,
                                      tr( "PowerShell" ) );
                 } );
                 addMenuAction( menu, codeIcon, tr( "Command Prompt" ), this, [ tabView, createTabPage, codeIcon ]() {
                     tabView->addTab( createTabPage( tr( "Command Prompt" ), tr( "命令提示符配置文件。" ) ),
                                      codeIcon,
                                      tr( "Command Prompt" ) );
                 } );
                 addMenuAction( menu, cloudIcon, tr( "Ubuntu" ), this, [ tabView, createTabPage, cloudIcon ]() {
                     tabView->addTab( createTabPage( tr( "Ubuntu" ), tr( "WSL Linux 配置文件。" ) ),
                                      cloudIcon,
                                      tr( "Ubuntu" ) );
                 } );
                 menu->popup( anchorPos );
             } );

    connect( tabView, &ExTabView::tabContextMenuRequested, this,
             [ this, tabView, createTabPage ]( int index, const QPoint& globalPos ) {
                 if ( index < 0 || index >= tabView->count() )
                     return;
                 QWidget* anchorPage = tabView->widget( index );
                 auto* menu          = new QMenu( this );
                 menu->setAttribute( Qt::WA_DeleteOnClose );

                 addMenuAction( menu, QIcon(), tr( "复制标签页" ), this, [ tabView, anchorPage, createTabPage ]() {
                     const int cur = tabView->indexOf( anchorPage );
                     if ( cur < 0 )
                         return;
                     ExTabItem item = tabView->tabItem( cur );
                     tabView->insertTab( cur + 1, createTabPage( item.title, tr( "复制生成的标签页。" ) ), item );
                 } );

                 auto* colorMenu = menu->addMenu( tr( "标签颜色" ) );
                 const QList<QPair<QString, QColor>> colors = {
                     { tr( "默认（清除）" ), QColor() },
                     { tr( "海洋蓝" ), QColor( 0x00, 0x67, 0xc0 ) },
                     { tr( "翡翠绿" ), QColor( 0x10, 0x7c, 0x10 ) },
                     { tr( "珊瑚红" ), QColor( 0xc4, 0x2b, 0x1c ) },
                     { tr( "琥珀黄" ), QColor( 0xe3, 0xa2, 0x1a ) },
                     { tr( "紫罗兰" ), QColor( 0x6b, 0x3f, 0xa0 ) },
                 };
                 for ( const auto& pair : colors )
                 {
                     addMenuAction( colorMenu, QIcon(), pair.first, this, [ tabView, anchorPage, c = pair.second ]() {
                         const int cur = tabView->indexOf( anchorPage );
                         if ( cur >= 0 )
                             tabView->setTabColor( cur, c );
                     } );
                 }

                 const bool closable = tabView->isTabClosable( index );
                 addMenuAction( menu,
                                QIcon(),
                                closable ? tr( "锁定（禁止关闭）" ) : tr( "解锁（允许关闭）" ),
                                this,
                                [ tabView, anchorPage, closable ]() {
                                    const int cur = tabView->indexOf( anchorPage );
                                    if ( cur >= 0 )
                                        tabView->setTabClosable( cur, !closable );
                                } );

                 menu->addSeparator();
                 QAction* actClose = addMenuAction( menu, QIcon(), tr( "关闭" ), this, [ tabView, anchorPage ]() {
                     const int cur = tabView->indexOf( anchorPage );
                     if ( cur >= 0 && tabView->isTabClosable( cur ) )
                         tabView->removeTab( cur );
                 } );
                 actClose->setEnabled( tabView->tabsClosable() && closable );

                 QAction* actOthers =
                     addMenuAction( menu, QIcon(), tr( "关闭其他标签页" ), this, [ tabView, anchorPage ]() {
                         for ( int i = tabView->count() - 1; i >= 0; --i )
                         {
                             if ( tabView->widget( i ) != anchorPage && tabView->isTabClosable( i ) )
                                 tabView->removeTab( i );
                         }
                     } );
                 actOthers->setEnabled( tabView->tabsClosable() && tabView->count() > 1 );

                 menu->popup( globalPos );
             } );

    connect( themeCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this,
             [ tabView, shield ]( int option ) {
                 applyThemeOption( tabView->tabBar(), option );
                 syncTabViewDemoPages( tabView, shield );
             } );
    connect( widthCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, [ tabView ]( int idx ) {
        tabView->setTabWidthMode( static_cast<ExTabBar::TabWidthMode>( idx ) );
    } );
    connect( closeCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, [ tabView ]( int idx ) {
        tabView->setCloseButtonOverlayMode( static_cast<ExTabBar::CloseButtonOverlayMode>( idx ) );
    } );
    connect( addCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, [ tabView ]( int idx ) {
        if ( idx == 0 )
            tabView->setAddButtonMode( ExTabBar::AddButtonMode::Split );
        else if ( idx == 1 )
            tabView->setAddButtonMode( ExTabBar::AddButtonMode::Single );
        else
            tabView->setAddButtonMode( ExTabBar::AddButtonMode::None );
    } );
    connect( headerCheck, &QCheckBox::toggled, shield, &QWidget::setVisible );
    connect( tearOutCheck, &QCheckBox::toggled, tabView, &ExTabView::setCanTearOutTabs );

    scrollArea->setWidget( content );
}
