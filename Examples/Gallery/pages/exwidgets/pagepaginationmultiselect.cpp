#include "pagepaginationmultiselect.h"

#include <exmultiselectcombobox.h>
#include <expagination.h>

#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace
{

QWidget* makeCard( QWidget* parent )
{
    auto* card = new QWidget( parent );
    card->setProperty( "isCard", true );
    card->setAttribute( Qt::WA_StyledBackground, true );
    return card;
}

QLabel* makeSectionTitle( const QString& text, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    QFont font = label->font();
    font.setBold( true );
    font.setPixelSize( 14 );
    label->setFont( font );
    return label;
}

QLabel* makeDescriptionLabel( const QString& text, QWidget* parent )
{
    auto* label = new QLabel( text, parent );
    label->setWordWrap( true );
    QPalette pal = label->palette();
    pal.setColor( QPalette::WindowText, pal.color( QPalette::Mid ) );
    label->setPalette( pal );
    return label;
}

} // namespace

PagePaginationMultiSelect::PagePaginationMultiSelect( QWidget* parent )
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

    auto* pageTitle = new QLabel( tr( "分页 / 多选下拉框" ), content );
    QFont titleFont = pageTitle->font();
    titleFont.setPointSize( 16 );
    titleFont.setBold( true );
    pageTitle->setFont( titleFont );
    mainLayout->addWidget( pageTitle );
    mainLayout->addWidget( makeDescriptionLabel( tr( "分页导航与多选标签下拉框。" ), content ) );

    // =========================================================================
    // 卡片 1：ExPagination（标准 / 完整功能 / 简洁模式）
    // =========================================================================
    auto* pagerCard = makeCard( content );
    auto* pagerLayout = new QVBoxLayout( pagerCard );
    pagerLayout->setContentsMargins( 16, 16, 16, 16 );
    pagerLayout->setSpacing( 14 );
    pagerLayout->addWidget( makeSectionTitle( tr( "ExPagination" ), pagerCard ) );
    pagerLayout->addWidget( makeDescriptionLabel(
        tr( "完整分页、基础页码与简洁模式。" ),
        pagerCard ) );

    auto* pagerStatus = new QLabel( pagerCard );

    // 1.1 完整功能模式（总条数 + 每页条数 + 首尾页 + 页码 + 快速跳转）
    auto* fullPager = new ExPagination( pagerCard );
    connect( fullPager, &ExPagination::paginationChanged, this, [fullPager, pagerStatus]( int page, int size )
             {
                 pagerStatus->setText( tr( "第 %1 / %2 页，每页 %3 条，offset = %4" )
                                           .arg( page )
                                           .arg( fullPager->pageCount() )
                                           .arg( size )
                                           .arg( fullPager->offset() ) );
             } );
    fullPager->setTotal( 420 );
    fullPager->setPageSize( 20 );
    fullPager->setCurrentPage( 5 );
    fullPager->setFeatures( ExPagination::FullFeatures );
    pagerLayout->addWidget( fullPager );
    pagerLayout->addWidget( pagerStatus );

    // 1.2 基础页码模式与简洁模式并排对比
    auto* subPagerRow = new QHBoxLayout();
    subPagerRow->setSpacing( 24 );

    auto* basicPager = new ExPagination( pagerCard );
    basicPager->setPageCount( 18 );
    basicPager->setCurrentPage( 9 );
    subPagerRow->addWidget( basicPager );

    auto* compactPager = new ExPagination( pagerCard );
    compactPager->setPageCount( 24 );
    compactPager->setCurrentPage( 3 );
    compactPager->setFeatures( ExPagination::Compact | ExPagination::ShowFirstLast );
    subPagerRow->addWidget( compactPager );
    subPagerRow->addStretch();
    pagerLayout->addLayout( subPagerRow );

    mainLayout->addWidget( pagerCard );

    // =========================================================================
    // 卡片 2：ExMultiSelectComboBox（响应式标签 / 搜索+全选 / 数量上限 / 文本模式）
    // =========================================================================
    auto* multiCard = makeCard( content );
    auto* multiLayout = new QVBoxLayout( multiCard );
    multiLayout->setContentsMargins( 16, 16, 16, 16 );
    multiLayout->setSpacing( 12 );
    multiLayout->addWidget( makeSectionTitle( tr( "ExMultiSelectComboBox" ), multiCard ) );
    multiLayout->addWidget( makeDescriptionLabel(
        tr( "支持胶囊标签、搜索、全选和文本模式。" ),
        multiCard ) );

    auto* multiStatus = new QLabel( tr( "已选：-" ), multiCard );
    multiStatus->setWordWrap( true );

    auto* form = new QFormLayout();
    form->setHorizontalSpacing( 16 );
    form->setVerticalSpacing( 12 );

    const QStringList frameworks = {
        QStringLiteral( "Qt Widgets" ),
        QStringLiteral( "FluentUI3" ),
        QStringLiteral( "C++17" ),
        QStringLiteral( "CMake" ),
        QStringLiteral( "WinUI 3" ),
        QStringLiteral( "Direct2D" ),
        QStringLiteral( "OpenGL" ),
        QStringLiteral( "Vulkan" ),
        QStringLiteral( "SQLite" ),
        QStringLiteral( "WebSocket" )
    };

    // 2.1 响应式标签 + 搜索 + 三态全选
    auto* fullMulti = new ExMultiSelectComboBox( multiCard );
    fullMulti->setMinimumWidth( 320 );
    fullMulti->setPlaceholderText( tr( "请选择..." ) );
    fullMulti->setSearchable( true );
    fullMulti->setSelectAllVisible( true );
    fullMulti->addItems( frameworks );
    connect( fullMulti, &ExMultiSelectComboBox::selectedTextsChanged, this, [multiStatus]( const QStringList& texts )
             {
                 multiStatus->setText( tr( "已选（%1）：%2" )
                                           .arg( texts.size() )
                                           .arg( texts.isEmpty() ? tr( "无" ) : texts.join( QStringLiteral( "、" ) ) ) );
             } );
    fullMulti->setSelectedIndexes( { 0, 1, 2, 4 } );
    form->addRow( tr( "标签 + 搜索全选：" ), fullMulti );

    // 2.2 固定最多显示 2 个标签 + 最多选择 3 项上限
    auto* limitedMulti = new ExMultiSelectComboBox( multiCard );
    limitedMulti->setMinimumWidth( 320 );
    limitedMulti->setPlaceholderText( tr( "最多选 3 项..." ) );
    limitedMulti->setMaxTagCount( 2 );
    limitedMulti->setMaxSelectionCount( 3 );
    limitedMulti->addItems( { tr( "紧急" ), tr( "界面优化" ), tr( "新控件" ), tr( "性能" ), tr( "文档" ) } );
    limitedMulti->setSelectedIndexes( { 1, 2, 3 } );
    form->addRow( tr( "最多选 3 项：" ), limitedMulti );

    // 2.3 紧凑纯文本拼接模式
    auto* textMulti = new ExMultiSelectComboBox( multiCard );
    textMulti->setMinimumWidth( 320 );
    textMulti->setDisplayMode( ExMultiSelectComboBox::Text );
    textMulti->setPlaceholderText( tr( "请选择格式..." ) );
    textMulti->addItems( { QStringLiteral( "PNG" ), QStringLiteral( "SVG" ), QStringLiteral( "PDF" ), QStringLiteral( "JSON" ) } );
    textMulti->setSelectedIndexes( { 0, 2 } );
    form->addRow( tr( "文本模式：" ), textMulti );

    multiLayout->addLayout( form );
    multiLayout->addWidget( multiStatus );
    mainLayout->addWidget( multiCard );

    mainLayout->addStretch();
    scrollArea->setWidget( content );
}
