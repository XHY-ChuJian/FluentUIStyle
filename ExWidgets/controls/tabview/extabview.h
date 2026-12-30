#pragma once

#include "exwidgets_global.h"
#include "exwidgetsmacros.h"
#include "extabbar.h"

#include <QScopedPointer>

class QStackedWidget;
class ExTabView;
class ExTabViewPrivate;

// 标签拖出成新窗口时的请求参数
struct EXWIDGETS_EXPORT ExTabViewTearOutWindowRequest {
    int sourceIndex = -1;
    QWidget *page = nullptr;
    ExTabItem item;
    QPoint globalPos;
    QSize suggestedWindowSize;
    ExTabView *targetTabView = nullptr; // 输出：新窗口中的目标容器，留空则取消
};

// 外部标签拖入热区时的准入参数
struct EXWIDGETS_EXPORT ExTabViewExternalDropRequest {
    ExTabView *sourceTabView = nullptr;
    int sourceIndex = -1;
    QWidget *page = nullptr;
    ExTabItem item;
    int dropIndex = -1;
    bool allowDrop = true; // 设为 false 可拒绝合入
};

// 组合 ExTabBar 与 QStackedWidget 的标签页容器
class EXWIDGETS_EXPORT ExTabView : public QWidget {
    Q_OBJECT

public:
    using TabWidthMode = ExTabBar::TabWidthMode;
    using CloseButtonOverlayMode = ExTabBar::CloseButtonOverlayMode;
    using AddButtonMode = ExTabBar::AddButtonMode;
    using HitArea = ExTabBar::HitArea;

    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY(int, currentIndex, currentIndex, setCurrentIndex, currentChanged)
    EXWIDGETS_DECLARE_READONLY_PROPERTY_D_NOTIFY(int, count, count, countChanged)
    EXWIDGETS_DECLARE_PROPERTY_D(ExTabBar::TabWidthMode, tabWidthMode, tabWidthMode, setTabWidthMode)
    EXWIDGETS_DECLARE_PROPERTY_D(ExTabBar::CloseButtonOverlayMode, closeButtonOverlayMode, closeButtonOverlayMode, setCloseButtonOverlayMode)
    EXWIDGETS_DECLARE_PROPERTY_D(ExTabBar::AddButtonMode, addButtonMode, addButtonMode, setAddButtonMode)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, tabsClosable, tabsClosable, setTabsClosable)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, movable, isMovable, setMovable)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, canTearOutTabs, canTearOutTabs, setCanTearOutTabs)
    EXWIDGETS_DECLARE_PROPERTY_D(qreal, tearOutThreshold, tearOutThreshold, setTearOutThreshold)
    EXWIDGETS_DECLARE_PROPERTY_D(bool, autoDeletePages, autoDeletePages, setAutoDeletePages)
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

    explicit ExTabView(QWidget *parent = nullptr);
    ~ExTabView() override;

    int addTab(QWidget *page, const QString &label);
    int addTab(QWidget *page, const QIcon &icon, const QString &label);
    int addTab(QWidget *page, const ExTabItem &item);

    int insertTab(int index, QWidget *page, const QString &label);
    int insertTab(int index, QWidget *page, const QIcon &icon, const QString &label);
    // 若 page 已在容器中则移至目标位置；page 为 nullptr 时返回 -1
    int insertTab(int index, QWidget *page, const ExTabItem &item);
    void removeTab(int index);
    // 摘除标签并返回页面，不销毁 page，也不发射 lastTabClosed
    QWidget *takeTab(int index, ExTabItem *outItem = nullptr);

    QWidget *currentWidget() const;
    QWidget *widget(int index) const;
    int indexOf(QWidget *page) const;

    QString tabText(int index) const;
    void setTabText(int index, const QString &text);
    QIcon tabIcon(int index) const;
    void setTabIcon(int index, const QIcon &icon);
    QString tabToolTip(int index) const;
    void setTabToolTip(int index, const QString &toolTip);
    QVariant tabData(int index) const;
    void setTabData(int index, const QVariant &data);
    QColor tabColor(int index) const;
    void setTabColor(int index, const QColor &color);
    bool isTabClosable(int index) const;
    void setTabClosable(int index, bool closable);
    bool isTabEnabled(int index) const;
    void setTabEnabled(int index, bool enabled);
    ExTabItem tabItem(int index) const;

    void setDropdownHighlighted(bool highlighted);
    bool isDropdownHighlighted() const;

    void setActivateOnInsert(bool activate);
    bool activateOnInsert() const;

    void setTabStripHeader(QWidget *widget);
    QWidget *tabStripHeader() const;
    void setTabStripFooter(QWidget *widget);
    QWidget *tabStripFooter() const;

    void setTheme(const ExTabTheme &theme);
    const ExTabTheme &theme() const;
    void setThemePreset(ExTabTheme::Preset preset);
    void setSystemThemePair(const ExTabTheme &darkTheme, const ExTabTheme &lightTheme);

    ExTabBar *tabBar() const;
    // 将内部 ExTabBar 从布局中移出供外部自定义标题栏托管，仍保留页面同步与跨窗迁移关联
    ExTabBar *takeTabBar();
    QStackedWidget *stackedWidget() const;
    HitArea hitTest(const QPoint &pos) const;

public Q_SLOTS:
    void setCurrentWidget(QWidget *page);
    void clear();

Q_SIGNALS:
    void tabCloseRequested(int index);
    void tabMoved(int from, int to);
    void newTabRequested();
    void dropdownRequested(const QPoint &globalAnchorPos);
    void tabContextMenuRequested(int index, const QPoint &globalPos);
    void captionDoubleClicked();
    void lastTabClosed();
    void themeChanged(const ExTabTheme &theme);

    void tearOutWindowRequested(ExTabViewTearOutWindowRequest *request);
    void tabTornOut(QWidget *page, ExTabView *targetTabView, int targetIndex);
    void externalTabDropping(ExTabViewExternalDropRequest *request);
    void externalTabDropped(QWidget *page, ExTabView *sourceTabView, int dropIndex);

private:
    friend class ExTabViewPrivate;
    Q_DECLARE_PRIVATE(ExTabView)
    Q_DISABLE_COPY(ExTabView)
    QScopedPointer<ExTabViewPrivate> d_ptr;
};
