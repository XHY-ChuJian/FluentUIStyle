//=============================================================================
// MainWindow Implementation
// FluentUI3 Style Demo Application
//=============================================================================

#include "mainwindow.h"

#include "pageactionbuttons.h"
#include "pageaudiolevelmeter.h"
#include "pageborderbeam.h"
#include "pagecarousel.h"
#include "pagechangelog.h"
#include "pagefeedback.h"
#include "pageliquidgauge.h"
#include "pagenavigationhint.h"
#include "pagepaginationmultiselect.h"
#include "pageprogressring.h"
#include "pageradialgauge.h"
#include "pagesystemresources.h"
#include "pagetabview.h"
#include "pagetimeline.h"


#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 ) && !defined( Q_OS_ANDROID )
#    include "audiomaticplayerwidget.h"
#else
#    include "pagespectrum.h"
#endif

#ifdef GALLERY_ENABLE_I18N
#    include "applanguage.h"
#endif
#include <algorithm>

#include "ui_mainwindow.h"


// Qt Core Headers
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QEasingCurve>
#include <QEvent>
#include <QFile>
#include <QKeySequence>
#include <QPainter>
#include <QPointer>
#include <QRegularExpression>
#include <QScreen>
#include <QSvgRenderer>
#include <QTextStream>
#include <QTimer>


// Qt GUI Headers
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>

// Qt Widgets Headers
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QList>
#include <QListView>
#include <QMap>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOptionComboBox>
#include <QTabBar>
#include <QTextDocument>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>


// Project Headers
#include <excombobox.h>
#include <exexpander.h>
#include <exfonticon.h>
#include <exinfobarhost.h>
#include <exmessagebox.h>
#include <exnavtreewidget.h>
#include <exstackedwidget.h>
#include <extour.h>
#include <exwinuinavigationview.h>

#include "fluentui3styleproperties.h"
#include "pageabout.h"
#include "pagecolor.h"
#include "pagedialog.h"
#include "pagehome.h"
#include "pageinstalledsoftware.h"
#include "pagerangeslider.h"
#include "pagesegoeicongallery.h"
#include "pagetab.h"
#include "pagetablewidgets.h"

#include "font-icon/fonticon.h"

#ifdef GALLERY_ENABLE_FRAMELESS
#    include <fluenttitlebar.h>
#    include <fluentwindowframe.h>
#endif
#ifdef HAS_FLUENTUI3_STYLE_LIB
#    include "fluentui3style.h"
#endif

//=============================================================================
// Forward Declarations
//=============================================================================

void applyStandardMenuIcons( QMenu* menu, QWidget* widget );

static void refreshFluentStyle()
{
#ifdef Q_OS_WIN
    qApp->setStyle( "FluentUI3" );
#elif defined( HAS_FLUENTUI3_STYLE_LIB )
    qApp->setStyle( new FluentUI3Style );
#endif
}

static void applyAccentColor( const QColor& color )
{
    qApp->setProperty( "_q_accent_color", color.isValid() ? QVariant( color ) : QVariant() );
    refreshFluentStyle();
}

#ifdef Q_OS_WIN
#    include <windows.h>
#endif
void setTopMost( QWidget* w, bool topMost )
{
#ifdef Q_OS_WIN
    SetWindowPos( (HWND)w->winId(), topMost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
#else
    w->setWindowFlag( Qt::WindowStaysOnTopHint, topMost );
    w->show();
#endif
}

namespace {

QString buildConfigurationName()
{
#ifdef NDEBUG
    return QStringLiteral( "Release" );
#else
    return QStringLiteral( "Debug" );
#endif
}

QString targetArchitectureName()
{
#if defined( _M_X64 ) || defined( __x86_64__ ) || defined( __amd64__ )
    return QStringLiteral( "x64" );
#elif defined( _M_IX86 ) || defined( __i386__ )
    return QStringLiteral( "x86" );
#elif defined( _M_ARM64 ) || defined( __aarch64__ )
    return QStringLiteral( "ARM64" );
#else
    return QStringLiteral( "UnknownArch" );
#endif
}

bool widgetBgModeUsesBackdrop( WidgetBgMode mode )
{
    switch ( mode )
    {
        case WidgetBgMode::DwmBlur :
            return true;
        default :
            return false;
    }
}

QString widgetBgModeBackdropKey( WidgetBgMode mode )
{
    switch ( mode )
    {
        case WidgetBgMode::DwmBlur :
            return QStringLiteral( "dwm-blur" );
        default :
            return {};
    }
}

/// 按比例将前景色与背景色混合为实色（供 Qt 富文本 #RRGGBB 渲染）
QColor blendColor( const QColor& fg, const QColor& bg, qreal alpha )
{
    const qreal clamped = qBound<qreal>( 0.0, alpha, 1.0 );
    const qreal inv     = 1.0 - clamped;
    return QColor( qRound( fg.red() * clamped + bg.red() * inv ),
                   qRound( fg.green() * clamped + bg.green() * inv ),
                   qRound( fg.blue() * clamped + bg.blue() * inv ) );
}

/// 判断当前是否处于暗色主题
bool isDarkColorScheme( const QPalette& pal )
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

/// 解析当前全局强调色（兼容 Qt 5 与 Qt 6.6+）
QColor resolveLogAccentColor( const QPalette& pal )
{
    if ( qApp )
    {
        const QVariant custom = qApp->property( "_q_accent_color" );
        if ( custom.isValid() && custom.canConvert<QColor>() )
        {
            const QColor c = custom.value<QColor>();
            if ( c.isValid() )
            {
                return c;
            }
        }
    }
#if QT_VERSION >= QT_VERSION_CHECK( 6, 6, 0 )
    const QColor accent = pal.color( QPalette::Active, QPalette::Accent );
#else
    const QColor accent = pal.color( QPalette::Active, QPalette::Highlight );
#endif
    return accent.isValid() ? accent : QColor( QStringLiteral( "#0078D4" ) );
}

/// 确保强调色在当前明暗底色上有足够文字对比度
QColor ensureReadableAccent( const QColor& accent, bool dark )
{
    if ( dark && accent.lightness() < 135 )
    {
        return blendColor( QColor( Qt::white ), accent, 0.32 );
    }
    if ( !dark && accent.lightness() > 145 )
    {
        return blendColor( QColor( Qt::black ), accent, 0.25 );
    }
    return accent;
}

/// 将单条日志格式化为带轻量模块强调与动作语义着色的 HTML 片段
QString formatChangelogItemHtml( const QString& rawItem,
                                 const QString& accentHex,
                                 const QString& optHex,
                                 const QString& fixHex,
                                 const QString& strongHex )
{
    QString remaining = rawItem.trimmed();
    QString prefixHtml;

    static const QRegularExpression moduleRegex( QStringLiteral(
        "^((?:Gallery|FluentUI3Style|ExWidgets|AudiomaticMini|QWindowKit|Ex[A-Z][A-Za-z0-9]*|Q[A-Z][A-Za-z0-9]*))(\\s+)(.*)$" ) );
    static const QRegularExpression actionRegex(
        QStringLiteral( "^(新增|支持|集成|优化|美化|完善|升级|调整|全面|重构|修复|消除)(.*)$" ) );

    const QRegularExpressionMatch modMatch = moduleRegex.match( remaining );
    if ( modMatch.hasMatch() )
    {
        prefixHtml += QStringLiteral( "<span style=\"color:%1; font-weight:600;\">%2</span>%3" )
                          .arg( strongHex, modMatch.captured( 1 ).toHtmlEscaped(), modMatch.captured( 2 ).toHtmlEscaped() );
        remaining = modMatch.captured( 3 );
    }

    const QRegularExpressionMatch actMatch = actionRegex.match( remaining );
    if ( actMatch.hasMatch() )
    {
        const QString action = actMatch.captured( 1 );
        QString actionColor  = accentHex;
        if ( action == QStringLiteral( "修复" ) || action == QStringLiteral( "消除" ) )
        {
            actionColor = fixHex;
        }
        else if ( action != QStringLiteral( "新增" ) && action != QStringLiteral( "支持" ) && action != QStringLiteral( "集成" ) )
        {
            actionColor = optHex;
        }
        prefixHtml += QStringLiteral( "<span style=\"color:%1; font-weight:600;\">%2</span>" )
                          .arg( actionColor, action.toHtmlEscaped() );
        remaining = actMatch.captured( 2 );

        // 处理「新增 ExCarousel ...」句式中的紧邻控件/模块名
        const QRegularExpressionMatch trailingModMatch = moduleRegex.match( remaining.trimmed() );
        if ( trailingModMatch.hasMatch() && remaining.startsWith( QLatin1Char( ' ' ) ) )
        {
            prefixHtml += QStringLiteral( " <span style=\"color:%1; font-weight:600;\">%2</span>%3" )
                              .arg( strongHex,
                                    trailingModMatch.captured( 1 ).toHtmlEscaped(),
                                    trailingModMatch.captured( 2 ).toHtmlEscaped() );
            remaining = trailingModMatch.captured( 3 );
        }
    }

    return prefixHtml + remaining.toHtmlEscaped();
}

/// 将 changelog.txt 渲染为适配 Qt QTextDocument 与当前明暗/强调色主题的富文本 HTML
QString buildChangelogHtml( const QString& content, bool dark, const QColor& accent )
{
    const QString textHex    = dark ? QStringLiteral( "#E8E8E8" ) : QStringLiteral( "#1F1F1F" );
    const QString strongHex  = dark ? QStringLiteral( "#FFFFFF" ) : QStringLiteral( "#111111" );
    const QString dateHex    = dark ? QStringLiteral( "#D4D4D4" ) : QStringLiteral( "#3A3A3A" );
    const QString mutedHex   = dark ? QStringLiteral( "#9A9A9A" ) : QStringLiteral( "#6B6B6B" );
    const QString dividerHex = dark ? QStringLiteral( "#343434" ) : QStringLiteral( "#E5E5E5" );
    const QString optHex     = dark ? QStringLiteral( "#5EEAD4" ) : QStringLiteral( "#0E7490" );
    const QString fixHex     = dark ? QStringLiteral( "#FBBF24" ) : QStringLiteral( "#B45309" );

    const QColor readableAccent = ensureReadableAccent( accent, dark );
    const QString accentHex     = readableAccent.name( QColor::HexRgb );
    const QString badgeBgHex =
        blendColor( accent, dark ? QColor( QStringLiteral( "#202020" ) ) : QColor( QStringLiteral( "#FFFFFF" ) ), dark ? 0.24 : 0.14 )
            .name( QColor::HexRgb );

    struct ReleaseGroup
    {
        QString dateText;
        QStringList items;
    };

    static const QRegularExpression headerRegex( QStringLiteral( "^【更新内容(\\d{4})-(\\d{1,2})-(\\d{1,2})】$" ) );
    static const QRegularExpression prefixRegex( QStringLiteral( "^\\s*\\d+[\\.、]?\\s*" ) );

    QList<ReleaseGroup> groups;
    const QStringList rawLines = content.split( QLatin1Char( '\n' ) );
    for ( const QString& rawLine : rawLines )
    {
        const QString line = rawLine.trimmed();
        if ( line.isEmpty() )
        {
            continue;
        }

        const QRegularExpressionMatch headerMatch = headerRegex.match( line );
        if ( headerMatch.hasMatch() )
        {
            ReleaseGroup group;
            const QString year  = headerMatch.captured( 1 );
            const QString month = headerMatch.captured( 2 ).rightJustified( 2, QLatin1Char( '0' ) );
            const QString day   = headerMatch.captured( 3 ).rightJustified( 2, QLatin1Char( '0' ) );
            group.dateText      = QStringLiteral( "%1-%2-%3" ).arg( year, month, day );
            groups.append( group );
        }
        else if ( !groups.isEmpty() )
        {
            QString item = line;
            item.remove( prefixRegex );
            item = item.trimmed();
            if ( !item.isEmpty() )
            {
                groups.last().items.append( item );
            }
        }
    }

    QString html = QStringLiteral( "<div style=\"color:%1; font-size:12px;\">" ).arg( textHex );
    if ( groups.isEmpty() )
    {
        html += QStringLiteral( "<p style=\"margin:0; line-height:155%; color:%1;\">%2</p></div>" )
                    .arg( mutedHex, content.trimmed().toHtmlEscaped().replace( QLatin1Char( '\n' ), QStringLiteral( "<br/>" ) ) );
        return html;
    }

    for ( int g = 0; g < groups.size(); ++g )
    {
        const ReleaseGroup& group = groups.at( g );
        const bool isLatest       = ( g == 0 );
        const QString countText   = QObject::tr( "%1 项" ).arg( group.items.size() );

        if ( !isLatest )
        {
            html += QStringLiteral(
                        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\" "
                        "style=\"margin-top:10px; margin-bottom:8px;\">"
                        "<tr><td height=\"1\" bgcolor=\"%1\"></td></tr>"
                        "</table>" )
                        .arg( dividerHex );
        }

        // 版本日期头部
        if ( isLatest )
        {
            html += QStringLiteral(
                        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\" "
                        "style=\"margin-bottom:8px;\"><tr>"
                        "<td width=\"3\" bgcolor=\"%1\"></td>"
                        "<td width=\"7\"></td>"
                        "<td valign=\"middle\" align=\"left\" style=\"white-space:nowrap;\">"
                        "<span style=\"font-size:13px; font-weight:600; color:%2;\">%3</span>"
                        "&nbsp;&nbsp;"
                        "<span style=\"background-color:%4; color:%1; font-size:10px; font-weight:600;\">&nbsp;%5&nbsp;</span>"
                        "</td>"
                        "<td valign=\"middle\" align=\"right\" style=\"white-space:nowrap; font-size:11px; color:%6;\">%7</td>"
                        "</tr></table>" )
                        .arg( accentHex, strongHex, group.dateText.toHtmlEscaped(), badgeBgHex, QObject::tr( "最新" ), mutedHex, countText.toHtmlEscaped() );
        }
        else
        {
            html += QStringLiteral(
                        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\" "
                        "style=\"margin-bottom:6px;\"><tr>"
                        "<td valign=\"middle\" align=\"left\" style=\"white-space:nowrap; font-size:12px; font-weight:600; color:%1;\">%2</td>"
                        "<td valign=\"middle\" align=\"right\" style=\"white-space:nowrap; font-size:11px; color:%3;\">%4</td>"
                        "</tr></table>" )
                        .arg( dateHex, group.dateText.toHtmlEscaped(), mutedHex, countText.toHtmlEscaped() );
        }

        // 条目列表（两列悬挂缩进，避免序号折行错位）
        const QString bulletHex = isLatest ? accentHex : mutedHex;
        html += QStringLiteral( "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\">" );
        for ( const QString& item : group.items )
        {
            const QString itemHtml = formatChangelogItemHtml( item, accentHex, optHex, fixHex, strongHex );
            html += QStringLiteral(
                        "<tr>"
                        "<td width=\"13\" valign=\"top\" style=\"color:%1; font-size:12px; line-height:155%; padding-bottom:5px;\">&#8226;</td>"
                        "<td valign=\"top\" style=\"color:%2; font-size:12px; line-height:155%; padding-bottom:5px;\">%3</td>"
                        "</tr>" )
                        .arg( bulletHex, textHex, itemHtml );
        }
        html += QStringLiteral( "</table>" );
    }

    html += QStringLiteral( "</div>" );
    return html;
}

}  // namespace

//=============================================================================
// Global Variables
//=============================================================================

// Icon maps for menu and action icons
static QMap<QAction*, QString> g_actionIconMap;
static QMap<QMenu*, QString> g_menuIconMap;

//=============================================================================
// Helper Classes
//=============================================================================

//=============================================================================
// MinGW Context Menu Hooks
//=============================================================================

#if defined( __MINGW32__ ) || defined( Q_OS_LINUX )
static void hookContextMenu( QWidget* widget )
{
    if ( !widget )
    {
        return;
    }

    widget->setContextMenuPolicy( Qt::CustomContextMenu );
    QObject::connect( widget,
                      &QWidget::customContextMenuRequested,
                      widget,
                      [ widget ]( const QPoint& pos )
                      {
                          QMenu* menu = nullptr;

                          if ( QLineEdit* edit = qobject_cast<QLineEdit*>( widget ) )
                          {
                              menu = edit->createStandardContextMenu();
                          }
                          else if ( QTextEdit* textEdit = qobject_cast<QTextEdit*>( widget ) )
                          {
                              menu = textEdit->createStandardContextMenu();
                          }
                          else if ( QPlainTextEdit* plainEdit = qobject_cast<QPlainTextEdit*>( widget ) )
                          {
                              menu = plainEdit->createStandardContextMenu();
                          }
                          else if ( QComboBox* comboBox = qobject_cast<QComboBox*>( widget ) )
                          {
                              if ( comboBox->isEditable() && comboBox->lineEdit() )
                              {
                                  menu = comboBox->lineEdit()->createStandardContextMenu();
                              }
                          }
                          else if ( QAbstractSpinBox* spinBox = qobject_cast<QAbstractSpinBox*>( widget ) )
                          {
                              if ( QLineEdit* edit = spinBox->findChild<QLineEdit*>() )
                              {
                                  menu = edit->createStandardContextMenu();
                              }
                          }

                          if ( !menu )
                          {
                              return;
                          }

                          applyStandardMenuIcons( menu, widget );
                          menu->exec( widget->mapToGlobal( pos ) );
                          delete menu;
                      } );
}
#endif

//=============================================================================
// Fluent Icon Creation
//=============================================================================

QIcon createFluentIcon( const QString& unicode, QColor color = QColor() )
{
    const int pixelSize          = 25;
    const qreal devicePixelRatio = 1.0;
    QFont iconFont( "Segoe Fluent Icons" );
    iconFont.setPixelSize( pixelSize * devicePixelRatio );

    // Determine if we're using dark theme
    bool isDarkTheme = false;
    isDarkTheme      = qApp->property( "_q_colorscheme" ).toInt() == 1;

    // Create pixmap
    QPixmap pixmap( 30 * devicePixelRatio, 30 * devicePixelRatio );
    pixmap.setDevicePixelRatio( devicePixelRatio );
    pixmap.fill( Qt::transparent );

    // Draw icon
    QPainter painter( &pixmap );
    painter.setRenderHints( QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform );
    painter.setFont( iconFont );
    painter.setPen( color.isValid() ? color : ( isDarkTheme ? Qt::white : Qt::black ) );
    painter.drawText( pixmap.rect(), Qt::AlignCenter, unicode );

    return QIcon( pixmap );
}

//=============================================================================
// MainWindow Constructor & Destructor
//=============================================================================

void changeAccentPalette( QWidget* w, QColor c )
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 6, 0 )
    auto p = w->palette();
    p.setColor( QPalette::Accent, c );
    w->setPalette( p );
#endif
}

MainWindow::MainWindow( QWidget* parent )
    : QMainWindow( parent )
    , ui( new Ui::MainWindow )
    , m_menuBar( nullptr )
    , m_toolBar( nullptr )
    ,
#ifdef GALLERY_ENABLE_FRAMELESS
    m_windowFrame( nullptr )
    ,
#endif
    m_tabShowcaseWidget( nullptr )
    , m_searchAction( nullptr )
    , m_tabBarWidgetBg( nullptr )
    , m_widgetBgMode( WidgetBgMode::None )
    , m_galleryTour( nullptr )
{
    setObjectName( QStringLiteral( "MainWindow" ) );
#ifdef GALLERY_ENABLE_FRAMELESS
    setAttribute( Qt::WA_DontCreateNativeAncestors );
#endif

    ui->setupUi( this );

    ExInfoBarHost::setDefaultTarget( this );

    setupSettingsPage();

    m_menuBar = new QMenuBar( this );
    m_menuBar->setObjectName( QStringLiteral( "win-menu-bar" ) );

#ifdef GALLERY_ENABLE_FRAMELESS
    m_windowFrame = new FluentWindowFrame( this, this );
    m_windowFrame->installChromeHeader( m_menuBar, true );
    setupTitleBarChrome();
#elif defined( Q_OS_ANDROID )
    m_menuBar->hide();
#else
    setMenuBar( m_menuBar );
#endif

    setWindowIcon( QIcon( ":/appicon.ico" ) );

    setWindowTitle( tr( "FluentUI Gallery - QStyle" ) );

    if ( QStatusBar* bar = statusBar() )
    {
        bar->setAttribute( Qt::WA_TranslucentBackground, true );
        bar->setAttribute( Qt::WA_StyledBackground, false );
        bar->setAutoFillBackground( false );

        auto* buildInfoLabel = new QLabel(
            QStringLiteral( "%1 | %2 | Qt %3" ).arg( buildConfigurationName(), targetArchitectureName(), QStringLiteral( QT_VERSION_STR ) ),
            bar );
        buildInfoLabel->setObjectName( QStringLiteral( "statusBuildInfoLabel" ) );
        buildInfoLabel->setContentsMargins( 8, 0, 8, 0 );
        buildInfoLabel->setAutoFillBackground( false );
        bar->addPermanentWidget( buildInfoLabel );
    }

    // Initialize widgets with fluent border style
    initializeFluentBorderWidgets();

    // Initialize main components
    initializeComponents();

    // Setup combo box
    setupComboBox();

    // Load changelog
    loadChangelog();

    // Update icons
    updateActionIcons();

#ifdef GALLERY_ENABLE_I18N
    syncLanguageRadios();
#else
    if ( QWidget* languageCard = ui->pageSetting->findChild<QWidget*>( QStringLiteral( "settingsLanguageCard" ) ) )
    {
        languageCard->hide();
    }
#endif

#if defined( __MINGW32__ ) || defined( Q_OS_LINUX )
    // Hook context menus for MinGW
    for ( QWidget* widget : findChildren<QWidget*>() )
    {
        hookContextMenu( widget );
    }
#endif
}

MainWindow::~MainWindow()
{ delete ui; }

//=============================================================================
// Event Handlers
//=============================================================================

void MainWindow::paintEvent( QPaintEvent* event )
{
    if ( m_widgetBgMode == WidgetBgMode::None )
    {
        QMainWindow::paintEvent( event );
        return;
    }

    if ( widgetBgModeUsesBackdrop( m_widgetBgMode ) )
    {
        return;
    }

    if ( m_bgLight.isNull() || m_bgDark.isNull() )
    {
        return;
    }

    QPainter painter( this );
    const bool isDark = qApp->property( "_q_colorscheme" ).toInt() == 1;
    painter.drawPixmap( rect(), isDark ? m_bgDark : m_bgLight );
}

void MainWindow::changeEvent( QEvent* event )
{
    QMainWindow::changeEvent( event );
    if ( !event || m_changelogRefreshPending || m_changelogContent.isEmpty() )
    {
        return;
    }

    const QEvent::Type t = event->type();
    if ( t == QEvent::StyleChange || t == QEvent::PaletteChange || t == QEvent::ApplicationPaletteChange )
    {
        m_changelogRefreshPending = true;
        QTimer::singleShot( 0,
                            this,
                            [ this ]()
                            {
                                m_changelogRefreshPending = false;
                                refreshChangelogView( true );
                            } );
    }
}

//=============================================================================
// Initialization Functions
//=============================================================================

void MainWindow::initializeFluentBorderWidgets()
{
    QList<QWidget*> fluentWidgets;
    fluentWidgets << ui->widget << ui->widget_2 << ui->widget_3 << ui->widget_4 << ui->widget_5 << ui->widget_6 << ui->widget_7
                  << ui->widget_8 << ui->widget_9 << ui->widget_10 << ui->widget_12 << ui->widget_13 << ui->widget_14;

    for ( QWidget* widget : std::as_const( fluentWidgets ) )
    {
        widget->setAttribute( Qt::WA_StyledBackground );
        widget->setProperty( "isCard", true );
    }
}

void MainWindow::setupSettingsPage()
{
    struct SettingsSection
    {
        QLabel* label;
        QWidget* content;
        QLayout* nestedLayout;
        QList<QWidget*> rows;
    };

    const SettingsSection sections[] = {
        { ui->label_20,        ui->widgetColorSheme,  nullptr,              { ui->rBLightTheme, ui->rBDarkTheme }                  },
        { ui->labelUiLanguage, ui->widgetUiLanguage,  nullptr,              { ui->rBLangZh_CN, ui->rBLangEn_US, ui->rBLangSystem } },
        { ui->label_21,
         ui->widgetWidgetMode,
         ui->verticalLayout_2,
         { ui->rBWidgtModeNormal, ui->rBWidgetModePixmap, ui->rBWidgetModeDwmBlur }                                                },
        { ui->label_22,        ui->widgetNavMode,     ui->verticalLayout_3, { ui->rBOnlyIcon, ui->rBIconAndText }                  },
        // 强调色内部是动态创建的按钮网格，仍作为一个完整 Content。
        { ui->label_19,        ui->widgetAccentColor, ui->verticalLayout,   {}                                                     }
    };

    // 从 Designer 布局中取出原有控件。RadioButton 继续作为设置状态和
    // 已有槽函数的桥接层，但不再直接显示在设置页中。
    for ( const SettingsSection& section : sections )
    {
        if ( section.nestedLayout )
        {
            section.nestedLayout->removeWidget( section.label );
            section.nestedLayout->removeWidget( section.content );
            ui->gridLayout_29->removeItem( section.nestedLayout );
            delete section.nestedLayout;
        }
        else
        {
            ui->gridLayout_29->removeWidget( section.label );
            ui->gridLayout_29->removeWidget( section.content );
        }
        section.label->hide();
        section.content->setProperty( "isCard", QVariant() );
        section.content->setAttribute( Qt::WA_StyledBackground, false );
        if ( !section.rows.isEmpty() )
        {
            section.content->hide();
        }
        else if ( section.content->layout() )
        {
            section.content->layout()->setContentsMargins( 0, 0, 0, 0 );
        }
    }

    ui->gridLayout_29->removeItem( ui->verticalSpacer );
    delete ui->verticalSpacer;
    ui->gridLayout_29->setContentsMargins( 48, 32, 48, 40 );
    ui->gridLayout_29->setHorizontalSpacing( 0 );
    ui->gridLayout_29->setVerticalSpacing( 8 );

    ui->scrollArea->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    ui->scrollAreaWidgetContents->setAutoFillBackground( false );

    auto makeTextBlock = [ this ]( const QString& title, const QString& description, QWidget* parent ) -> QWidget*
    {
        auto* textWidget = new QWidget( parent );
        textWidget->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Preferred );
        auto* textLayout = new QVBoxLayout( textWidget );
        textLayout->setContentsMargins( 0, 0, 0, 0 );
        textLayout->setSpacing( 1 );

        auto* titleLabel = new QLabel( title, textWidget );
        titleLabel->setObjectName( QStringLiteral( "settingsCardTitle" ) );
        QFont titleFont = titleLabel->font();
        titleFont.setPixelSize( 15 );
        titleLabel->setFont( titleFont );
        textLayout->addWidget( titleLabel );

        if ( !description.isEmpty() )
        {
            auto* descriptionLabel = new QLabel( description, textWidget );
            descriptionLabel->setObjectName( QStringLiteral( "settingsCardDescription" ) );
            QPalette descriptionPalette = descriptionLabel->palette();
            descriptionPalette.setColor( QPalette::WindowText, descriptionPalette.color( QPalette::Mid ) );
            descriptionLabel->setPalette( descriptionPalette );
            descriptionLabel->setWordWrap( true );
            textLayout->addWidget( descriptionLabel );
        }
        return textWidget;
    };

    auto makeIconLabel = []( int icon, QWidget* parent ) -> QLabel*
    {
        auto* iconLabel = new QLabel( parent );
        QFont iconFont( QString::fromLatin1( SegoeIcon::SegoeFontName ) );
        iconFont.setPixelSize( 22 );
        iconLabel->setFont( iconFont );
        iconLabel->setText( QString( QChar( static_cast<ushort>( icon ) ) ) );
        iconLabel->setObjectName( QStringLiteral( "settingsCardIcon" ) );
        iconLabel->setAlignment( Qt::AlignCenter );
        iconLabel->setFixedWidth( 36 );
        return iconLabel;
    };

    auto makeCardContents = [ & ](
                                int icon, const QString& title, const QString& description, QWidget* trailing, QWidget* parent ) -> QWidget*
    {
        auto* contents = new QWidget( parent );
        auto* layout   = new QHBoxLayout( contents );
        layout->setContentsMargins( 18, 12, 18, 12 );
        layout->setSpacing( 14 );
        layout->addWidget( makeIconLabel( icon, contents ) );
        layout->addWidget( makeTextBlock( title, description, contents ), 1 );
        if ( trailing )
        {
            layout->addSpacing( 16 );
            layout->addWidget( trailing, 0, Qt::AlignVCenter );
        }
        return contents;
    };

    auto makeCard =
        [ & ]( const QString& objectName, int icon, const QString& title, const QString& description, QWidget* trailing ) -> QWidget*
    {
        auto* card = makeCardContents( icon, title, description, trailing, ui->scrollAreaWidgetContents );
        card->setObjectName( objectName );
        card->setAttribute( Qt::WA_StyledBackground );
        card->setProperty( "isCard", true );
        card->setMinimumHeight( 72 );
        card->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
        return card;
    };

    auto makeCombo = [ this ]( const QString& objectName, const QStringList& items ) -> ExComboBox*
    {
        auto* combo = new ExComboBox( ui->scrollAreaWidgetContents );
        combo->setObjectName( objectName );
        combo->addItems( items );
        combo->setMinimumWidth( 170 );
        combo->setMinimumHeight( 32 );
        combo->setView( new QListView( combo ) );
        return combo;
    };

    auto bindComboToButtons = [ this ]( QComboBox* combo, const QList<QAbstractButton*>& buttons )
    {
        int initialIndex = 0;
        for ( int index = 0; index < buttons.size(); ++index )
        {
            QAbstractButton* button = buttons.at( index );
            if ( button->isChecked() )
            {
                initialIndex = index;
            }
            connect( button,
                     &QAbstractButton::toggled,
                     combo,
                     [ combo, index ]( bool checked )
                     {
                         if ( checked && combo->currentIndex() != index )
                         {
                             const QSignalBlocker blocker( combo );
                             combo->setCurrentIndex( index );
                         }
                     } );
        }
        combo->setCurrentIndex( initialIndex );
        connect( combo,
                 QOverload<int>::of( &QComboBox::currentIndexChanged ),
                 this,
                 [ buttons ]( int index )
                 {
                     if ( index >= 0 && index < buttons.size() && !buttons.at( index )->isChecked() )
                     {
                         buttons.at( index )->click();
                     }
                 } );
    };

    auto* pageTitle     = new QLabel( tr( "设置" ), ui->scrollAreaWidgetContents );
    QFont pageTitleFont = pageTitle->font();
    pageTitleFont.setPixelSize( 28 );
    pageTitleFont.setBold( true );
    pageTitle->setFont( pageTitleFont );

    auto makeSectionTitle = [ this ]( const QString& text ) -> QLabel*
    {
        auto* label = new QLabel( text, ui->scrollAreaWidgetContents );
        QFont font  = label->font();
        font.setPixelSize( 14 );
        font.setBold( true );
        label->setFont( font );
        return label;
    };

    auto* themeCombo = makeCombo( QStringLiteral( "settingsThemeCombo" ), { tr( "浅色" ), tr( "暗色" ) } );
    bindComboToButtons( themeCombo, { ui->rBLightTheme, ui->rBDarkTheme } );

    auto* languageCombo =
        makeCombo( QStringLiteral( "settingsLanguageCombo" ), { tr( "简体中文" ), QStringLiteral( "English" ), tr( "跟随系统" ) } );
    bindComboToButtons( languageCombo, { ui->rBLangZh_CN, ui->rBLangEn_US, ui->rBLangSystem } );

    auto* backgroundCombo =
        makeCombo( QStringLiteral( "settingsBackgroundCombo" ), { tr( "正常" ), tr( "图片" ), QStringLiteral( "DWM blur" ) } );
    bindComboToButtons( backgroundCombo, { ui->rBWidgtModeNormal, ui->rBWidgetModePixmap, ui->rBWidgetModeDwmBlur } );

    auto* navigationCombo = makeCombo( QStringLiteral( "settingsNavigationCombo" ), { tr( "仅图标" ), tr( "图标和文本" ) } );
    bindComboToButtons( navigationCombo, { ui->rBOnlyIcon, ui->rBIconAndText } );

    auto* appearanceTitle = makeSectionTitle( tr( "外观和行为" ) );
    auto* themeCard       = makeCard( QStringLiteral( "settingsThemeCard" ),
                                      static_cast<int>( SegoeIcon::Color ),
                                      tr( "应用主题" ),
                                      tr( "选择应用显示的主题" ),
                                      themeCombo );
    auto* languageCard    = makeCard( QStringLiteral( "settingsLanguageCard" ),
                                      static_cast<int>( SegoeIcon::Globe ),
                                      tr( "界面语言" ),
                                      tr( "选择应用使用的显示语言" ),
                                      languageCombo );
    auto* backgroundCard  = makeCard( QStringLiteral( "settingsBackgroundCard" ),
                                      static_cast<int>( SegoeIcon::Picture ),
                                      tr( "窗口背景" ),
                                      tr( "选择内容区域的背景效果" ),
                                      backgroundCombo );
    auto* navigationCard  = makeCard( QStringLiteral( "settingsNavigationCard" ),
                                      static_cast<int>( SegoeIcon::TaskView ),
                                      tr( "导航样式" ),
                                      tr( "选择导航栏的显示方式" ),
                                      navigationCombo );

    auto* accentExpander = new ExExpander( ui->scrollAreaWidgetContents );
    accentExpander->setObjectName( QStringLiteral( "settingsAccentExpander" ) );
    auto* accentHeader = makeCardContents(
        static_cast<int>( SegoeIcon::SettingsDisplaySound ), tr( "强调色" ), tr( "选择控件使用的系统强调色" ), nullptr, accentExpander );
    accentHeader->layout()->setContentsMargins( 0, 12, 0, 12 );
    accentExpander->setHeaderWidget( accentHeader );
    accentExpander->addContentWidget( ui->widgetAccentColor );
    accentExpander->setExpanded( false );

#ifdef GALLERY_ENABLE_FRAMELESS
    auto makeSwitch = [ this ]( const QString& objectName, bool checked ) -> QCheckBox*
    {
        auto* sw = new QCheckBox( checked ? tr( "开" ) : tr( "关" ), ui->scrollAreaWidgetContents );
        sw->setObjectName( objectName );
        sw->setProperty( SwitchStyleProperty, true );
        sw->setChecked( checked );
        connect( sw,
                 &QCheckBox::toggled,
                 sw,
                 [ sw ]( bool on )
                 {
                     sw->setText( on ? tr( "开" ) : tr( "关" ) );
                 } );
        return sw;
    };

    auto* titleBarTitle = makeSectionTitle( tr( "标题栏" ) );

    auto* titleBarSearchSwitch = makeSwitch( QStringLiteral( "settingsTitleBarSearchSwitch" ), true );
    connect( titleBarSearchSwitch,
             &QCheckBox::toggled,
             this,
             [ this ]( bool visible )
             {
                 if ( FluentTitleBar* titleBar = m_windowFrame ? m_windowFrame->titleBar() : nullptr )
                 {
                     titleBar->setSearchLineEditVisible( visible );
                 }
             } );
    auto* titleBarSearchCard = makeCard( QStringLiteral( "settingsTitleBarSearchCard" ),
                                         static_cast<int>( SegoeIcon::Search ),
                                         tr( "搜索框" ),
                                         tr( "在窗口标题栏中显示搜索输入框" ),
                                         titleBarSearchSwitch );

    auto* titleBarAccentSwitch = makeSwitch( QStringLiteral( "settingsTitleBarAccentSwitch" ), true );
    connect( titleBarAccentSwitch,
             &QCheckBox::toggled,
             this,
             [ this ]( bool visible )
             {
                 if ( FluentTitleBar* titleBar = m_windowFrame ? m_windowFrame->titleBar() : nullptr )
                 {
                     titleBar->setAccentButtonsVisible( visible );
                 }
             } );
    auto* titleBarAccentCard = makeCard( QStringLiteral( "settingsTitleBarAccentCard" ),
                                         static_cast<int>( SegoeIcon::Highlight ),
                                         tr( "快捷强调色" ),
                                         tr( "在窗口标题栏中显示三个快捷强调色按钮" ),
                                         titleBarAccentSwitch );
#endif

    auto* aboutTitle  = makeSectionTitle( tr( "关于" ) );
    auto* aboutButton = new QToolButton( ui->scrollAreaWidgetContents );
    aboutButton->setProperty( IconGlyphProperty, QChar( static_cast<ushort>( SegoeIcon::ChevronRight ) ) );
    aboutButton->setIconSize( QSize( 16, 16 ) );
    aboutButton->setToolTip( tr( "查看项目信息" ) );
    aboutButton->setAutoRaise( true );
    aboutButton->setFixedSize( 36, 36 );

    auto* versionLabel      = new QLabel( QStringLiteral( "v0.1" ), ui->scrollAreaWidgetContents );
    QPalette versionPalette = versionLabel->palette();
    versionPalette.setColor( QPalette::WindowText, versionPalette.color( QPalette::Mid ) );
    versionLabel->setPalette( versionPalette );

    auto* aboutTrailing       = new QWidget( ui->scrollAreaWidgetContents );
    auto* aboutTrailingLayout = new QHBoxLayout( aboutTrailing );
    aboutTrailingLayout->setContentsMargins( 0, 0, 0, 0 );
    aboutTrailingLayout->setSpacing( 8 );
    aboutTrailingLayout->addWidget( versionLabel );
    aboutTrailingLayout->addWidget( aboutButton );

    auto* aboutCard = makeCard( QStringLiteral( "settingsAboutCard" ),
                                static_cast<int>( SegoeIcon::AppIconDefault ),
                                QStringLiteral( "FluentUI3 Gallery" ),
                                tr( "FluentUI3 Style 与扩展控件示例程序" ),
                                aboutTrailing );
    if ( auto* aboutIcon = aboutCard->findChild<QLabel*>( QStringLiteral( "settingsCardIcon" ) ) )
    {
        aboutIcon->setText( QString() );
        aboutIcon->setPixmap( QIcon( QStringLiteral( ":/appicon.ico" ) ).pixmap( 24, 24 ) );
    }
    connect( aboutButton,
             &QToolButton::clicked,
             this,
             [ this ]
             {
                 if ( m_winUINavigationView )
                 {
                     m_winUINavigationView->setSelectedPageIndex( 8 );
                 }
                 else
                 {
                     ui->stackedWidget->setCurrentIndex( 8 );
                 }
             } );

    int row = 0;
    ui->gridLayout_29->addWidget( pageTitle, row++, 0 );
    ui->gridLayout_29->setRowMinimumHeight( row++, 22 );
    ui->gridLayout_29->addWidget( appearanceTitle, row++, 0 );
    ui->gridLayout_29->addWidget( themeCard, row++, 0 );
    ui->gridLayout_29->addWidget( languageCard, row++, 0 );
    ui->gridLayout_29->addWidget( backgroundCard, row++, 0 );
    ui->gridLayout_29->addWidget( navigationCard, row++, 0 );
    ui->gridLayout_29->addWidget( accentExpander, row++, 0 );
#ifdef GALLERY_ENABLE_FRAMELESS
    ui->gridLayout_29->setRowMinimumHeight( row++, 28 );
    ui->gridLayout_29->addWidget( titleBarTitle, row++, 0 );
    ui->gridLayout_29->addWidget( titleBarSearchCard, row++, 0 );
    ui->gridLayout_29->addWidget( titleBarAccentCard, row++, 0 );
#endif
    ui->gridLayout_29->setRowMinimumHeight( row++, 28 );
    ui->gridLayout_29->addWidget( aboutTitle, row++, 0 );
    ui->gridLayout_29->addWidget( aboutCard, row++, 0 );
    ui->gridLayout_29->setRowStretch( row, 1 );
}

void MainWindow::initializeComponents()
{
    // Load background images
    m_bgLight = QPixmap( ":/images/bg3.png" );
    m_bgDark  = QPixmap( ":/images/bg2.png" );

    ui->dial_3->setProperty( "dialDrawValue", false );

    // Configure scroll areas
    ui->scrollArea_2->viewport()->setAutoFillBackground( false );
    ui->scrollAreaWidgetContents->setAutoFillBackground( false );
    ui->scrollAreaWidgetContents_4->setAutoFillBackground( false );

    // Configure search line edit
    ui->lineEditSerach->setPlaceholderText( tr( "搜索..." ) );
    ui->lineEditSerach->setClearButtonEnabled( true );
    m_searchAction = ui->lineEditSerach->addAction( createFluentIcon( "\ue721" ), QLineEdit::TrailingPosition );

    setupSegoeIconGalleryPage();
    setupAboutPage();
    setupChangelogTimelinePage();
    setupDialogsPage();
    setupColorPickerPage();
    setupExWidgetsPages();
    setupAudiomaticPlayerPage();
    setupProgressRingPage();
    setupSystemResourcesPage();
    setupHomePage();
    setupGroupBoxes();

    // Configure stacked widget
    ui->stackedWidget->setVerticalMode( true );
    ui->stackedWidget->setAnimation( QEasingCurve::Type::InOutSine );
    ui->stackedWidget->setSpeed( 300 );

    // Initialize sub-components
    rebuildMenuAndToolBar();
    initializeNavigationView();
    if ( ui->gridLayout_5 && ui->frame_3 )
    {
        ui->gridLayout_5->removeWidget( ui->label_16 );
        ui->gridLayout_5->removeWidget( ui->tableWidget );

        auto* headerLayout = new QHBoxLayout();
        headerLayout->setContentsMargins( 0, 0, 0, 0 );
        headerLayout->setSpacing( 12 );
        headerLayout->addWidget( ui->label_16, 0, Qt::AlignVCenter );
        headerLayout->addStretch( 1 );

        m_tableProgressAnimBtn = new QPushButton( tr( "进度动画" ), ui->frame_3 );
        m_tableProgressAnimBtn->setIconSize( QSize( 12, 12 ) );
        m_tableProgressAnimBtn->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Play ) );
        m_tableProgressAnimBtn->setVisible( false );
        headerLayout->addWidget( m_tableProgressAnimBtn, 0, Qt::AlignVCenter );

        m_tableTabBar = new QTabBar( ui->frame_3 );
        m_tableTabBar->setProperty( TabBarStyleProperty, Segmented_WinUI3 );
        m_tableTabBar->setAttribute( Qt::WA_StyledBackground, true );
        m_tableTabBar->setAutoFillBackground( false );
        m_tableTabBar->setDrawBase( false );
        m_tableTabBar->setExpanding( false );
        m_tableTabBar->setSizePolicy( QSizePolicy::Maximum, QSizePolicy::Fixed );
        m_tableTabBar->addTab( tr( "已安装软件" ) );
        m_tableTabBar->addTab( tr( "内嵌基础控件" ) );
        headerLayout->addWidget( m_tableTabBar, 0, Qt::AlignRight | Qt::AlignVCenter );
        ui->gridLayout_5->addLayout( headerLayout, 0, 0 );

        m_tableStack = new QStackedWidget( ui->frame_3 );
        m_tableStack->setAutoFillBackground( false );
        m_tableStack->setAttribute( Qt::WA_StyledBackground, false );
        m_embeddedWidgetsTable = new QTableWidget( m_tableStack );
        m_tableStack->addWidget( ui->tableWidget );
        m_tableStack->addWidget( m_embeddedWidgetsTable );
        ui->gridLayout_5->addWidget( m_tableStack, 1, 0 );
    }

    m_embeddedWidgetsTable->setShowGrid(false);
    ui->tableWidget->setShowGrid(false);
    m_installedSoftwareTable = new PageInstalledSoftware( ui->tableWidget, this );
    m_embeddedWidgetsTablePage =
        m_embeddedWidgetsTable ? new PageTableWidgets( m_embeddedWidgetsTable, this ) : nullptr;
    if ( m_tableProgressAnimBtn && m_embeddedWidgetsTablePage )
    {
        connect( m_tableProgressAnimBtn,
                 &QPushButton::clicked,
                 m_embeddedWidgetsTablePage,
                 &PageTableWidgets::toggleProgressAnimation );
        connect( m_embeddedWidgetsTablePage,
                 &PageTableWidgets::progressAnimationRunningChanged,
                 this,
                 [ this ]( bool running ) {
                     if ( !m_tableProgressAnimBtn )
                     {
                         return;
                     }
                     m_tableProgressAnimBtn->setText( running ? tr( "停止动画" ) : tr( "进度动画" ) );
                     m_tableProgressAnimBtn->setProperty(
                         IconGlyphProperty, ExFontIcon::iconChar( running ? SegoeIcon::Stop : SegoeIcon::Play ) );
                     m_tableProgressAnimBtn->setProperty( ButtonAccentStyleProperty, running );
                     m_tableProgressAnimBtn->update();
                 } );
    }
    // 延迟加载表格内容：在用户首次切换到对应标签页或启动空闲后预热，避免阻塞程序冷启动
    connect( ui->stackedWidget, &QStackedWidget::currentChanged, this, [ this ]( int index ) {
        if ( index == 1 )
        {
            if ( m_installedSoftwareTable )
            {
                m_installedSoftwareTable->ensureInitialized();
            }
            if ( m_tableTabBar && m_tableTabBar->currentIndex() == 1 && m_embeddedWidgetsTablePage )
            {
                m_embeddedWidgetsTablePage->ensureInitialized();
            }
        }
        else if ( m_embeddedWidgetsTablePage && m_embeddedWidgetsTablePage->isProgressAnimationRunning() )
        {
            m_embeddedWidgetsTablePage->stopProgressAnimation( true );
        }
    } );
    if ( m_tableTabBar )
    {
        connect( m_tableTabBar, &QTabBar::currentChanged, this, [ this ]( int tabIndex ) {
            if ( m_tableStack )
            {
                m_tableStack->setCurrentIndex( tabIndex );
            }
            if ( m_tableProgressAnimBtn )
            {
                m_tableProgressAnimBtn->setVisible( tabIndex == 1 );
            }
            if ( tabIndex == 1 && m_embeddedWidgetsTablePage )
            {
                m_embeddedWidgetsTablePage->ensureInitialized();
            }
            else if ( tabIndex != 1 && m_embeddedWidgetsTablePage )
            {
                m_embeddedWidgetsTablePage->stopProgressAnimation( true );
            }
        } );
    }
    QTimer::singleShot( 1200, this, [ this ]() {
        if ( m_installedSoftwareTable )
        {
            m_installedSoftwareTable->ensureInitialized();
        }
    } );

    // Configure background properties
    ui->centralwidget->setAttribute( Qt::WA_TranslucentBackground, true );
    ui->centralwidget->setAttribute( Qt::WA_StyledBackground, true );
    m_menuBar->setAttribute( Qt::WA_TranslucentBackground, true );
    m_menuBar->setAttribute( Qt::WA_StyledBackground, false );
    m_menuBar->setAutoFillBackground( false );
    m_toolBar->setAttribute( Qt::WA_TranslucentBackground, true );
    m_toolBar->setAttribute( Qt::WA_StyledBackground, false );
    m_toolBar->setAutoFillBackground( false );

    // Configure control properties
    ui->progressBar->setProperty( ProgressBarStyleProperty, ProgressBarThick );
    ui->spinBox->setProperty( "spinBoxButtonLayout", ArrowsHorizontalRight );
    ui->checkBox_5->setText( tr( "Off" ) );
    ui->treeWidget->setProperty( "ItemHeight", 32 );
    ui->treeWidget->setIndentation( 20 );

    // 修改部分控件的Accent色
    changeAccentPalette( ui->checkBox_2, QColor( "#4CAF50" ) );
    changeAccentPalette( ui->checkBox_3, QColor( "#FFC107" ) );
    changeAccentPalette( ui->checkBox_4, "#FF8F00" );

    changeAccentPalette( ui->radioButton, QColor( "#FFC107" ) );
    changeAccentPalette( ui->radioButton_2, "#FF8F00" );

    // Setup tabs
    setupTabs();

    // Setup buttons and icons
    setupButtonsAndIcons();

    // Setup accent color widget
    setupAccentColorWidget();

    // Setup MDI area
    setupMdiArea();

    // Set initial page (默认停留在 WinUI 3 Gallery 首页)
    const int initialPageIndex = m_homePage ? ui->stackedWidget->indexOf( m_homePage ) : 0;
    ui->stackedWidget->QStackedWidget::setCurrentIndex( initialPageIndex >= 0 ? initialPageIndex : 0 );
    if ( m_winUINavigationView && initialPageIndex >= 0 )
    {
        m_winUINavigationView->setSelectedPageIndex( initialPageIndex );
    }

    // Setup tour guide & schedule initial startup guide
    setupGalleryTour();
    QTimer::singleShot( 800, this, [ this ]() { startGalleryTour(); } );
}

void MainWindow::setupComboBox()
{
    ui->comboBox->setSizePolicy( QSizePolicy::Minimum, QSizePolicy::Fixed );
    ui->comboBox->setSizeAdjustPolicy( QComboBox::AdjustToContents );

    QStyleOptionComboBox option;
    option.editable = false;
    if ( style()->styleHint( QStyle::SH_ComboBox_Popup, &option, ui->comboBox ) > 0 )
    {
        ui->comboBox->setView( new QListView() );
    }

#if QT_VERSION < QT_VERSION_CHECK( 6, 0, 0 )
    ui->comboBox->setView( new QListView() );
#endif
}

//=============================================================================
// Menu & Toolbar Functions
//=============================================================================

void MainWindow::buildMainMenus()
{
    QMenuBar* menuBar = m_menuBar;
    // File Menu
    QMenu* fileMenu        = menuBar->addMenu( tr( "文件" ) );
    QAction* newFileAction = fileMenu->addAction( createFluentIcon( "\ue8a5" ), tr( "新建文件" ) );
    newFileAction->setShortcut( QKeySequence( "Ctrl+N" ) );
    g_actionIconMap[ newFileAction ] = "\ue8a5";

    QAction* newProjectAction           = fileMenu->addAction( createFluentIcon( "\ue8b5" ), tr( "新建项目" ) );
    g_actionIconMap[ newProjectAction ] = "\ue8b5";

    QMenu* recentMenu           = fileMenu->addMenu( createFluentIcon( "\ue8c3" ), tr( "最近打开" ) );
    g_menuIconMap[ recentMenu ] = "\ue8c3";
    recentMenu->addAction( "project1" );
    recentMenu->addAction( "project2" );
    recentMenu->addAction( "example.cpp" );

    QAction* openFileAction = fileMenu->addAction( createFluentIcon( "\ue8a5" ), tr( "打开文件" ) );
    openFileAction->setShortcut( QKeySequence( "Ctrl+O" ) );
    g_actionIconMap[ openFileAction ] = "\ue8a5";

    QAction* openProjectAction           = fileMenu->addAction( createFluentIcon( "\ue8b5" ), tr( "打开项目" ) );
    g_actionIconMap[ openProjectAction ] = "\ue8b5";

    fileMenu->addSeparator();

    QAction* saveAction = fileMenu->addAction( createFluentIcon( "\ue74e" ), tr( "保存" ) );
    saveAction->setShortcut( QKeySequence( "Ctrl+S" ) );
    g_actionIconMap[ saveAction ] = "\ue74e";

    QAction* saveAsAction = fileMenu->addAction( createFluentIcon( "\ue74e" ), tr( "另存为" ) );
    saveAsAction->setShortcut( QKeySequence( "Ctrl+Shift+S" ) );
    g_actionIconMap[ saveAsAction ] = "\ue74e";

    fileMenu->addSeparator();

    QAction* closeFileAction           = fileMenu->addAction( createFluentIcon( "\ue8bb" ), tr( "关闭文件" ) );
    g_actionIconMap[ closeFileAction ] = "\ue8bb";

    QAction* exitAction = fileMenu->addAction( createFluentIcon( "\ue8bb" ), tr( "退出" ) );
    exitAction->setShortcut( QKeySequence( "Ctrl+Q" ) );
    g_actionIconMap[ exitAction ] = "\ue8bb";

    // Edit Menu
    QMenu* editMenu     = menuBar->addMenu( tr( "编辑" ) );
    QAction* undoAction = editMenu->addAction( createFluentIcon( "\ue7a7" ), tr( "撤销" ) );
    undoAction->setShortcut( QKeySequence( "Ctrl+Z" ) );
    g_actionIconMap[ undoAction ] = "\ue7a7";

    QAction* redoAction = editMenu->addAction( createFluentIcon( "\ue7a6" ), tr( "重做" ) );
    redoAction->setShortcut( QKeySequence( "Ctrl+Y" ) );
    g_actionIconMap[ redoAction ] = "\ue7a6";

    editMenu->addSeparator();

    QAction* cutAction = editMenu->addAction( createFluentIcon( "\ue8c6" ), tr( "剪切" ) );
    cutAction->setShortcut( QKeySequence( "Ctrl+X" ) );
    g_actionIconMap[ cutAction ] = "\ue8c6";

    QAction* copyAction = editMenu->addAction( createFluentIcon( "\ue8c8" ), tr( "复制" ) );
    copyAction->setShortcut( QKeySequence( "Ctrl+C" ) );
    g_actionIconMap[ copyAction ] = "\ue8c8";

    QAction* pasteAction = editMenu->addAction( createFluentIcon( "\ue8c7" ), tr( "粘贴" ) );
    pasteAction->setShortcut( QKeySequence( "Ctrl+V" ) );
    g_actionIconMap[ pasteAction ] = "\ue8c7";

    editMenu->addSeparator();

    QAction* findAction = editMenu->addAction( createFluentIcon( "\ue721" ), tr( "查找" ) );
    findAction->setShortcut( QKeySequence( "Ctrl+F" ) );
    g_actionIconMap[ findAction ] = "\ue721";

    QAction* replaceAction = editMenu->addAction( createFluentIcon( "\ue8ac" ), tr( "替换" ) );
    replaceAction->setShortcut( QKeySequence( "Ctrl+H" ) );
    g_actionIconMap[ replaceAction ] = "\ue8ac";

    QMenu* advancedMenu           = editMenu->addMenu( createFluentIcon( "\ue713" ), tr( "高级" ) );
    g_menuIconMap[ advancedMenu ] = "\ue713";
    QAction* autoFormatAction     = advancedMenu->addAction( createFluentIcon( "\ue930" ), tr( "自动格式化" ) );
    autoFormatAction->setCheckable( true );
    g_actionIconMap[ autoFormatAction ] = "\ue930";

    QAction* sortLinesAction           = advancedMenu->addAction( createFluentIcon( "\ue930" ), tr( "排序行" ) );
    g_actionIconMap[ sortLinesAction ] = "\ue930";

    QAction* deleteEmptyLinesAction           = advancedMenu->addAction( createFluentIcon( "\ue8bb" ), tr( "删除空行" ) );
    g_actionIconMap[ deleteEmptyLinesAction ] = "\ue8bb";

    // View Menu
    QMenu* viewMenu            = menuBar->addMenu( tr( "视图" ) );
    QAction* showToolbarAction = viewMenu->addAction( createFluentIcon( "\ue728" ), tr( "显示工具栏" ) );
    showToolbarAction->setCheckable( true );
    showToolbarAction->setChecked( true );
    g_actionIconMap[ showToolbarAction ] = "\ue728";

    QAction* showStatusBarAction = viewMenu->addAction( createFluentIcon( "\ue9d9" ), tr( "显示状态栏" ) );
    showStatusBarAction->setCheckable( true );
    showStatusBarAction->setChecked( !statusBar() || statusBar()->isVisible() );
    connect( showStatusBarAction,
             &QAction::toggled,
             this,
             [ this ]( bool visible )
             {
                 if ( QStatusBar* bar = statusBar() )
                 {
                     bar->setVisible( visible );
                 }
             } );
    g_actionIconMap[ showStatusBarAction ] = "\ue9d9";

    viewMenu->addSeparator();

    QAction* showSidebarAction = viewMenu->addAction( createFluentIcon( "\ue728" ), tr( "显示侧边栏" ) );
    showSidebarAction->setCheckable( true );
    showSidebarAction->setChecked( true );
    g_actionIconMap[ showSidebarAction ] = "\ue728";

    QAction* showOutputAction = viewMenu->addAction( createFluentIcon( "\ue7e8" ), tr( "显示输出窗口" ) );
    showOutputAction->setCheckable( true );
    g_actionIconMap[ showOutputAction ] = "\ue7e8";

    QMenu* zoomMenu           = viewMenu->addMenu( createFluentIcon( "\ue71e" ), tr( "缩放" ) );
    g_menuIconMap[ zoomMenu ] = "\ue71e";
    zoomMenu->addAction( tr( "放大" ) );
    zoomMenu->addAction( tr( "缩小" ) );
    zoomMenu->addAction( tr( "恢复默认" ) );

    // Build Menu
    QMenu* buildMenu            = menuBar->addMenu( tr( "构建" ) );
    QAction* buildProjectAction = buildMenu->addAction( createFluentIcon( "\ue7b8" ), tr( "构建项目" ) );
    buildProjectAction->setShortcut( QKeySequence( "Ctrl+B" ) );
    g_actionIconMap[ buildProjectAction ] = "\ue7b8";

    QAction* rebuildAction           = buildMenu->addAction( createFluentIcon( "\ue7b8" ), tr( "重新构建" ) );
    g_actionIconMap[ rebuildAction ] = "\ue7b8";

    buildMenu->addSeparator();

    QAction* runAction           = buildMenu->addAction( createFluentIcon( "\ue768" ), tr( "运行" ) );
    g_actionIconMap[ runAction ] = "\ue768";

    QAction* debugAction           = buildMenu->addAction( createFluentIcon( "\ue7a6" ), tr( "调试" ) );
    g_actionIconMap[ debugAction ] = "\ue7a6";

    QMenu* buildTargetMenu           = buildMenu->addMenu( createFluentIcon( "\ue8b5" ), tr( "构建目标" ) );
    g_menuIconMap[ buildTargetMenu ] = "\ue8b5";
    buildTargetMenu->addAction( "Debug" );
    buildTargetMenu->addAction( "Release" );

    // Help Menu
    QMenu* helpMenu               = menuBar->addMenu( tr( "帮助" ) );
    QAction* tourAction           = helpMenu->addAction( createFluentIcon( "\ue897" ), tr( "功能导览" ) );
    g_actionIconMap[ tourAction ] = "\ue897";
    connect( tourAction, &QAction::triggered, this, &MainWindow::startGalleryTour );

    helpMenu->addSeparator();

    QAction* docsAction           = helpMenu->addAction( createFluentIcon( "\ue8a5" ), tr( "文档" ) );
    g_actionIconMap[ docsAction ] = "\ue8a5";

    QAction* apiAction           = helpMenu->addAction( createFluentIcon( "\ue8a5" ), tr( "API参考" ) );
    g_actionIconMap[ apiAction ] = "\ue8a5";

    helpMenu->addSeparator();

    QAction* updateAction           = helpMenu->addAction( createFluentIcon( "\ue7b8" ), tr( "检查更新" ) );
    g_actionIconMap[ updateAction ] = "\ue7b8";

    helpMenu->addSeparator();

    QAction* aboutAction           = helpMenu->addAction( createFluentIcon( "\ue946" ), tr( "关于" ) );
    g_actionIconMap[ aboutAction ] = "\ue946";
}

void MainWindow::rebuildMenuAndToolBar()
{
    if ( m_galleryTour && m_galleryTour->isRunning() )
    {
        m_galleryTour->exit();
    }

    // Clear icon maps
    g_actionIconMap.clear();
    g_menuIconMap.clear();
    m_menuBar->clear();
    if ( m_toolBar )
    {
        // Toolbar controls may be reparented to the main window; disconnect before teardown so
        // destructors cannot emit signals that run lambdas using member pointers we are about to clear.
        if ( themeComboBox )
        {
            QObject::disconnect( themeComboBox, nullptr, this, nullptr );
        }
        if ( m_colorSchemeCombo )
        {
            QObject::disconnect( m_colorSchemeCombo, nullptr, this, nullptr );
        }
        if ( m_styleComboBox )
        {
            QObject::disconnect( m_styleComboBox, nullptr, this, nullptr );
        }
        if ( m_tabBarWidgetBg )
        {
            QObject::disconnect( m_tabBarWidgetBg, nullptr, this, nullptr );
        }

        themeComboBox            = nullptr;
        m_colorSchemeCombo       = nullptr;
        m_styleComboBox          = nullptr;
        m_tabBarWidgetBg         = nullptr;

        delete m_toolBar;
        m_toolBar = nullptr;
    }

    // Initialize menu
    buildMainMenus();
    if ( m_menuBar )
    {
        m_menuBar->updateGeometry();
    }

    // Initialize toolbar
    m_toolBar = addToolBar( tr( "工具栏" ) );

    // Add file actions
    addToolBarAction( m_toolBar, "\ue8a5", tr( "新建" ), QKeySequence( "Ctrl+N" ) );
    addToolBarAction( m_toolBar, "\ue8a5", tr( "打开" ), QKeySequence( "Ctrl+O" ) );
    addToolBarAction( m_toolBar, "\ue74e", tr( "保存" ), QKeySequence( "Ctrl+S" ) );

    m_toolBar->addSeparator();

    // Add edit actions
    addToolBarAction( m_toolBar, "\ue7a7", tr( "撤销" ), QKeySequence( "Ctrl+Z" ) );
    addToolBarAction( m_toolBar, "\ue7a6", tr( "重做" ), QKeySequence( "Ctrl+Y" ) );

    m_toolBar->addSeparator();

    addToolBarAction( m_toolBar, "\ue8c6", tr( "剪切" ), QKeySequence( "Ctrl+X" ) );
    addToolBarAction( m_toolBar, "\ue8c8", tr( "复制" ), QKeySequence( "Ctrl+C" ) );
    addToolBarAction( m_toolBar, "\ue8c7", tr( "粘贴" ), QKeySequence( "Ctrl+V" ) );

    m_toolBar->addSeparator();

    // Add build actions
    addToolBarAction( m_toolBar, "\ue7b8", tr( "构建" ), QKeySequence( "Ctrl+B" ) );
    addToolBarAction( m_toolBar, "\ue7b8", tr( "重新构建" ), QKeySequence() );
    addToolBarAction( m_toolBar, "\ue768", tr( "运行" ), QKeySequence() );

    m_toolBar->addSeparator();

    // Add toolbar controls
    setupToolBarControls( m_toolBar );

    m_toolBar->setAttribute( Qt::WA_TranslucentBackground, true );
    m_toolBar->setAttribute( Qt::WA_StyledBackground, false );
    m_toolBar->setAutoFillBackground( false );
}

QAction* MainWindow::addToolBarAction( QToolBar* toolBar, const QString& iconCode, const QString& text, const QKeySequence& shortcut )
{
    const QString label = text.isEmpty() ? QString() : tr( text.toUtf8().constData() );
    QAction* action     = toolBar->addAction( createFluentIcon( iconCode ), label );
    if ( !shortcut.isEmpty() )
    {
        action->setShortcut( shortcut );
    }
    g_actionIconMap[ action ] = iconCode;
    return action;
}

void MainWindow::setupToolBarControls( QToolBar* toolBar )
{
    // Disable widget checkbox
    QCheckBox* disableCheckBox = new QCheckBox( tr( "禁用" ), toolBar );
    disableCheckBox->setProperty( "isSwitchButton", true );
    connect( disableCheckBox, &QCheckBox::clicked, this, [ this ]( bool checked ) { centralWidget()->setEnabled( !checked ); } );
    toolBar->addWidget( disableCheckBox );
    toolBar->addSeparator();

    // Theme selector
    setupThemeSelector( toolBar );
    toolBar->addSeparator();

    // Color scheme selector
    setupColorSchemeSelector( toolBar );
    toolBar->addSeparator();

    // Style selector
    setupStyleSelector( toolBar );
    toolBar->addSeparator();

    // Widget background mode selector
    setupWidgetBackgroundSelector( toolBar );

    toolBar->addSeparator();

    // Tour guide action
    QAction* tourAction = addToolBarAction( toolBar, "\ue897", tr( "导览" ), QKeySequence() );
    if ( tourAction )
    {
        tourAction->setToolTip( tr( "界面功能导览向导" ) );
        connect( tourAction, &QAction::triggered, this, &MainWindow::startGalleryTour );
    }
}

void MainWindow::setupTitleBarChrome()
{
#ifdef GALLERY_ENABLE_FRAMELESS
    FluentTitleBar* titleBar = m_windowFrame ? m_windowFrame->titleBar() : nullptr;
    if ( !titleBar )
    {
        return;
    }

    const bool isDark = qApp->property( "_q_colorscheme" ).toInt() == 1;
    titleBar->setThemeDark( isDark );

    connect( titleBar->themeButton(),
             &QToolButton::clicked,
             this,
             [ this ]()
             {
                 const int current = qApp->property( "_q_colorscheme" ).toInt();
                 applyThemeIndex( current == 1 ? 0 : 1 );
             } );

    connect( titleBar->pinButton(),
             &QToolButton::toggled,
             this,
             [ this, titleBar ]( bool checked )
             {
                 // setWindowFlag(Qt::WindowStaysOnTopHint, checked);
                 setTopMost( this, checked );
                 titleBar->setPinned( checked );
             } );

    connect( titleBar, &FluentTitleBar::accentColorChanged, this, []( const QColor& color ) { applyAccentColor( color ); } );
#endif
}

void MainWindow::setupGalleryTour()
{
    if ( !m_galleryTour )
    {
        m_galleryTour = new ExTour( this );
    }
}

void MainWindow::startGalleryTour()
{
    setupGalleryTour();

    QList<ExTourStep> steps;

    // 1. 标题栏的切换主题按钮
    QWidget* themeTarget = nullptr;
#ifdef GALLERY_ENABLE_FRAMELESS
    if ( m_windowFrame && m_windowFrame->titleBar() )
    {
        themeTarget = m_windowFrame->titleBar()->themeButton();
    }
#endif
    if ( !themeTarget && themeComboBox )
    {
        themeTarget = themeComboBox;
    }

    if ( themeTarget && themeTarget->isVisible() )
    {
        ExTourStep step;
        step.target      = themeTarget;
        step.title       = tr( "切换主题模式" );
        step.description = tr( "点击此处可以在浅色与深色主题之间快速切换，实时预览沉浸式 Fluent 视觉设计风格。" );
        step.placement   = ExTourStep::Bottom;
        steps.append( step );
    }

    // 2. 工具栏的窗口背景选择器
    if ( m_tabBarWidgetBg && m_tabBarWidgetBg->isVisible() )
    {
        ExTourStep step;
        step.target      = m_tabBarWidgetBg;
        step.title       = tr( "窗口材质背景" );
        step.description = tr( "支持切换窗口背景效果：经典无背景、亚克力背景图片，以及 Windows 11 原生 DWM 亚克力与云母模糊材质。" );
        step.placement   = ExTourStep::Bottom;
        steps.append( step );
    }

    // 3. 左侧导航栏内置的展开/折叠汉堡按钮
    QWidget* navTarget = m_winUINavigationView ? m_winUINavigationView->paneToggleButton() : nullptr;
    if ( navTarget && navTarget->isVisible() )
    {
        ExTourStep step;
        step.target      = navTarget;
        step.title       = tr( "展开/折叠导航栏" );
        step.description = tr( "点击汉堡菜单按钮，可以在“紧凑图标模式”与“完整文字展开模式”之间自由切换侧边导航栏。" );
        step.placement   = ExTourStep::Right;
        steps.append( step );
    }

    if ( steps.isEmpty() )
    {
        return;
    }

    m_galleryTour->setSteps( steps );
    m_galleryTour->start( 0 );
}

void MainWindow::applyThemeIndex( int index )
{
    if ( themeComboBox )
    {
        themeComboBox->blockSignals( true );
        themeComboBox->setCurrentIndex( index );
        themeComboBox->blockSignals( false );
    }

    qApp->setProperty( "_q_colorscheme", index );
    refreshFluentStyle();
    updateActionIcons();

    if ( index == 0 )
    {
        ui->rBLightTheme->setChecked( true );
    }
    else
    {
        ui->rBDarkTheme->setChecked( true );
    }

#ifdef GALLERY_ENABLE_FRAMELESS
    if ( FluentTitleBar* titleBar = m_windowFrame ? m_windowFrame->titleBar() : nullptr )
    {
        titleBar->setThemeDark( index == 1 );
    }
#endif
}

void MainWindow::setupThemeSelector( QToolBar* toolBar )
{
    QLabel* themeLabel = new QLabel( tr( "主题：" ), toolBar );
    toolBar->addWidget( themeLabel );

    themeComboBox = new ExComboBox( toolBar );
    themeComboBox->blockSignals( true );
    themeComboBox->addItem( tr( "浅色" ) );
    themeComboBox->addItem( tr( "暗色" ) );
    themeComboBox->blockSignals( false );
    themeComboBox->setView( new QListView() );

    themeComboBox->setCurrentIndex( qApp->property( "_q_colorscheme" ).toInt() == 1 ? 1 : 0 );

    connect(
        themeComboBox, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, [ this ]( int index ) { applyThemeIndex( index ); } );

    if ( themeComboBox->currentIndex() == 1 )
    {
        ui->rBDarkTheme->setChecked( true );
    }
    else
    {
        ui->rBLightTheme->setChecked( true );
    }

    toolBar->addWidget( themeComboBox );
}

void MainWindow::setupColorSchemeSelector( QToolBar* toolBar )
{
    QLabel* colorSchemeLabel = new QLabel( tr( "配色：" ), toolBar );
    toolBar->addWidget( colorSchemeLabel );

    m_colorSchemeCombo = new ExComboBox( toolBar );
    m_colorSchemeCombo->blockSignals( true );
    m_colorSchemeCombo->addItem( QStringLiteral( "Fluent" ) );
    m_colorSchemeCombo->addItem( QStringLiteral( "Teams" ) );
    m_colorSchemeCombo->blockSignals( false );
    m_colorSchemeCombo->setView( new QListView() );

    connect( m_colorSchemeCombo,
             QOverload<int>::of( &QComboBox::currentIndexChanged ),
             this,
             [ this ]( int index )
             {
                 qApp->setProperty( "_q_themestyle", index );
                 refreshFluentStyle();
                 updateActionIcons();
             } );

    toolBar->addWidget( m_colorSchemeCombo );
}

void MainWindow::setupStyleSelector( QToolBar* toolBar )
{
    QLabel* styleLabel = new QLabel( tr( "样式：" ), toolBar );
    toolBar->addWidget( styleLabel );

    m_styleComboBox = new ExComboBox( toolBar );
    m_styleComboBox->addItems( QStyleFactory::keys() );
    m_styleComboBox->setView( new QListView() );

    {
        const QPointer<ExComboBox> comboGuard( m_styleComboBox );
        connect( m_styleComboBox,
                 QOverload<int>::of( &QComboBox::currentIndexChanged ),
                 this,
                 [ this, comboGuard ]( int index )
                 {
                     Q_UNUSED( index );
                     if ( !comboGuard )
                     {
                         return;
                     }
                     qApp->setStyle( comboGuard->currentText() );
                     updateActionIcons();
                 } );
    }

    toolBar->addWidget( m_styleComboBox );
}

void MainWindow::applyWidgetBgMode( WidgetBgMode mode )
{
    m_widgetBgMode = mode;
    qApp->setProperty( "_q_widget_mode", static_cast<int>( mode ) );
    refreshFluentStyle();

#ifdef GALLERY_ENABLE_FRAMELESS
    if ( m_windowFrame )
    {
        if ( widgetBgModeUsesBackdrop( mode ) )
        {
            m_windowFrame->setWindowBackdrop( widgetBgModeBackdropKey( mode ) );
        }
        else
        {
            m_windowFrame->clearWindowBackdrop();
        }
    }
#endif

    update();
}

void MainWindow::setupWidgetBackgroundSelector( QToolBar* toolBar )
{
    QLabel* widgetBgLabel = new QLabel( tr( "窗口背景：" ), toolBar );
    toolBar->addWidget( widgetBgLabel );

    m_tabBarWidgetBg = new QTabBar( toolBar );
    m_tabBarWidgetBg->setProperty( TabBarStyleProperty, Segmented_WinUI3 );
    m_tabBarWidgetBg->addTab( tr( "无" ) );
    m_tabBarWidgetBg->addTab( tr( "图片" ) );
    m_tabBarWidgetBg->addTab( tr( "DWM blur" ) );

    toolBar->addWidget( m_tabBarWidgetBg );

    connect( m_tabBarWidgetBg,
             &QTabBar::currentChanged,
             this,
             [ this ]( int index )
             {
                 applyWidgetBgMode( static_cast<WidgetBgMode>( index ) );

                 if ( index == 0 )
                 {
                     ui->rBWidgtModeNormal->setChecked( true );
                 }
                 else if ( index == 1 )
                 {
                     ui->rBWidgetModePixmap->setChecked( true );
                 }
                 else if ( index == 2 )
                 {
                     ui->rBWidgetModeDwmBlur->setChecked( true );
                 }
             } );
}

//=============================================================================
// Navigation View
//=============================================================================

void MainWindow::initializeNavigationView()
{
    if ( !m_winUINavigationView )
    {
        m_winUINavigationView = new ExWinUINavigationView( this );
        m_winUINavigationView->setObjectName( QStringLiteral( "winUINavigationView" ) );
        m_winUINavigationView->setSizePolicy( QSizePolicy::Minimum, QSizePolicy::Expanding );
        ui->navigationPaneLayout->addWidget( m_winUINavigationView, 0, 0 );

        connect( m_winUINavigationView,
                 &ExWinUINavigationView::navigationExpandedChanged,
                 this,
                 [ this ]( bool expanded )
                 {
                     if ( ui->rBOnlyIcon && ui->rBIconAndText )
                     {
                         ui->rBOnlyIcon->setChecked( !expanded );
                         ui->rBIconAndText->setChecked( expanded );
                     }
                 } );
    }

    m_navView = m_winUINavigationView->mainNavView();

    m_mainNavItems.clear();
    if ( m_homePage )
    {
        const int homePageIndex = ui->stackedWidget->indexOf( m_homePage );
        if ( homePageIndex >= 0 )
        {
            m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "首页" ), homePageIndex, SegoeIcon::Home ) );
        }
    }
    QTreeWidgetItem* basicControlsItem =
        m_winUINavigationView->addNavigationItem( tr( "基础控件" ), 0, QStringLiteral( "\uE73A" ) );
    m_mainNavItems.push_back( basicControlsItem );
    m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "表格控件" ), 1, QStringLiteral( "\uE99A" ) ) );
    m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "列表控件" ), 2, QStringLiteral( "\uE71D" ) ) );
    m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "树形控件" ), 3, QStringLiteral( "\uED28" ) ) );
    m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "导航控件" ), 4, QStringLiteral( "\uE8B0" ) ) );
    addExWidgetsNavigation();
    m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( QStringLiteral( "Mdi" ), 5, QStringLiteral( "\uE9D9" ) ) );
    m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "图标库" ), 7, QStringLiteral( "\uE8FD" ) ) );
    if ( QWidget* dialogsPage = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageDialogs" ) ) )
    {
        const int pageIndex = ui->stackedWidget->indexOf( dialogsPage );
        m_mainNavItems.push_back( m_winUINavigationView->addNavigationItem( tr( "对话框" ), pageIndex, QStringLiteral( "\uE8F2" ) ) );
    }
    addTestNavigationTree();

    if ( QWidget* systemResourcesPage = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageSystemResources" ) ) )
    {
        const int pageIndex = ui->stackedWidget->indexOf( systemResourcesPage );
        m_winUINavigationView->addFooterNavigationItem( tr( "系统监视" ), pageIndex, QStringLiteral( "\uE9D2" ) );
    }
    if ( QWidget* changelogPage = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageChangelogTimeline" ) ) )
    {
        const int pageIndex = ui->stackedWidget->indexOf( changelogPage );
        m_winUINavigationView->addFooterNavigationItem( tr( "更新日志" ), pageIndex, QStringLiteral( "\uE823" ) );
    }
    m_navAboutItem = m_winUINavigationView->addFooterNavigationItem( tr( "关于" ), 8, QStringLiteral( "\uE77B" ) );
    if ( QTreeWidgetItem* settingsItem = m_winUINavigationView->addFooterNavigationItem( tr( "设置" ), 6, QStringLiteral( "\uE713" ) ) )
    {
        m_navSettingsItem = settingsItem;
        settingsItem->setData( 0, Qt::UserRole + 1001, true );
    }

    m_winUINavigationView->setStackedWidget( ui->stackedWidget );

    m_winUINavigationView->setNavigationExpanded( true, false );

    m_winUINavigationView->clearFooterSelection();
}

void MainWindow::addTestNavigationTree()
{
    m_navTestRoot = new QTreeWidgetItem( m_navView );
    m_navView->configureNavigationItem( m_navTestRoot, tr( "测试节点" ), 6, QStringLiteral( "\uE9F5" ) );

    for ( int i = 0; i < 5; ++i )
    {
        QTreeWidgetItem* childItem = new QTreeWidgetItem( m_navTestRoot );
        m_navView->configureNavigationItem( childItem, tr( "子节点%1" ).arg( i + 1 ), 6 );

        for ( int j = 0; j < 3; ++j )
        {
            QTreeWidgetItem* subChildItem = new QTreeWidgetItem( childItem );
            m_navView->configureNavigationItem( subChildItem, tr( "子节点%1-%2" ).arg( i + 1 ).arg( j + 1 ), 6 );
        }
    }
}

//=============================================================================
// Tab Setup
//=============================================================================

void MainWindow::setupTabs()
{
    QVBoxLayout* pageLayout = new QVBoxLayout( ui->page_4 );
    pageLayout->setContentsMargins( 0, 0, 0, 0 );
    pageLayout->setSpacing( 0 );

    QScrollArea* scrollArea = new QScrollArea( ui->page_4 );
    scrollArea->setWidgetResizable( true );
    scrollArea->setFrameShape( QFrame::StyledPanel );
    scrollArea->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    scrollArea->viewport()->setAutoFillBackground( false );
    scrollArea->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    m_tabShowcaseWidget = new PageTab( scrollArea );
    scrollArea->setWidget( m_tabShowcaseWidget );
    m_tabShowcaseWidget->setAutoFillBackground( false );
    m_tabShowcaseWidget->updateTabIcons();
    pageLayout->addWidget( scrollArea );
}

//=============================================================================
// Buttons & Icons
//=============================================================================

void MainWindow::setupButtonsAndIcons()
{
    // 追加胶囊和圆形按钮演示 (从UI文件读取)
    ui->circleBtn->setProperty( IconGlyphProperty, QChar( 0xE713 ) );
    ui->circleBtn2->setProperty( IconGlyphProperty, QChar( 0xE8C3 ) );

    // Setup tool button
    ui->toolButton->setProperty( IconGlyphProperty, QChar( 0xE8C3 ) );
    ui->pushButton_10->setText( tr( "工具按钮" ) );
    ui->pushButton_10->setProperty( IconGlyphProperty, QChar( 0xE713 ) );

    // Setup tool button 3 with menu
    setupToolButtonWithMenu();

    // Setup tool button 4 with icon and text
    ui->toolButton_4->setToolButtonStyle( Qt::ToolButtonTextUnderIcon );
    ui->toolButton_4->setText( tr( "上下按钮" ) );
    ui->toolButton_4->setProperty( IconGlyphProperty, QChar( 0xE804 ) );

    // Setup auto-raise button
    ui->tBtnAutoRaise->setProperty( IconGlyphProperty, QChar( 0xE804 ) );
}

void MainWindow::setupToolButtonWithMenu()
{
    ui->toolButton_3->setAutoRaise( false );
    ui->toolButton_3->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
    ui->toolButton_3->setPopupMode( QToolButton::InstantPopup );
    ui->toolButton_3->setText( tr( "菜单按钮" ) );

    QMenu* menu                 = new QMenu( ui->toolButton_3 );
    QAction* aNewFile           = menu->addAction( createFluentIcon( "\ue8a5" ), tr( "新建文件" ) );
    g_actionIconMap[ aNewFile ] = "\ue8a5";

    QAction* aNewProj           = menu->addAction( createFluentIcon( "\ue8b5" ), tr( "新建项目" ) );
    g_actionIconMap[ aNewProj ] = "\ue8b5";

    QAction* aRecent           = menu->addAction( createFluentIcon( "\ue8c3" ), tr( "最近打开" ) );
    g_actionIconMap[ aRecent ] = "\ue8c3";

    QAction* aOpenFile           = menu->addAction( createFluentIcon( "\ue8a5" ), tr( "打开文件" ) );
    g_actionIconMap[ aOpenFile ] = "\ue8a5";

    ui->toolButton_3->setMenu( menu );
    ui->toolButton_4->setMenu( menu );
}

void MainWindow::setupGroupBoxes()
{
    if ( !ui->widget_8 || !ui->gridLayout_11 || !ui->groupBox || !ui->groupBox_2 )
    {
        return;
    }

    // 将 GroupBox 卡片从水平 QSplitter 中移出，像上方 Slider 卡片一样单独占一整行。
    if ( ui->splitter )
    {
        if ( QWidget* host = ui->splitter->parentWidget() )
        {
            if ( auto* parentGrid = qobject_cast<QGridLayout*>( host->layout() ) )
            {
                ui->widget_8->setParent( host );
                parentGrid->addWidget( ui->widget_8, parentGrid->rowCount(), 0 );
            }
        }
    }

    auto fillSampleChecks = []( QGroupBox* box, const QString& item1, const QString& item2 )
    {
        auto* lay = new QVBoxLayout( box );
        lay->setContentsMargins( 10, 8, 10, 10 );
        lay->setSpacing( 6 );
        auto* cb1 = new QCheckBox( item1, box );
        auto* cb2 = new QCheckBox( item2, box );
        cb1->setChecked( true );
        lay->addWidget( cb1 );
        lay->addWidget( cb2 );
    };

    ui->gridLayout_11->setHorizontalSpacing( 12 );
    ui->gridLayout_11->setVerticalSpacing( 10 );

    // 顶部标题栏：左侧标题 + 右侧 CheckBox 开关统一控制 4 个 GroupBox 的 checkable 显示/隐藏
    ui->gridLayout_11->removeWidget( ui->label_8 );
    auto* headerRow = new QHBoxLayout();
    headerRow->setContentsMargins( 0, 0, 0, 0 );
    headerRow->setSpacing( 8 );
    headerRow->addWidget( ui->label_8 );
    headerRow->addStretch( 1 );

    auto* checkableSwitch = new QCheckBox( tr( "显示复选框" ), ui->widget_8 );
    checkableSwitch->setProperty( SwitchStyleProperty, true );
    checkableSwitch->setChecked( false );
    headerRow->addWidget( checkableSwitch );
    ui->gridLayout_11->addLayout( headerRow, 0, 0, 1, 4 );

    // 1. 默认 Card 风格（顶部外标题 + 完整闭合圆角卡片）
    ui->groupBox->setTitle( tr( "Card（默认）" ) );
    ui->groupBox->setCheckable( false );
    fillSampleChecks( ui->groupBox, tr( "启用硬件加速" ), tr( "自动保存配置" ) );

    // 2. HeaderCard 风格（带标题栏与分割线的完整圆角卡片）
    ui->groupBox_2->setTitle( tr( "HeaderCard" ) );
    ui->groupBox_2->setCheckable( false );
    ui->groupBox_2->setProperty( GroupBoxStyleProperty, GroupBoxHeaderCard );
    fillSampleChecks( ui->groupBox_2, tr( "显示状态提示" ), tr( "启用过渡动画" ) );

    // 3. Outlined 风格（柔和改良版传统断线嵌标题边框）
    auto* outlinedBox = new QGroupBox( tr( "Outlined" ), ui->widget_8 );
    outlinedBox->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Preferred );
    outlinedBox->setProperty( GroupBoxStyleProperty, GroupBoxOutlined );
    fillSampleChecks( outlinedBox, tr( "删除线" ), tr( "下划线" ) );
    ui->gridLayout_11->addWidget( outlinedBox, 1, 2 );

    // 4. Flat 风格（原生 setFlat(true)：无框水平细分隔线）
    auto* flatBox = new QGroupBox( tr( "Flat" ), ui->widget_8 );
    flatBox->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Preferred );
    flatBox->setFlat( true );
    fillSampleChecks( flatBox, tr( "同步系统主题" ), tr( "随系统启动" ) );
    ui->gridLayout_11->addWidget( flatBox, 1, 3 );

    for ( int col = 0; col < 4; ++col )
    {
        ui->gridLayout_11->setColumnStretch( col, 1 );
    }

    const QList<QGroupBox*> groupBoxes = { ui->groupBox, ui->groupBox_2, outlinedBox, flatBox };
    connect( checkableSwitch,
             &QCheckBox::toggled,
             ui->widget_8,
             [ groupBoxes ]( bool checked )
             {
                 for ( QGroupBox* box : groupBoxes )
                 {
                     box->setCheckable( checked );
                     if ( checked )
                     {
                         box->setChecked( true );
                     }
                 }
             } );
}

//=============================================================================
// MDI Area
//=============================================================================

void MainWindow::setupMdiArea()
{
    QMdiArea* mdiArea = new QMdiArea( ui->page_5 );
    mdiArea->setViewMode( QMdiArea::SubWindowView );
    mdiArea->setHorizontalScrollBarPolicy( Qt::ScrollBarAsNeeded );
    mdiArea->setVerticalScrollBarPolicy( Qt::ScrollBarAsNeeded );

    // Add sub-windows
    for ( int i = 0; i < 3; ++i )
    {
        QMdiSubWindow* subWindow = new QMdiSubWindow();
        subWindow->setWidget( new QTextEdit() );
        subWindow->setAttribute( Qt::WA_DeleteOnClose );
        subWindow->setWindowTitle( tr( "子窗口 %1" ).arg( i + 1 ) );
        mdiArea->addSubWindow( subWindow );
        subWindow->show();
    }

    // Add view mode switch button
    QPushButton* switchViewBtn = new QPushButton( tr( "切换视图模式" ), ui->page_5 );
    switchViewBtn->move( 10, 10 );
    switchViewBtn->raise();
    connect( switchViewBtn,
             &QPushButton::clicked,
             this,
             [ mdiArea ]()
             { mdiArea->setViewMode( mdiArea->viewMode() == QMdiArea::SubWindowView ? QMdiArea::TabbedView : QMdiArea::SubWindowView ); } );

    QVBoxLayout* layout = new QVBoxLayout( ui->page_5 );
    layout->addWidget( switchViewBtn );
    layout->addWidget( mdiArea );
}

void MainWindow::setupHomePage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }

    m_homePage = new PageHome( ui->stackedWidget );
    m_homePage->setObjectName( QStringLiteral( "pageHome" ) );
    ui->stackedWidget->addWidget( m_homePage );

    auto indexByObjectName = [ this ]( const QString& objectName ) -> int
    {
        if ( QWidget* page = ui->stackedWidget->findChild<QWidget*>( objectName ) )
        {
            return ui->stackedWidget->indexOf( page );
        }
        return -1;
    };

    PageHome::PageLinks links;
    links.githubUrl                = QUrl( QStringLiteral( "https://github.com/XHY-ChuJian/FluentUIStyle" ) );
    links.guideUrl                 = QUrl( QStringLiteral( "https://github.com/XHY-ChuJian/FluentUIStyle/blob/master/USAGE.md" ) );
    links.changelogPageIndex       = indexByObjectName( QStringLiteral( "pageChangelogTimeline" ) );
    links.settingsPageIndex        = 6;
    links.systemResourcesPageIndex = indexByObjectName( QStringLiteral( "pageSystemResources" ) );
    m_homePage->setPageLinks( links );

    // 底部 2 排 6 张精选模块官方 3D 图标卡
    const int basicIndex       = 0;
    const int carouselIndex    = indexByObjectName( QStringLiteral( "pageExCarousel" ) );
    const int navHintIndex     = indexByObjectName( QStringLiteral( "pageExNavigationHint" ) );
    const int feedbackIndex    = indexByObjectName( QStringLiteral( "pageExFeedback" ) );
    const int colorPickerIndex = indexByObjectName( QStringLiteral( "pageColorPicker" ) );
    const int audiomaticIndex  = m_audiomaticPlayerPage ? ui->stackedWidget->indexOf( m_audiomaticPlayerPage ) : -1;

    QList<PageHome::FeaturedCardItem> featured;
    auto addFeaturedIfValid = []( QList<PageHome::FeaturedCardItem>& list,
                                  const QString& title,
                                  const QString& desc,
                                  const QString& iconPath,
                                  int pageIndex )
    {
        if ( pageIndex >= 0 )
        {
            list.push_back( { title, desc, iconPath, pageIndex } );
        }
    };
    addFeaturedIfValid( featured,
                        tr( "基础控件" ),
                        tr( "按钮、开关、输入框、下拉框与滑块的 WinUI 3 原生样式。" ),
                        QStringLiteral( ":/images/home/icon_button.png" ),
                        basicIndex );
    addFeaturedIfValid( featured,
                        tr( "轮播图" ),
                        tr( "支持图片与任意自定义控件卡片的平滑轮播与自动播放。" ),
                        QStringLiteral( ":/images/home/icon_flipview.png" ),
                        carouselIndex );
    addFeaturedIfValid( featured,
                        tr( "面包屑与引导" ),
                        tr( "层级面包屑导航、教学气泡与全屏聚光灯漫游向导。" ),
                        QStringLiteral( ":/images/home/icon_breadcrumb.png" ),
                        navHintIndex );
    addFeaturedIfValid( featured,
                        tr( "信息栏与折叠卡" ),
                        tr( "内嵌/悬浮状态通知条及带平滑动画的 WinUI 3 折叠面板。" ),
                        QStringLiteral( ":/images/home/icon_infobar.png" ),
                        feedbackIndex );
    addFeaturedIfValid( featured,
                        tr( "颜色选择器" ),
                        tr( "色域光谱、调色板、Alpha 透明度通道与拾色飞层组件。" ),
                        QStringLiteral( ":/images/home/icon_colorpicker.png" ),
                        colorPickerIndex );
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 ) && !defined( Q_OS_ANDROID )
    addFeaturedIfValid( featured,
                        tr( "音乐播放器" ),
                        tr( "集成实时 2048 点 FFT 频谱与平滑滚动歌词的媒体界面。" ),
                        QStringLiteral( ":/images/home/icon_sound.png" ),
                        audiomaticIndex );
#else
    addFeaturedIfValid( featured,
                        tr( "音频频谱" ),
                        tr( "基于 KissFFT 与物理重力回落模型的实时音频频谱可视化。" ),
                        QStringLiteral( ":/images/home/icon_sound.png" ),
                        audiomaticIndex );
#endif
    m_homePage->setFeaturedCards( featured );

    connect( m_homePage, &PageHome::navigateRequested, this, &MainWindow::navigateToPage );
    connect( m_homePage,
             &PageHome::themeChangeRequested,
             this,
             [ this ]( bool dark ) { applyThemeIndex( dark ? 1 : 0 ); } );
    connect( m_homePage,
             &PageHome::backgroundModeChangeRequested,
             this,
             [ this ]( int mode )
             {
                 const int clamped = qBound( 0, mode, 2 );
                 if ( m_tabBarWidgetBg && clamped < m_tabBarWidgetBg->count() )
                 {
                     m_tabBarWidgetBg->setCurrentIndex( clamped );
                 }
                 else
                 {
                     applyWidgetBgMode( static_cast<WidgetBgMode>( clamped ) );
                 }
             } );
    connect( m_homePage,
             &PageHome::accentColorChangeRequested,
             this,
             [ this ]( const QColor& color )
             {
                 applyAccentColor( color );
                 if ( ui->widgetAccentColor )
                 {
                     const auto btns = ui->widgetAccentColor->findChildren<QPushButton*>();
                     for ( QPushButton* btn : btns )
                     {
                         const QColor btnColor = btn->property( "accentColorValue" ).value<QColor>();
                         const bool match =
                             ( !color.isValid() && !btnColor.isValid() )
                             || ( color.isValid() && btnColor.isValid()
                                  && color.name( QColor::HexRgb ).compare( btnColor.name( QColor::HexRgb ), Qt::CaseInsensitive ) == 0 );
                         btn->setChecked( match );
                         btn->setText( match ? QString::fromUtf16( u"\uE73E" ) : QString() );
                     }
                 }
             } );
}

void MainWindow::navigateToPage( int pageIndex )
{
    if ( !ui->stackedWidget || pageIndex < 0 || pageIndex >= ui->stackedWidget->count() )
    {
        return;
    }

    if ( m_winUINavigationView )
    {
        // 若目标项位于折叠的分组树（如 ExWidgets）下，先自动展开其所有父节点再高亮
        if ( ExNavTreeWidget* mainNav = m_winUINavigationView->mainNavView() )
        {
            for ( QTreeWidgetItemIterator it( mainNav ); *it; ++it )
            {
                if ( ( *it )->data( 0, Qt::UserRole ).toInt() == pageIndex )
                {
                    for ( QTreeWidgetItem* p = ( *it )->parent(); p; p = p->parent() )
                    {
                        p->setExpanded( true );
                    }
                    break;
                }
            }
        }

        if ( m_winUINavigationView->setSelectedPageIndex( pageIndex ) )
        {
            return;
        }
    }

    ui->stackedWidget->setCurrentIndex( pageIndex );
}

void MainWindow::setupSegoeIconGalleryPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }

    PageSegoeIconGallery* galleryWidget = new PageSegoeIconGallery( ui->stackedWidget );
    galleryWidget->setObjectName( QStringLiteral( "pageSegoeIconGallery" ) );
    ui->stackedWidget->addWidget( galleryWidget );
}

void MainWindow::setupProgressRingPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }

    auto* page = new PageProgressRing( ui->stackedWidget );
    page->setObjectName( QStringLiteral( "pageProgressRing" ) );
    ui->stackedWidget->addWidget( page );
}

void MainWindow::setupAboutPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }

    PageAbout* aboutPage = new PageAbout( ui->stackedWidget );
    aboutPage->setObjectName( QStringLiteral( "pageAboutProject" ) );
    ui->stackedWidget->addWidget( aboutPage );
}

void MainWindow::setupDialogsPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }
    auto* page = new PageDialog( ui->stackedWidget );
    page->setObjectName( QStringLiteral( "pageDialogs" ) );
    ui->stackedWidget->addWidget( page );
}

void MainWindow::setupChangelogTimelinePage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }
    auto* page = new PageChangelog( ui->stackedWidget );
    page->setObjectName( QStringLiteral( "pageChangelogTimeline" ) );
    ui->stackedWidget->addWidget( page );
}

void MainWindow::setupSystemResourcesPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }
    auto* page = new PageSystemResources( ui->stackedWidget );
    page->setObjectName( QStringLiteral( "pageSystemResources" ) );
    ui->stackedWidget->addWidget( page );
}

void MainWindow::setupColorPickerPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }
    auto* page = new PageColor( ui->stackedWidget );
    page->setObjectName( QStringLiteral( "pageColorPicker" ) );
    ui->stackedWidget->addWidget( page );
}

void MainWindow::setupExWidgetsPages()
{
    if ( !ui->stackedWidget )
    {
        return;
    }

    auto* rangeSliderPage = new PageRangeSlider( ui->stackedWidget );
    rangeSliderPage->setObjectName( QStringLiteral( "pageExRangeSlider" ) );
    ui->stackedWidget->addWidget( rangeSliderPage );

    auto* borderBeamPage = new PageBorderBeam( ui->stackedWidget );
    borderBeamPage->setObjectName( QStringLiteral( "pageExBorderBeam" ) );
    ui->stackedWidget->addWidget( borderBeamPage );

    auto* actionButtonsPage = new PageActionButtons( ui->stackedWidget );
    actionButtonsPage->setObjectName( QStringLiteral( "pageExActionButtons" ) );
    ui->stackedWidget->addWidget( actionButtonsPage );

    auto* paginationMultiSelectPage = new PagePaginationMultiSelect( ui->stackedWidget );
    paginationMultiSelectPage->setObjectName( QStringLiteral( "pageExPaginationMultiSelect" ) );
    ui->stackedWidget->addWidget( paginationMultiSelectPage );

    auto* audioLevelMeterPage = new PageAudioLevelMeter( ui->stackedWidget );
    audioLevelMeterPage->setObjectName( QStringLiteral( "pageExAudioLevelMeter" ) );
    ui->stackedWidget->addWidget( audioLevelMeterPage );

    auto* radialGaugePage = new PageRadialGauge( ui->stackedWidget );
    radialGaugePage->setObjectName( QStringLiteral( "pageExRadialGauge" ) );
    ui->stackedWidget->addWidget( radialGaugePage );

    auto* liquidGaugePage = new PageLiquidGauge( ui->stackedWidget );
    liquidGaugePage->setObjectName( QStringLiteral( "pageExLiquidGauge" ) );
    ui->stackedWidget->addWidget( liquidGaugePage );

    auto* timelinePage = new PageTimeline( ui->stackedWidget );
    timelinePage->setObjectName( QStringLiteral( "pageExTimeline" ) );
    ui->stackedWidget->addWidget( timelinePage );

    auto* feedbackPage = new PageFeedback( ui->stackedWidget );
    feedbackPage->setObjectName( QStringLiteral( "pageExFeedback" ) );
    ui->stackedWidget->addWidget( feedbackPage );

    auto* navigationHintPage = new PageNavigationHint( ui->stackedWidget );
    navigationHintPage->setObjectName( QStringLiteral( "pageExNavigationHint" ) );
    ui->stackedWidget->addWidget( navigationHintPage );

    auto* carouselPage = new PageCarousel( ui->stackedWidget );
    carouselPage->setObjectName( QStringLiteral( "pageExCarousel" ) );
    ui->stackedWidget->addWidget( carouselPage );

    auto* tabViewPage = new PageTabView( ui->stackedWidget );
    tabViewPage->setObjectName( QStringLiteral( "pageExTabView" ) );
    ui->stackedWidget->addWidget( tabViewPage );
}

void MainWindow::setupAudiomaticPlayerPage()
{
    if ( !ui->stackedWidget )
    {
        return;
    }

    m_audiomaticPlayerPage = new QFrame( ui->stackedWidget );
    m_audiomaticPlayerPage->setFrameShape( QFrame::StyledPanel );
    m_audiomaticPlayerPage->setObjectName( QStringLiteral( "pageAudiomaticPlayer" ) );

    auto* pageLayout = new QHBoxLayout( m_audiomaticPlayerPage );
    pageLayout->setContentsMargins( 24, 24, 24, 24 );

    // 懒加载：启动时不初始化重型多媒体组件与网络栈，首次切入该页时才按需创建
    auto ensurePlayerLoaded = [ this, pageLayout ]() {
        if ( pageLayout->count() > 0 )
        {
            return;
        }
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 ) && !defined( Q_OS_ANDROID )
        pageLayout->addWidget( new AudiomaticPlayerWidget( m_audiomaticPlayerPage ) );
#else
        pageLayout->addWidget( new PageSpectrum( m_audiomaticPlayerPage ) );
#endif
    };

    connect( ui->stackedWidget, &QStackedWidget::currentChanged, this, [ this, ensurePlayerLoaded ]( int index ) {
        if ( m_audiomaticPlayerPage && index == ui->stackedWidget->indexOf( m_audiomaticPlayerPage ) )
        {
            ensurePlayerLoaded();
        }
    } );

    ui->stackedWidget->addWidget( m_audiomaticPlayerPage );
}

void MainWindow::addExWidgetsNavigation()
{
    if ( !m_navView || !ui->stackedWidget )
    {
        return;
    }

    QWidget* rangeSliderPage       = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExRangeSlider" ) );
    const int rangeSliderPageIndex = rangeSliderPage ? ui->stackedWidget->indexOf( rangeSliderPage ) : -1;
    if ( rangeSliderPageIndex < 0 )
    {
        return;
    }

    QWidget* colorPickerPage           = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageColorPicker" ) );
    const int colorPickerPageIndex     = colorPickerPage ? ui->stackedWidget->indexOf( colorPickerPage ) : -1;
    QWidget* borderBeamPage            = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExBorderBeam" ) );
    const int borderBeamPageIndex      = borderBeamPage ? ui->stackedWidget->indexOf( borderBeamPage ) : -1;
    QWidget* actionButtonsPage         = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExActionButtons" ) );
    const int actionButtonsPageIndex   = actionButtonsPage ? ui->stackedWidget->indexOf( actionButtonsPage ) : -1;
    QWidget* paginationMultiPage       = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExPaginationMultiSelect" ) );
    const int paginationMultiPageIndex = paginationMultiPage ? ui->stackedWidget->indexOf( paginationMultiPage ) : -1;
    QWidget* audioLevelMeterPage       = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExAudioLevelMeter" ) );
    const int audioLevelMeterPageIndex = audioLevelMeterPage ? ui->stackedWidget->indexOf( audioLevelMeterPage ) : -1;
    QWidget* radialGaugePage           = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExRadialGauge" ) );
    const int radialGaugePageIndex     = radialGaugePage ? ui->stackedWidget->indexOf( radialGaugePage ) : -1;
    QWidget* liquidGaugePage           = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExLiquidGauge" ) );
    const int liquidGaugePageIndex     = liquidGaugePage ? ui->stackedWidget->indexOf( liquidGaugePage ) : -1;
    QWidget* progressRingPage          = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageProgressRing" ) );
    const int progressRingPageIndex    = progressRingPage ? ui->stackedWidget->indexOf( progressRingPage ) : -1;
    QWidget* timelinePage              = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExTimeline" ) );
    const int timelinePageIndex        = timelinePage ? ui->stackedWidget->indexOf( timelinePage ) : -1;
    QWidget* feedbackPage              = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExFeedback" ) );
    const int feedbackPageIndex        = feedbackPage ? ui->stackedWidget->indexOf( feedbackPage ) : -1;
    QWidget* navigationHintPage        = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExNavigationHint" ) );
    const int navigationHintPageIndex  = navigationHintPage ? ui->stackedWidget->indexOf( navigationHintPage ) : -1;
    QWidget* carouselPage              = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExCarousel" ) );
    const int carouselPageIndex        = carouselPage ? ui->stackedWidget->indexOf( carouselPage ) : -1;
    QWidget* tabViewPage               = ui->stackedWidget->findChild<QWidget*>( QStringLiteral( "pageExTabView" ) );
    const int tabViewPageIndex         = tabViewPage ? ui->stackedWidget->indexOf( tabViewPage ) : -1;
    const int audiomaticPageIndex      = m_audiomaticPlayerPage ? ui->stackedWidget->indexOf( m_audiomaticPlayerPage ) : -1;

    m_navExWidgetsRoot = new QTreeWidgetItem();
    m_navView->configureNavigationItem( m_navExWidgetsRoot, tr( "ExWidgets" ), rangeSliderPageIndex, QStringLiteral( "\uE8F1" ) );
    m_navView->addTopLevelItem( m_navExWidgetsRoot );

    auto addExWidgetItem = [ this ]( const QString& text, int pageIndex, const QString& iconCode = QString() )
    {
        auto* item = new QTreeWidgetItem( m_navExWidgetsRoot );
        m_navView->configureNavigationItem( item, text, pageIndex, iconCode );
        return item;
    };

    addExWidgetItem( tr( "范围滑块" ), rangeSliderPageIndex );
    if ( borderBeamPageIndex >= 0 )
    {
        addExWidgetItem( tr( "边框光束" ), borderBeamPageIndex );
    }
    if ( actionButtonsPageIndex >= 0 )
    {
        addExWidgetItem( tr( "延时 / 进度按钮" ), actionButtonsPageIndex );
    }
    if ( paginationMultiPageIndex >= 0 )
    {
        addExWidgetItem( tr( "分页 / 多选框" ), paginationMultiPageIndex );
    }
    if ( audioLevelMeterPageIndex >= 0 )
    {
        addExWidgetItem( tr( "音频电平表" ), audioLevelMeterPageIndex );
    }
    if ( radialGaugePageIndex >= 0 )
    {
        addExWidgetItem( tr( "径向仪表盘" ), radialGaugePageIndex );
    }
    if ( liquidGaugePageIndex >= 0 )
    {
        addExWidgetItem( tr( "水波进度球" ), liquidGaugePageIndex );
    }
    if ( progressRingPageIndex >= 0 )
    {
        addExWidgetItem( tr( "环形进度条" ), progressRingPageIndex );
    }
    if ( timelinePageIndex >= 0 )
    {
        addExWidgetItem( tr( "时间轴" ), timelinePageIndex );
    }
    if ( feedbackPageIndex >= 0 )
    {
        addExWidgetItem( tr( "信息栏 / 折叠卡" ), feedbackPageIndex );
    }
    if ( navigationHintPageIndex >= 0 )
    {
        addExWidgetItem( tr( "面包屑 / 操作提示" ), navigationHintPageIndex );
    }
    if ( carouselPageIndex >= 0 )
    {
        addExWidgetItem( tr( "轮播图" ), carouselPageIndex, QStringLiteral( "\uE91B" ) );
    }
    if ( tabViewPageIndex >= 0 )
    {
        addExWidgetItem( tr( "标签视图" ), tabViewPageIndex, QStringLiteral( "\uE756" ) );
    }
    if ( colorPickerPageIndex >= 0 )
    {
        addExWidgetItem( tr( "颜色选择器" ), colorPickerPageIndex, QStringLiteral( "\uE790" ) );
    }
    if ( audiomaticPageIndex >= 0 )
    {
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        addExWidgetItem( tr( "音乐播放器" ), audiomaticPageIndex, QStringLiteral( "\uE8D6" ) );
#else
        addExWidgetItem( tr( "音频频谱" ), audiomaticPageIndex, QStringLiteral( "\uE8D6" ) );
#endif
    }

    m_navExWidgetsRoot->setExpanded( true );
}

//=============================================================================
// Utility Functions
//=============================================================================

void MainWindow::updateActionIcons()
{
    // Update search icon
    if ( m_searchAction )
    {
        ui->lineEditSerach->removeAction( m_searchAction );
    }
    m_searchAction = ui->lineEditSerach->addAction( createFluentIcon( "\ue721" ), QLineEdit::TrailingPosition );

    if ( m_tabShowcaseWidget )
    {
        m_tabShowcaseWidget->updateTabIcons();
    }

    // Update action icons
    updateMenuActionIcons();

    // Update menu icons
    updateMenuIcons();

    // Update navigation item icons
    updateNavigationItemIcons();
}

void MainWindow::updateMenuActionIcons()
{
    for ( auto it = g_actionIconMap.begin(); it != g_actionIconMap.end(); ++it )
    {
        QAction* action        = it.key();
        const QString iconCode = it.value();
        if ( action )
        {
            action->setIcon( createFluentIcon( iconCode ) );
        }
    }
}

void MainWindow::updateMenuIcons()
{
    for ( auto it = g_menuIconMap.begin(); it != g_menuIconMap.end(); ++it )
    {
        QMenu* menu            = it.key();
        const QString iconCode = it.value();
        if ( menu )
        {
            menu->setIcon( createFluentIcon( iconCode ) );
        }
    }
}

void MainWindow::updateNavigationItemIcons()
{
    if ( !m_navView )
    {
        return;
    }

    std::function<void( QTreeWidgetItem* )> updateItemIcon = [ & ]( QTreeWidgetItem* item )
    {
        if ( !item )
        {
            return;
        }
        const QString iconCode = item->data( 0, Qt::UserRole + 1 ).toString();
        if ( !iconCode.isEmpty() )
        {
            item->setIcon( 0, createFluentIcon( iconCode ) );
        }
        for ( int i = 0; i < item->childCount(); ++i )
        {
            updateItemIcon( item->child( i ) );
        }
    };

    for ( int i = 0; i < m_navView->topLevelItemCount(); ++i )
    {
        updateItemIcon( m_navView->topLevelItem( i ) );
    }
}

void MainWindow::loadChangelog()
{
    if ( ui->log )
    {
        ui->log->setReadOnly( true );
        ui->log->setTextInteractionFlags( Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard );
        ui->log->setFrameShape( QFrame::NoFrame );
        if ( QTextDocument* doc = ui->log->document() )
        {
            doc->setDocumentMargin( 12 );
        }
    }

    QFile file( QStringLiteral( ":/changelog.txt" ) );
    if ( file.open( QIODevice::ReadOnly | QIODevice::Text ) )
    {
        QTextStream in( &file );
#if QT_VERSION < QT_VERSION_CHECK( 6, 0, 0 )
        in.setCodec( "UTF-8" );
#endif
        m_changelogContent = in.readAll();
        file.close();
    }
    else
    {
        m_changelogContent = tr( "无法打开changelog.txt, %1" ).arg( file.errorString() );
    }

    refreshChangelogView( false );
}

void MainWindow::refreshChangelogView( bool preserveScroll )
{
    if ( !ui->log || m_changelogContent.isEmpty() )
    {
        return;
    }

    QScrollBar* sb     = ui->log->verticalScrollBar();
    const int scrollPos = ( preserveScroll && sb ) ? sb->value() : 0;

    const QPalette pal  = qApp ? qApp->palette() : palette();
    const bool dark     = isDarkColorScheme( pal );
    const QColor accent = resolveLogAccentColor( pal );
    ui->log->setHtml( buildChangelogHtml( m_changelogContent, dark, accent ) );

    if ( preserveScroll && sb )
    {
        sb->setValue( scrollPos );
    }
    else
    {
        ui->log->moveCursor( QTextCursor::Start );
    }
}

void MainWindow::on_checkBox_4_clicked( bool checked )
{
    QList<QCheckBox*> checkBoxList;
    checkBoxList << ui->checkBox_5;
    for ( QCheckBox* checkBox : std::as_const( checkBoxList ) )
    {
        checkBox->setChecked( checked );
    }
}

void MainWindow::on_checkBox_5_stateChanged( int state )
{ ui->checkBox_5->setText( state == Qt::Checked ? tr( "On" ) : tr( "Off" ) ); }

void MainWindow::on_radioButton_7_clicked()
{
    ui->spinBox->setProperty( "spinBoxButtonLayout", ArrowsVertical );
    ui->spinBox->setFrame( ui->spinBox->hasFrame() );
}

void MainWindow::on_radioButton_4_clicked()
{
    ui->spinBox->setProperty( "spinBoxButtonLayout", ArrowsHorizontalSides );
    ui->spinBox->setFrame( ui->spinBox->hasFrame() );
}

void MainWindow::on_radioButton_5_clicked()
{
    ui->spinBox->setProperty( "spinBoxButtonLayout", ArrowsHorizontalRight );
    ui->spinBox->setFrame( ui->spinBox->hasFrame() );
}

void MainWindow::on_radioButton_6_clicked()
{
    ui->spinBox->setProperty( "spinBoxButtonLayout", PlusMinusHorizontalSides );
    ui->spinBox->setFrame( ui->spinBox->hasFrame() );
}

//=============================================================================
// Standard Menu Icons
//=============================================================================

void applyStandardMenuIcons( QMenu* menu, QWidget* widget )
{
    if ( !menu )
    {
        return;
    }

    const QColor iconColor = widget ? widget->palette().color( QPalette::Text ) : QApplication::palette().color( QPalette::Text );
    Q_UNUSED( iconColor );

    // Segoe Fluent glyph definitions
    constexpr QChar GLYPH_UNDO( 0xE7A7 );
    constexpr QChar GLYPH_REDO( 0xE7A6 );
    constexpr QChar GLYPH_CUT( 0xE8C6 );
    constexpr QChar GLYPH_COPY( 0xE8C8 );
    constexpr QChar GLYPH_PASTE( 0xE77F );
    constexpr QChar GLYPH_SELECT_ALL( 0xE8B3 );
    constexpr QChar GLYPH_DELETE( 0xE74D );
    constexpr QChar GLYPH_UP( 0xE70E );
    constexpr QChar GLYPH_DOWN( 0xE70D );

    const QList<QAction*> actions = menu->actions();
    for ( QAction* action : actions )
    {
        if ( !action || action->isSeparator() )
        {
            continue;
        }

        if ( QMenu* subMenu = action->menu() )
        {
            applyStandardMenuIcons( subMenu, widget );
            continue;
        }

        if ( !action->icon().isNull() )
        {
            continue;
        }

        const QString text = action->text().remove( '&' ).toLower();

        if ( text.contains( "undo" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_UNDO ) );
        }
        else if ( text.contains( "redo" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_REDO ) );
        }
        else if ( text.contains( "cut" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_CUT ) );
        }
        else if ( text.contains( "copy" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_COPY ) );
        }
        else if ( text.contains( "paste" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_PASTE ) );
        }
        else if ( text.contains( "select all" ) || text.contains( "selectall" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_SELECT_ALL ) );
        }
        else if ( text.contains( "delete" ) || text.contains( "clear" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_DELETE ) );
        }
        else if ( text.contains( "step up" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_UP ) );
        }
        else if ( text.contains( "step down" ) )
        {
            action->setIcon( createFluentIcon( GLYPH_DOWN ) );
        }
    }
}

//=============================================================================
// Context Menu Hooks (Non-MinGW)
//=============================================================================

#ifndef __MINGW32__
void QLineEdit::contextMenuEvent( QContextMenuEvent* event )
{
    if ( QMenu* menu = createStandardContextMenu() )
    {
        applyStandardMenuIcons( menu, this );
        menu->setAttribute( Qt::WA_DeleteOnClose );
        menu->exec( event->globalPos() );
    }
}

void QTextEdit::contextMenuEvent( QContextMenuEvent* event )
{
    if ( QMenu* menu = createStandardContextMenu() )
    {
        applyStandardMenuIcons( menu, this );
        menu->setAttribute( Qt::WA_DeleteOnClose );
        menu->exec( event->globalPos() );
    }
}

void QComboBox::contextMenuEvent( QContextMenuEvent* event )
{
    if ( lineEdit() )
    {
        if ( QMenu* menu = lineEdit()->createStandardContextMenu() )
        {
            applyStandardMenuIcons( menu, lineEdit() );
            menu->setAttribute( Qt::WA_DeleteOnClose );
            menu->exec( event->globalPos() );
        }
    }
}

void QAbstractSpinBox::contextMenuEvent( QContextMenuEvent* event )
{
    QLineEdit* edit = findChild<QLineEdit*>();
    if ( !edit )
    {
        return;
    }

    QPointer<QMenu> menu = edit->createStandardContextMenu();
    if ( !menu )
    {
        return;
    }

    menu->addSeparator();

    const uint se         = stepEnabled();
    QAction* stepUpAction = menu->addAction( tr( "&Step up" ) );
    stepUpAction->setEnabled( se & StepUpEnabled );
    QAction* stepDownAction = menu->addAction( tr( "Step &down" ) );
    stepDownAction->setEnabled( se & StepDownEnabled );

    applyStandardMenuIcons( menu, this );

    const QPointer<QAbstractSpinBox> spinBox( this );
    const QPoint pos      = ( event->reason() == QContextMenuEvent::Mouse )
                                ? event->globalPos()
                                : mapToGlobal( QPoint( event->pos().x(), 0 ) ) + QPoint( width() / 2, height() / 2 );
    const QAction* action = menu->exec( pos );
    delete static_cast<QMenu*>( menu );
    if ( spinBox && action )
    {
        if ( action == stepUpAction )
        {
            stepBy( 1 );
        }
        else if ( action == stepDownAction )
        {
            stepBy( -1 );
        }
    }
    event->accept();
}
#endif

void MainWindow::on_rBLightTheme_clicked( bool checked )
{
    Q_UNUSED( checked )
    if ( themeComboBox )
    {
        themeComboBox->setCurrentIndex( 0 );
    }
}

void MainWindow::on_rBDarkTheme_clicked( bool checked )
{
    Q_UNUSED( checked )
    if ( themeComboBox )
    {
        themeComboBox->setCurrentIndex( 1 );
    }
}

void MainWindow::on_rBWidgtModeNormal_clicked( bool checked )
{
    Q_UNUSED( checked )
    m_tabBarWidgetBg->setCurrentIndex( 0 );
}

void MainWindow::on_rBWidgetModePixmap_clicked( bool checked )
{
    Q_UNUSED( checked )
    m_tabBarWidgetBg->setCurrentIndex( 1 );
}

void MainWindow::on_rBWidgetModeDwmBlur_clicked( bool checked )
{
    Q_UNUSED( checked )
    m_tabBarWidgetBg->setCurrentIndex( 2 );
}

void MainWindow::on_rBOnlyIcon_clicked( bool checked )
{
    Q_UNUSED( checked )
    if ( m_winUINavigationView )
    {
        m_winUINavigationView->setNavigationExpanded( false );
    }
}

void MainWindow::on_rBIconAndText_clicked( bool checked )
{
    Q_UNUSED( checked )
    if ( m_winUINavigationView )
    {
        m_winUINavigationView->setNavigationExpanded( true );
    }
}

#ifdef GALLERY_ENABLE_I18N
void MainWindow::on_rBLangZh_CN_clicked( bool checked )
{
    if ( !checked )
    {
        return;
    }
    AppLanguage::saveUiLanguage( AppUiLanguage::Zh_CN );
    syncLanguageRadios();
    promptRestartAfterLanguageChange();
}

void MainWindow::on_rBLangEn_US_clicked( bool checked )
{
    if ( !checked )
    {
        return;
    }
    AppLanguage::saveUiLanguage( AppUiLanguage::En_US );
    syncLanguageRadios();
    promptRestartAfterLanguageChange();
}

void MainWindow::on_rBLangSystem_clicked( bool checked )
{
    if ( !checked )
    {
        return;
    }
    AppLanguage::saveUiLanguage( AppUiLanguage::FollowSystem );
    syncLanguageRadios();
    promptRestartAfterLanguageChange();
}

void MainWindow::promptRestartAfterLanguageChange()
{
    ExMessageBox box( this );
    box.setIcon( QMessageBox::Information );
    box.setWindowTitle( tr( "界面语言" ) );
    box.setText( tr( "语言已保存。是否立即重启应用程序？" ) );
    QAbstractButton* restartBtn = box.addButton( tr( "立即重启" ), QMessageBox::AcceptRole );
    restartBtn->setProperty( "accent", true );
    box.addButton( tr( "稍后" ), QMessageBox::RejectRole );
    box.setDefaultButton( qobject_cast<QPushButton*>( restartBtn ) );
    box.exec();
    if ( box.clickedButton() == restartBtn )
    {
        if ( !AppLanguage::restartApplication() )
        {
            ExMessageBox::warning( this, tr( "界面语言" ), tr( "无法重新启动应用程序，请手动关闭后再次打开。" ) );
        }
    }
}

void MainWindow::syncLanguageRadios()
{
    if ( !ui->rBLangZh_CN || !ui->rBLangEn_US || !ui->rBLangSystem )
    {
        return;
    }
    const AppUiLanguage pref = AppLanguage::savedUiLanguage();
    ui->rBLangZh_CN->blockSignals( true );
    ui->rBLangEn_US->blockSignals( true );
    ui->rBLangSystem->blockSignals( true );
    ui->rBLangZh_CN->setChecked( pref == AppUiLanguage::Zh_CN );
    ui->rBLangEn_US->setChecked( pref == AppUiLanguage::En_US );
    ui->rBLangSystem->setChecked( pref == AppUiLanguage::FollowSystem );
    ui->rBLangZh_CN->blockSignals( false );
    ui->rBLangEn_US->blockSignals( false );
    ui->rBLangSystem->blockSignals( false );

    if ( auto* languageCombo = ui->pageSetting->findChild<QComboBox*>( QStringLiteral( "settingsLanguageCombo" ) ) )
    {
        const QSignalBlocker blocker( languageCombo );
        languageCombo->setCurrentIndex( pref == AppUiLanguage::Zh_CN ? 0 : pref == AppUiLanguage::En_US ? 1 : 2 );
    }
}

#else

void MainWindow::on_rBLangZh_CN_clicked( bool checked )
{ Q_UNUSED( checked ); }

void MainWindow::on_rBLangEn_US_clicked( bool checked )
{ Q_UNUSED( checked ); }

void MainWindow::on_rBLangSystem_clicked( bool checked )
{ Q_UNUSED( checked ); }

void MainWindow::promptRestartAfterLanguageChange()
{
}

void MainWindow::syncLanguageRadios()
{
}

#endif

void MainWindow::setupAccentColorWidget()
{
    if ( ui->widgetAccentColor->layout() )
    {
        delete ui->widgetAccentColor->layout();
    }
    QHBoxLayout* layout = new QHBoxLayout( ui->widgetAccentColor );
    layout->setContentsMargins( 0, 0, 0, 0 );

    QList<QColor> colors = {
        QColor(),             // Default (represented by invalid QColor)
        QColor( "#FFB900" ),  // Yellow
        QColor( "#FF8C00" ),  // Orange
        QColor( "#E81123" ),  // Red
        QColor( "#E3008C" ),  // Magenta
        QColor( "#881798" ),  // Purple
        QColor( "#0078D4" ),  // Blue
        QColor( "#00B7C3" ),  // Teal
        QColor( "#107C10" ),   // Green
        QColor(0,159,170),
        QColor("#29F1FF")
    };

    QFont iconFont( "Segoe Fluent Icons" );
    iconFont.setPixelSize( 20 );

    QButtonGroup* btnGroup = new QButtonGroup( this );
    btnGroup->setExclusive( true );

    for ( int i = 0; i < colors.size(); ++i )
    {
        QColor color     = colors[ i ];
        QPushButton* btn = new QPushButton( ui->widgetAccentColor );
        btn->setFixedSize( 40, 40 );
        btn->setCheckable( true );
        btn->setFont( iconFont );
        btn->setProperty( "accentColorValue", color );
        btnGroup->addButton( btn, i );

        QColor bgColor = color.isValid() ? color : QColor( "#0078D4" );
        QString style  = QString( "QPushButton {"
                                  "   background-color: %1;"
                                  "   border: 1px solid rgba(0, 0, 0, 0.1);"
                                  "   border-radius: 4px;"
                                  "}"
                                  "QPushButton:hover {"
                                  "   background-color: %2;"
                                  "}"
                                  "QPushButton:pressed {"
                                  "   background-color: %3;"
                                  "}" )
                             .arg( bgColor.name() )
                             .arg( bgColor.lighter( 110 ).name() )
                             .arg( bgColor.darker( 110 ).name() );

        btn->setStyleSheet( style );

        if ( !color.isValid() )
        {
            btn->setToolTip( tr( "恢复默认" ) );
        }
        else
        {
            btn->setToolTip( color.name() );
        }
        layout->addWidget( btn );
    }
    layout->addSpacerItem( new QSpacerItem( 1, 1, QSizePolicy::Expanding, QSizePolicy::Preferred ) );

#if QT_VERSION <= QT_VERSION_CHECK( 5, 15, 2 )
    connect( btnGroup,
             static_cast<void ( QButtonGroup::* )( int )>( &QButtonGroup::buttonClicked ),
             this,
             [ = ]( int id )
#else
    connect( btnGroup,
             &QButtonGroup::idClicked,
             this,
             [ = ]( int id )
#endif
             {
                 for ( QAbstractButton* b : btnGroup->buttons() )
                 {
                     b->setText( "" );
                 }

                 QAbstractButton* clickedBtn = btnGroup->button( id );
                 if ( clickedBtn )
                 {
                     clickedBtn->setText( QString::fromUtf16( u"\uE73E" ) );
                 }

                 QColor color = colors[ id ];
                 if ( color.isValid() )
                 {
                     qApp->setProperty( "_q_accent_color", color );
                 }
                 else
                 {
                     qApp->setProperty( "_q_accent_color", QVariant() );
                 }
                 refreshFluentStyle();
             } );

    QAbstractButton* defaultBtn = btnGroup->button( 0 );
    if ( defaultBtn )
    {
        defaultBtn->setChecked( true );
        defaultBtn->setText( QString::fromUtf16( u"\uE73E" ) );
    }
}

//=============================================================================
// End of File
//=============================================================================
