#pragma once

#include "exwidgets_global.h"
#include "exwidgetsmacros.h"

#include <QList>
#include <QScopedPointer>
#include <QWidget>

class QKeyEvent;

class ExPaginationPrivate;

/**
 * @brief 桌面端分页导航控件（继承 QWidget，按 d 指针设计）。
 *
 * 融合 Ant Design / Element Plus / MUI 的标准分页规范，并结合 Qt Widgets 习惯：
 * - 双数据驱动：支持设置 total + pageSize 自动算页数，也支持直接 setPageCount(n)。
 * - MUI 标准页码折叠算法（siblingCount + boundaryCount），点击省略号快跳 ±5 页（悬停变 « / »）。
 * - 使用 QFlags（Features）按需组合页码、总条数、每页条数下拉、快速跳转、首尾页按钮与 Compact 简洁模式。
 * - 提供 paginationChanged(currentPage, pageSize) 聚合信号，切换 pageSize 时避免业务触发两次查询。
 */
class EXWIDGETS_EXPORT ExPagination : public QWidget
{
    Q_OBJECT

public:
    enum Feature
    {
        ShowPager       = 0x01, // 中间页码按钮列表
        ShowTotal       = 0x02, // 数据总条数文本（共 N 条）
        ShowSizeChanger = 0x04, // 每页条数切换下拉框
        ShowQuickJumper = 0x08, // 快速跳转页码输入框
        ShowFirstLast   = 0x10, // 首页 / 尾页按钮
        Compact         = 0x20, // 简洁模式（< 3 / 20 >），隐藏展开页码列表

        DefaultFeatures = ShowPager,
        FullFeatures    = ShowTotal | ShowSizeChanger | ShowFirstLast | ShowPager | ShowQuickJumper
    };
    Q_DECLARE_FLAGS( Features, Feature )
    Q_FLAG( Features )

    // 数据总条数（>= 0）；设置后自动按 pageSize 推导总页数。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, total, total, setTotal, totalChanged )

    // 每页数据条数（>= 1），默认 10。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, pageSize, pageSize, setPageSize, pageSizeChanged )

    // 总页数（>= 1）；直接调用 setPageCount() 切为显式总页数模式（不依赖 total）。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, pageCount, pageCount, setPageCount, pageCountChanged )

    // 当前页码（1-based，范围 1 ~ pageCount），默认 1。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, currentPage, currentPage, setCurrentPage, currentPageChanged )

    // 当前页左右两侧各展示的相邻页数（MUI siblingCount），默认 1。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, siblingCount, siblingCount, setSiblingCount, siblingCountChanged )

    // 首尾两端各固定展示的边界页数（MUI boundaryCount），默认 1。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, boundaryCount, boundaryCount, setBoundaryCount, boundaryCountChanged )

    // 功能模块组合标志，默认 ShowPager。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( ExPagination::Features, features, features, setFeatures, featuresChanged )

    // 仅 1 页时是否自动隐藏整个分页控件，默认 false。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( bool, hideOnSinglePage, hideOnSinglePage, setHideOnSinglePage, hideOnSinglePageChanged )

    explicit ExPagination( QWidget* parent = nullptr );
    ~ExPagination() override;

    // 每页条数下拉选项列表，默认 { 10, 20, 50, 100 }。
    [[nodiscard]] QList<int> pageSizes() const;
    void setPageSizes( const QList<int>& sizes );

    // 当前页数据起始偏移量：(currentPage - 1) * pageSize，便于直接对接 SQL OFFSET 或列表切片。
    [[nodiscard]] int offset() const;

public Q_SLOTS:
    void firstPage();
    void previousPage();
    void nextPage();
    void lastPage();

Q_SIGNALS:
    // 页码或每页条数变化时统一发射一次，避免切 pageSize 引发页码修正时重复查询。
    void paginationChanged( int currentPage, int pageSize );
    void pageSizesChanged( const QList<int>& sizes );

protected:
    void keyPressEvent( QKeyEvent* event ) override;

private:
    Q_DECLARE_PRIVATE( ExPagination )
    QScopedPointer<ExPaginationPrivate> d_ptr;
};

Q_DECLARE_OPERATORS_FOR_FLAGS( ExPagination::Features )
