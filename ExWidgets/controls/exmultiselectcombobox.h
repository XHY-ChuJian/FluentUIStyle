#pragma once

#include "exwidgets_global.h"
#include "exwidgetsmacros.h"

#include <QList>
#include <QScopedPointer>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QWidget>

class QEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;

class ExMultiSelectComboBoxPrivate;

/**
 * @brief 多选标签下拉框（继承 QWidget，按 d 指针设计）。
 *
 * 融合 Ant Design / Element Plus / MUI / Naive UI 的多选标准规范，
 * 并保持与 Qt QComboBox 高度一致的条目管理 API 与 FluentUI3Style 原生外观：
 * - Tags 模式：框内渲染可独立点击 × 移除的胶囊标签，支持响应式（-1）或定额（>=0）溢出折叠为 +N（悬停显示全部已选项 Tooltip）。
 * - Text 模式：逗号拼接文本展示，适合紧凑表单。
 * - 下拉弹窗支持搜索过滤（searchable）、三态全选（selectAllVisible）、一键清空（clearable）与最大选择数限制（maxSelectionCount）。
 */
class EXWIDGETS_EXPORT ExMultiSelectComboBox : public QWidget
{
    Q_OBJECT

public:
    enum DisplayMode
    {
        Tags = 0, // 胶囊芯片标签展示（含单个关闭 × 与 +N 溢出折叠）
        Text      // 分隔符拼接纯文本展示
    };
    Q_ENUM( DisplayMode )

    // 未选中任何项时显示的占位提示文本。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, placeholderText, placeholderText, setPlaceholderText, placeholderTextChanged )

    // 已选项展示方式：默认 Tags。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( DisplayMode, displayMode, displayMode, setDisplayMode, displayModeChanged )

    // Tags 模式下最多直接显示的芯片数量；-1 表示随控件宽度响应式自动折叠（默认 -1），>= 0 为固定上限。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, maxTagCount, maxTagCount, setMaxTagCount, maxTagCountChanged )

    // 最大允许选择的条目数；0 表示不限制（默认 0）。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, maxSelectionCount, maxSelectionCount, setMaxSelectionCount, maxSelectionCountChanged )

    // 下拉弹窗顶部是否显示搜索过滤框，默认 false。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( bool, searchable, isSearchable, setSearchable, searchableChanged )

    // 有选中项且悬停时是否显示右侧一键清除按钮，默认 true。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( bool, clearable, isClearable, setClearable, clearableChanged )

    // 下拉弹窗顶部是否显示三态“全选”栏与已选计数，默认 false。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( bool, selectAllVisible, isSelectAllVisible, setSelectAllVisible, selectAllVisibleChanged )

    // Text 模式下拼接文本的分隔符，默认 ", "。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( QString, separator, separator, setSeparator, separatorChanged )

    // 下拉列表最大同时可见条目数（对齐 QComboBox::maxVisibleItems），默认 8。
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY( int, maxVisibleItems, maxVisibleItems, setMaxVisibleItems, maxVisibleItemsChanged )

    explicit ExMultiSelectComboBox( QWidget* parent = nullptr );
    ~ExMultiSelectComboBox() override;

    // --- 条目管理（对齐 QComboBox 接口风格）---
    void addItem( const QString& text, const QVariant& userData = QVariant() );
    void addItems( const QStringList& texts );
    void insertItem( int index, const QString& text, const QVariant& userData = QVariant() );
    void removeItem( int index );
    void clear();

    [[nodiscard]] int count() const;
    [[nodiscard]] QString itemText( int index ) const;
    void setItemText( int index, const QString& text );
    [[nodiscard]] QVariant itemData( int index ) const;
    void setItemData( int index, const QVariant& data );
    [[nodiscard]] bool isItemEnabled( int index ) const;
    void setItemEnabled( int index, bool enabled );
    [[nodiscard]] int findText( const QString& text, Qt::MatchFlags flags = Qt::MatchExactly ) const;
    [[nodiscard]] int findData( const QVariant& data ) const;

    // --- 多选状态读写 ---
    [[nodiscard]] bool isSelected( int index ) const;
    void setSelected( int index, bool selected );

    [[nodiscard]] QList<int> selectedIndexes() const;
    void setSelectedIndexes( const QList<int>& indexes );

    [[nodiscard]] QStringList selectedTexts() const;
    void setSelectedTexts( const QStringList& texts );

    [[nodiscard]] QVariantList selectedData() const;
    void setSelectedData( const QVariantList& values );

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

public Q_SLOTS:
    void selectAll();
    void clearSelection();
    void showPopup();
    void hidePopup();

Q_SIGNALS:
    void selectionChanged();
    void selectedIndexesChanged( const QList<int>& indexes );
    void selectedTextsChanged( const QStringList& texts );
    void popupAboutToShow();
    void popupAboutToHide();

protected:
    void paintEvent( QPaintEvent* event ) override;
    void mousePressEvent( QMouseEvent* event ) override;
    void mouseMoveEvent( QMouseEvent* event ) override;
    void leaveEvent( QEvent* event ) override;
    void keyPressEvent( QKeyEvent* event ) override;
    void resizeEvent( QResizeEvent* event ) override;
    void changeEvent( QEvent* event ) override;
    bool event( QEvent* event ) override;

private:
    Q_DECLARE_PRIVATE( ExMultiSelectComboBox )
    QScopedPointer<ExMultiSelectComboBoxPrivate> d_ptr;
};
