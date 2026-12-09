#include "demowindow.h"

#include "fluentui3styleproperties.h"

#include <exfonticon.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLibrary>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QTabBar>
#include <QTableWidget>
#include <QTextEdit>
#include <QTime>
#include <QTimeEdit>
#include <QToolBar>
#include <QVBoxLayout>

#if defined( Q_OS_WIN )
#    include <windows.h>
#endif
#ifdef HAS_FLUENTUI3_STYLE_LIB
#    include "fluentui3style.h"
#endif

namespace
{
QWidget* makeCard( QWidget* parent )
{
    auto* card = new QWidget( parent );
    card->setProperty( "isCard", true );
    card->setAttribute( Qt::WA_StyledBackground, true );
    return card;
}

QLabel* makeTitle( const QString& text, int pixelSize, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    QFont font  = label->font();
    font.setBold( true );
    font.setPixelSize( pixelSize );
    label->setFont( font );
    return label;
}

QLabel* fieldLabel( const QString& text, QWidget* parent )
{
    return new QLabel( text, parent );
}

/// 生成 12×12 抗锯齿圆点色标，供强调色切换按钮使用
QIcon makeSwatchIcon( const QColor& color )
{
    QPixmap pix( 12, 12 );
    pix.fill( Qt::transparent );
    QPainter p( &pix );
    p.setRenderHint( QPainter::Antialiasing, true );
    p.setPen( QColor( 0, 0, 0, 40 ) );
    p.setBrush( color );
    p.drawEllipse( QRectF( 1.0, 1.0, 10.0, 10.0 ) );
    return QIcon( pix );
}
} // namespace

DemoWindow::DemoWindow( const QString& styleLine, QWidget* parent )
    : QMainWindow( parent )
    , m_isVista( styleLine.contains( QStringLiteral( "windowsvista" ) ) )
{
    setWindowTitle( m_isVista ? tr( "SetStyle Demo · windowsvista" ) : tr( "SetStyle Demo" ) );
    resize( 1280, 860 );

    auto* fileMenu = menuBar()->addMenu( tr( "文件" ) );
    fileMenu->addAction( EXFONTICON->getIcon( SegoeIcon::Add, 16 ), tr( "新建" ) );
    fileMenu->addAction( EXFONTICON->getIcon( SegoeIcon::Save, 16 ), tr( "保存" ) );
    fileMenu->addSeparator();
    fileMenu->addAction( EXFONTICON->getIcon( SegoeIcon::Delete, 16 ), tr( "关闭" ) );

    auto* editMenu = menuBar()->addMenu( tr( "编辑" ) );
    editMenu->addAction( tr( "撤销" ) );
    editMenu->addAction( tr( "重做" ) );

    auto* toolBar = addToolBar( tr( "工具栏" ) );
    toolBar->setMovable( false );
    toolBar->setFloatable( false );
    toolBar->addAction( EXFONTICON->getIcon( SegoeIcon::Add, 16 ), tr( "添加" ) );
    toolBar->addAction( EXFONTICON->getIcon( SegoeIcon::Save, 16 ), tr( "保存" ) );
    toolBar->addAction( EXFONTICON->getIcon( SegoeIcon::Delete, 16 ), tr( "删除" ) );
    toolBar->addAction( EXFONTICON->getIcon( SegoeIcon::Refresh, 16 ), tr( "刷新" ) );

    auto* page = new QFrame( this );
    page->setFrameShape( QFrame::StyledPanel );
    setCentralWidget( page );

    auto* root = new QVBoxLayout( page );
    root->setContentsMargins( 0, 0, 0, 0 );

    auto* scroll = new QScrollArea( page );
    scroll->setWidgetResizable( true );
    scroll->setFrameShape( QFrame::NoFrame );
    scroll->setAutoFillBackground( false );
    scroll->viewport()->setAutoFillBackground( false );
    scroll->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    root->addWidget( scroll );

    auto* content = new QWidget( scroll );
    content->setAutoFillBackground( false );
    content->setAttribute( Qt::WA_StyledBackground, false );
    scroll->setWidget( content );

    auto* mainLayout = new QVBoxLayout( content );
    mainLayout->setContentsMargins( 28, 22, 28, 24 );
    mainLayout->setSpacing( 14 );

    auto* heading = new QHBoxLayout;
    heading->addWidget( makeTitle( tr( "今日焦点" ), 28, content ) );
    heading->addStretch( 1 );
    auto* desc = new QLabel( tr( "下面全是 Qt 自带控件。没有换成另一套控件类，外观只来自启动时的那一行。" ), content );
    desc->setWordWrap( true );
    heading->addWidget( desc, 1 );
    mainLayout->addLayout( heading );

    auto* codeCard   = makeCard( content );
    auto* codeLayout = new QHBoxLayout( codeCard );
    codeLayout->setContentsMargins( 18, 12, 18, 12 );
    codeLayout->setSpacing( 16 );
    auto* codePath = new QLabel( QStringLiteral( "Examples/SetStyleDemo/main.cpp" ), codeCard );
    auto* codeLine = new QLabel( styleLine, codeCard );
    QFont codeFont = codeLine->font();
    codeFont.setFamily( QStringLiteral( "Cascadia Mono" ) );
    codeFont.setPixelSize( 20 );
    codeFont.setBold( true );
    codeLine->setFont( codeFont );
    codeLayout->addWidget( codePath );
    codeLayout->addWidget( codeLine );
    codeLayout->addStretch( 1 );

    // 在代码卡右侧放置一组全局强调色切换按钮，支持实时切色演示
    codeLayout->addWidget( fieldLabel( tr( "强调色" ), codeCard ) );
    const QList<QPair<QString, QColor>> accentPresets = {
        { tr( "默认蓝" ), QColor( QStringLiteral( "#0078D4" ) ) },
        { tr( "紫罗兰" ), QColor( QStringLiteral( "#8764B8" ) ) },
        { tr( "森绿" ), QColor( QStringLiteral( "#107C10" ) ) },
        { tr( "珊瑚红" ), QColor( QStringLiteral( "#D13438" ) ) },
    };
    for ( const auto& preset : accentPresets )
    {
        auto* btn = new QPushButton( makeSwatchIcon( preset.second ), preset.first, codeCard );
        btn->setCursor( Qt::PointingHandCursor );
        const QColor targetColor = preset.second;
        connect( btn, &QPushButton::clicked, this, [ this, targetColor ]() { applyAccent( targetColor ); } );
        codeLayout->addWidget( btn );
        m_accentButtons.append( qMakePair( btn, targetColor ) );
    }

    mainLayout->addWidget( codeCard );

    auto* topRow = new QHBoxLayout;
    topRow->setSpacing( 14 );
    mainLayout->addLayout( topRow, 3 );

    auto* taskCard   = makeCard( content );
    auto* taskLayout = new QVBoxLayout( taskCard );
    taskLayout->setContentsMargins( 18, 16, 18, 16 );
    taskLayout->setSpacing( 10 );
    taskLayout->addWidget( makeTitle( tr( "新任务" ), 16, taskCard ) );

    auto* edit = new QLineEdit( taskCard );
    edit->setText( tr( "整理 Gallery 的深浅色对比" ) );
    edit->setClearButtonEnabled( true );
    edit->addAction( EXFONTICON->getIcon( SegoeIcon::Edit, 16 ), QLineEdit::LeadingPosition );
    taskLayout->addWidget( edit );

    auto* combo = new QComboBox( taskCard );
    combo->setView( new QListView( combo ) );
    combo->addItems( { tr( "工作" ), tr( "个人" ), tr( "学习" ) } );
    combo->setCurrentIndex( 0 );
    taskLayout->addWidget( combo );

    auto* when = new QTabBar( taskCard );
    when->setAttribute( Qt::WA_StyledBackground, true );
    when->setDrawBase( false );
    when->setExpanding( false );
    when->setProperty( TabBarStyleProperty, Segmented_WinUI3 );
    when->addTab( tr( "今天" ) );
    when->addTab( tr( "本周" ) );
    when->addTab( tr( "稍后" ) );
    when->setCurrentIndex( 1 );
    taskLayout->addWidget( when, 0, Qt::AlignLeft );

    auto* remind = new QCheckBox( tr( "到期提醒" ), taskCard );
    remind->setProperty( SwitchStyleProperty, true );
    remind->setChecked( true );
    taskLayout->addWidget( remind );

    auto* priorityRow = new QHBoxLayout;
    auto* priority    = fieldLabel( tr( "优先级" ), taskCard );
    auto* slider      = new QSlider( Qt::Horizontal, taskCard );
    slider->setRange( 0, 100 );
    slider->setValue( 72 );
    slider->setProperty( SliderValueTipProperty, true );
    priorityRow->addWidget( priority );
    priorityRow->addWidget( slider, 1 );
    taskLayout->addLayout( priorityRow );

    auto* leadRow = new QHBoxLayout;
    leadRow->addWidget( fieldLabel( tr( "提前" ), taskCard ) );
    auto* spin = new QSpinBox( taskCard );
    spin->setRange( 0, 120 );
    spin->setValue( 15 );
    spin->setSuffix( tr( " 分钟" ) );
    leadRow->addWidget( spin, 1 );
    taskLayout->addLayout( leadRow );

    auto* levelRow = new QHBoxLayout;
    levelRow->addWidget( fieldLabel( tr( "级别" ), taskCard ) );
    auto* low = new QRadioButton( tr( "低" ), taskCard );
    auto* mid = new QRadioButton( tr( "中" ), taskCard );
    auto* high = new QRadioButton( tr( "高" ), taskCard );
    mid->setChecked( true );
    levelRow->addWidget( low );
    levelRow->addWidget( mid );
    levelRow->addWidget( high );
    levelRow->addStretch( 1 );
    taskLayout->addLayout( levelRow );

    auto* dateRow = new QHBoxLayout;
    auto* date    = new QDateEdit( QDate( 2026, 12, 4 ), taskCard );
    date->setCalendarPopup( true );
    date->setDisplayFormat( QStringLiteral( "yyyy-MM-dd" ) );
    auto* time = new QTimeEdit( QTime( 9, 30 ), taskCard );
    time->setDisplayFormat( QStringLiteral( "HH:mm" ) );
    dateRow->addWidget( date, 1 );
    dateRow->addWidget( time, 1 );
    taskLayout->addLayout( dateRow );

    auto* buttons = new QHBoxLayout;
    auto* add     = new QPushButton( tr( "添加" ), taskCard );
    add->setProperty( ButtonAccentStyleProperty, true );
    add->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Add ) );
    auto* clear = new QPushButton( tr( "清除" ), taskCard );
    clear->setProperty( IconGlyphProperty, ExFontIcon::iconChar( SegoeIcon::Delete ) );
    auto* archived = new QPushButton( tr( "已归档" ), taskCard );
    archived->setEnabled( false );
    buttons->addWidget( add );
    buttons->addWidget( clear );
    buttons->addWidget( archived );
    buttons->addStretch( 1 );
    taskLayout->addLayout( buttons );
    taskLayout->addStretch( 1 );

    auto* listCard   = makeCard( content );
    auto* listLayout = new QVBoxLayout( listCard );
    listLayout->setContentsMargins( 18, 16, 18, 16 );
    listLayout->setSpacing( 10 );
    listLayout->addWidget( makeTitle( tr( "进行中" ), 16, listCard ) );

    auto* list = new QListWidget( listCard );
    list->addItem( tr( "核对 Gallery 首页" ) );
    list->addItem( tr( "看一遍基础控件" ) );
    list->addItem( tr( "确认开关、滑块和表格" ) );
    list->addItem( tr( "关掉右侧更新动态再截图" ) );
    list->addItem( tr( "把 setStyle 留在启动代码里" ) );
    list->setCurrentRow( 2 );
    list->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    listLayout->addWidget( list, 1 );

    auto* thick = new QProgressBar( listCard );
    thick->setRange( 0, 100 );
    thick->setValue( 64 );
    thick->setFormat( QStringLiteral( "%p%" ) );
    thick->setTextVisible( true );
    thick->setProperty( ProgressBarStyleProperty, ProgressBarThick );
    listLayout->addWidget( thick );

    auto* thin = new QProgressBar( listCard );
    thin->setRange( 0, 100 );
    thin->setValue( 38 );
    thin->setTextVisible( false );
    thin->setProperty( ProgressBarStyleProperty, ProgressBarThin );
    listLayout->addWidget( thin );

    auto* done = new QCheckBox( tr( "本页只展示样式，不提交数据" ), listCard );
    done->setChecked( true );
    listLayout->addWidget( done );

    auto* plain = new QCheckBox( tr( "同时保留系统复选框" ), listCard );
    plain->setChecked( false );
    listLayout->addWidget( plain );

    auto* tableCard   = makeCard( content );
    auto* tableLayout = new QVBoxLayout( tableCard );
    tableLayout->setContentsMargins( 18, 16, 18, 16 );
    tableLayout->setSpacing( 10 );
    tableLayout->addWidget( makeTitle( tr( "本周安排" ), 16, tableCard ) );

    auto* table = new QTableWidget( 6, 4, tableCard );
    table->setHorizontalHeaderLabels( { tr( "任务" ), tr( "分类" ), tr( "优先级" ), tr( "状态" ) } );
    table->verticalHeader()->setVisible( false );
    table->verticalHeader()->setDefaultSectionSize( 42 );
    table->horizontalHeader()->setFixedHeight( 40 );
    table->horizontalHeader()->setStretchLastSection( true );
    table->horizontalHeader()->setSectionResizeMode( 0, QHeaderView::Stretch );
    table->setSelectionBehavior( QAbstractItemView::SelectRows );
    table->setSelectionMode( QAbstractItemView::SingleSelection );
    table->setAlternatingRowColors( true );
    table->setShowGrid( false );
    table->setEditTriggers( QAbstractItemView::NoEditTriggers );
    table->setFocusPolicy( Qt::NoFocus );
    const QStringList tasks = {
        tr( "重截 2560×1440" ), tr( "补全 Demo 控件" ), tr( "表格切到内嵌控件" ),
        tr( "关掉更新动态" ),   tr( "浅色暗色对照" ), tr( "收束成片" ),
    };
    const QStringList kinds = { tr( "拍摄" ), tr( "界面" ), tr( "Gallery" ), tr( "拍摄" ), tr( "成片" ), tr( "成片" ) };
    const QStringList levels = { tr( "高" ), tr( "高" ), tr( "中" ), tr( "中" ), tr( "高" ), tr( "低" ) };
    const QStringList states = { tr( "进行中" ), tr( "进行中" ), tr( "待确认" ), tr( "进行中" ), tr( "待确认" ), tr( "稍后" ) };
    for ( int row = 0; row < tasks.size(); ++row )
    {
        table->setItem( row, 0, new QTableWidgetItem( tasks.at( row ) ) );
        table->setItem( row, 1, new QTableWidgetItem( kinds.at( row ) ) );
        table->setItem( row, 2, new QTableWidgetItem( levels.at( row ) ) );
        table->setItem( row, 3, new QTableWidgetItem( states.at( row ) ) );
    }
    table->selectRow( 0 );
    tableLayout->addWidget( table, 1 );

    auto* search = new QLineEdit( tableCard );
    search->setPlaceholderText( tr( "在表格里筛选" ) );
    search->setClearButtonEnabled( true );
    search->addAction( EXFONTICON->getIcon( SegoeIcon::Search, 16 ), QLineEdit::LeadingPosition );
    tableLayout->addWidget( search );

    topRow->addWidget( taskCard, 3 );
    topRow->addWidget( listCard, 3 );
    topRow->addWidget( tableCard, 4 );

    auto* noteCard   = makeCard( content );
    auto* noteLayout = new QVBoxLayout( noteCard );
    noteLayout->setContentsMargins( 18, 14, 18, 14 );
    noteLayout->setSpacing( 8 );
    noteLayout->addWidget( makeTitle( tr( "备注" ), 16, noteCard ) );
    auto* note = new QTextEdit( noteCard );
    note->setPlainText( tr( "同一套界面，只换启动时的 setStyle。windowsvista 是系统样式，FluentUI3 是这套样式引擎。浅色和暗色用同一批控件。" ) );
    note->setFixedHeight( 88 );
    noteLayout->addWidget( note );
    mainLayout->addWidget( noteCard );

    syncAccentButtons();

#if defined( Q_OS_WIN )
    // 暗色模式下启用 Windows 11 原生沉浸式暗色标题栏
    if ( !m_isVista && qApp && qApp->property( "_q_colorscheme" ).toInt() == 1 )
    {
        using DwmSetAttrFn = HRESULT( WINAPI* )( HWND, DWORD, LPCVOID, DWORD );
        QLibrary dwmapi( QStringLiteral( "dwmapi" ) );
        if ( auto fn = reinterpret_cast<DwmSetAttrFn>( dwmapi.resolve( "DwmSetWindowAttribute" ) ) )
        {
            const BOOL useDark = TRUE;
            constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
            fn( reinterpret_cast<HWND>( winId() ), kDwmwaUseImmersiveDarkMode, &useDark, sizeof( useDark ) );
        }
    }
#endif
}

void DemoWindow::applyAccent( const QColor& color )
{
    if ( !qApp )
    {
        return;
    }

    qApp->setProperty( "_q_accent_color", color.isValid() ? QVariant( color ) : QVariant() );
    if ( !m_isVista )
    {
#ifdef Q_OS_WIN
        qApp->setStyle( QStringLiteral( "FluentUI3" ) );
#elif defined( HAS_FLUENTUI3_STYLE_LIB )
        qApp->setStyle( new FluentUI3Style );
#endif
        QFont font = qApp->font();
        font.setPixelSize( 13 );
        font.setFamily( QStringLiteral( "微软雅黑" ) );
        font.setHintingPreference( QFont::PreferNoHinting );
        qApp->setFont( font );
    }
    syncAccentButtons();
    update();
}

void DemoWindow::syncAccentButtons()
{
    QColor current( QStringLiteral( "#0078D4" ) );
    if ( qApp )
    {
        const QVariant v = qApp->property( "_q_accent_color" );
        if ( v.isValid() && v.canConvert<QColor>() )
        {
            const QColor parsed = v.value<QColor>();
            if ( parsed.isValid() )
            {
                current = parsed;
            }
        }
    }

    for ( const auto& item : m_accentButtons )
    {
        QPushButton* btn   = item.first;
        const bool active  = ( item.second.rgb() == current.rgb() );
        btn->setProperty( ButtonAccentStyleProperty, active );
        if ( btn->style() )
        {
            btn->style()->unpolish( btn );
            btn->style()->polish( btn );
        }
        btn->update();
    }
}
