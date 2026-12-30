#pragma once

#include "exwidgets_global.h"
#include "exwidgetsmacros.h"
#include "extabtheme.h"

#include <QScopedPointer>
#include <QWidget>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
class QEnterEvent;
#endif

class ExTabBar;
class ExTabBarPrivate;

// 标签拖出成新窗口时的请求参数
struct EXWIDGETS_EXPORT ExTabTearOutWindowRequest {
    int sourceIndex = -1;
    ExTabItem item;
    QPoint globalPos;
    QSize suggestedWindowSize;
    ExTabBar *targetBar = nullptr; // 输出：新窗口中的目标标签栏，留空则取消
};

// 外部标签拖入热区时的准入参数
struct EXWIDGETS_EXPORT ExTabExternalDropRequest {
    ExTabBar *sourceBar = nullptr;
    int sourceIndex = -1;
    ExTabItem item;
    int dropIndex = -1;
    bool allowDrop = true; // 设为 false 可拒绝合入
};

// WinUI 3 风格自绘标签栏
class EXWIDGETS_EXPORT ExTabBar : public QWidget {
    Q_OBJECT

public:
    enum class TabWidthMode {
        Equal,          // 等宽均分
        SizeToContent,  // 按内容自适应宽度
        Compact         // 非激活标签折叠为图标宽度
    };
    Q_ENUM(TabWidthMode)

    enum class CloseButtonOverlayMode {
        Auto,           // 可关闭标签始终显示关闭按钮
        OnPointerOver   // 仅激活或悬停标签显示关闭按钮
    };
    Q_ENUM(CloseButtonOverlayMode)

    enum class AddButtonMode {
        None,
        Single,         // 单个新建按钮
        Split           // 新建与下拉拆分按钮
    };
    Q_ENUM(AddButtonMode)

    // 命中区域（可用于无边框窗口的 HTCAPTION 判断）
    enum class HitArea {
        None,
        Caption,
        HeaderWidget,
        FooterWidget,
        Tab,
        TabClose,
        ScrollLeft,
        ScrollRight,
        AddButton,
        DropdownButton
    };
    Q_ENUM(HitArea)

    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY(int, currentIndex, currentIndex, setCurrentIndex, currentChanged)
    EXWIDGETS_DECLARE_READONLY_PROPERTY_D_NOTIFY(int, count, count, countChanged)
    EXWIDGETS_DECLARE_PROPERTY_D(TabWidthMode, tabWidthMode, tabWidthMode, setTabWidthMode)
    EXWIDGETS_DECLARE_PROPERTY_D(CloseButtonOverlayMode, closeButtonOverlayMode, closeButtonOverlayMode, setCloseButtonOverlayMode)
    EXWIDGETS_DECLARE_PROPERTY_D(AddButtonMode, addButtonMode, addButtonMode, setAddButtonMode)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, tabsClosable, tabsClosable, setTabsClosable)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, movable, isMovable, setMovable)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, canTearOutTabs, canTearOutTabs, setCanTearOutTabs)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tearOutThreshold, tearOutThreshold, setTearOutThreshold)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, followSystemTheme, followsSystemTheme, setFollowSystemTheme)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, topPadding, topPadding, setTopPadding)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tabHeight, tabHeight, setTabHeight)
    EXWIDGETS_DECLARE_READONLY_PROPERTY_D(qreal, barHeight, barHeight)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tabMinWidth, tabMinWidth, setTabMinWidth)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tabMaxWidth, tabMaxWidth, setTabMaxWidth)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, trackPadding, trackPadding, setTrackPadding)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, minDragSpacerWidth, minDragSpacerWidth, setMinDragSpacerWidth)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tabTopCornerRadius, tabTopCornerRadius, setTabTopCornerRadius)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tabBottomCurveRadius, tabBottomCurveRadius, setTabBottomCurveRadius)

    explicit ExTabBar(QWidget *parent = nullptr);
    ~ExTabBar() override;

    int addTab(const QString &title, const QIcon &icon = QIcon());
    int addTab(const ExTabItem &item);
    int insertTab(int index, const QString &title, const QIcon &icon = QIcon());
    int insertTab(int index, const ExTabItem &item);
    void removeTab(int index);
    void clear();

    void setTabText(int index, const QString &text);
    QString tabText(int index) const;
    void setTabIcon(int index, const QIcon &icon);
    QIcon tabIcon(int index) const;
    void setTabToolTip(int index, const QString &toolTip);
    QString tabToolTip(int index) const;
    void setTabData(int index, const QVariant &data);
    QVariant tabData(int index) const;
    void setTabColor(int index, const QColor &color);
    QColor tabColor(int index) const;
    void setTabClosable(int index, bool closable);
    bool isTabClosable(int index) const;
    void setTabEnabled(int index, bool enabled);
    bool isTabEnabled(int index) const;
    ExTabItem tabItem(int index) const;

    // 弹出下拉菜单期间保持下拉按钮高亮
    void setDropdownHighlighted(bool highlighted);
    bool isDropdownHighlighted() const;

    void setActivateOnInsert(bool activate);
    bool activateOnInsert() const;

    // 前置/后置扩展控件，传 nullptr 移除
    void setTabStripHeader(QWidget *widget);
    QWidget *tabStripHeader() const;

    void setTabStripFooter(QWidget *widget);
    QWidget *tabStripFooter() const;

    // 显式设置主题会关闭跟随系统模式
    void setTheme(const ExTabTheme &theme);
    const ExTabTheme &theme() const;
    QColor effectiveBarBg() const;

    void setThemePreset(ExTabTheme::Preset preset);
    void setSystemThemePair(const ExTabTheme &darkTheme, const ExTabTheme &lightTheme);

    HitArea hitTest(const QPoint &pos) const;
    int tabAt(const QPoint &pos) const;
    QRectF tabRect(int index) const;
    QRectF addButtonRect() const;
    QRectF dropdownButtonRect() const;
    bool isOverflowing() const;
    void ensureTabVisible(int index);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void tabCloseRequested(int index); // 需由外部调用 removeTab() 实际移除
    void tabMoved(int from, int to);
    void newTabRequested();
    void dropdownRequested(const QPoint &globalAnchorPos);
    void tabContextMenuRequested(int index, const QPoint &globalPos);
    void captionDoubleClicked();
    void lastTabClosed();
    void themeChanged(const ExTabTheme &theme);

    void tabTearOutWindowRequested(ExTabTearOutWindowRequest *request);
    void tabTornOut(int sourceIndex, ExTabBar *targetBar, int targetIndex);
    void externalTabDropping(ExTabExternalDropRequest *request);
    void externalTabDropped(ExTabBar *sourceBar, int sourceIndex, int dropIndex);

protected:
    void changeEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent *event) override;
#else
    void enterEvent(QEvent *event) override;
#endif
    void leaveEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    bool event(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    friend class ExTabBarPrivate;
    Q_DECLARE_PRIVATE(ExTabBar)
    Q_DISABLE_COPY(ExTabBar)
    QScopedPointer<ExTabBarPrivate> d_ptr;
};
