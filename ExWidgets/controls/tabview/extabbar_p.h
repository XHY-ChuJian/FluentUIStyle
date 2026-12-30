#pragma once

#include "extabanimator_p.h"
#include "extabbar.h"
#include "extablayout_p.h"

#include <QElapsedTimer>
#include <QFont>
#include <QPointF>
#include <QPointer>
#include <QVector>
#include <functional>
#include <optional>

class QContextMenuEvent;
class QDragEnterEvent;
class QDragLeaveEvent;
class QDragMoveEvent;
class QDropEvent;
class QFocusEvent;
class QKeyEvent;
class QMimeData;
class QMouseEvent;
class QTimer;
class QWheelEvent;

class ExTabBarPrivate {
public:
    using HitArea = ExTabBar::HitArea;
    using TabWidthMode = ExTabBar::TabWidthMode;
    using CloseButtonOverlayMode = ExTabBar::CloseButtonOverlayMode;
    using AddButtonMode = ExTabBar::AddButtonMode;

    struct Entry {
        ExTabItem item;
        ExTabAnimatedValue x;
        ExTabAnimatedValue w;
        ExTabAnimatedValue hoverAlpha;
        ExTabAnimatedValue dividerAlpha;
        ExTabAnimatedValue closeHoverAlpha;
        bool fresh = true;
    };

    struct DragState {
        int id = 0;
        qreal startPointerX = 0.0;
        qreal startPointerY = 0.0;
        qreal pointerX = 0.0;
        qreal startScroll = 0.0;
        qreal initialX = 0.0;
        qreal currentX = 0.0;
        qreal draggedW = 0.0;
        QPointF grabOffsetInTab;
        bool active = false;
        QVector<int> originalIds;
    };

    static ExTabBarPrivate *get(ExTabBar *bar) { return bar ? bar->d_func() : nullptr; }
    static const ExTabBarPrivate *get(const ExTabBar *bar) { return bar ? bar->d_func() : nullptr; }

    explicit ExTabBarPrivate(ExTabBar *q);
    ~ExTabBarPrivate();

    void updateFonts();
    ExTabTheme resolveGlobalTheme() const;
    QColor effectiveBarBg() const;
    void applyTheme(const ExTabTheme &theme, bool emitSignal = true);
    void applySystemTheme(bool emitSignal = true);

    int indexOfId(int id) const;
    int insertTab(int index, const ExTabItem &item);
    void removeTab(int index);
    void clearTabs();
    void setCurrentIndex(int index, bool ensureVisible = true);
    void requestCloseTab(int index, bool fromPointer);

    void setHeaderWidget(QWidget *widget);
    void setFooterWidget(QWidget *widget);
    qreal effectiveHeaderWidth() const;
    qreal effectiveFooterWidth() const;
    void positionSlotWidgets();

    qint64 nowMs() const;
    void ensureAnimClockRunning();
    void onAnimTick();
    void syncHeightFromMetrics();
    QVector<ExTabLayoutItemInput> buildLayoutInputs() const;
    void relayout(bool animateItems, bool animateTrack);
    void updateVisualTransitions(bool animate);

    QRectF entryScreenRect(int index) const;
    bool shouldShowCloseButton(int index) const;
    QRectF closeButtonRectFor(int index) const;
    QRectF currentAddGroupRect() const;
    QRectF currentAddButtonRect() const;
    QRectF currentDropdownButtonRect() const;
    int tabIndexAt(const QPoint &pos) const;
    HitArea hitTest(const QPoint &pos) const;
    bool isHighlighted(int index) const;
    bool shouldShowDivider(int index) const;

    bool scrollButtonDisabled(int direction) const;
    void scrollByStep(qreal delta, bool animate, bool smoothDamp = false);
    void ensureTabVisibleById(int id, bool animate = true);
    void stopRepeatScroll();
    void unlockWidth();

    void updateDraggedPosition();
    void finishDrag(bool cancel);
    void onEdgeScrollTick();

    bool takeTabForTransfer(int index, ExTabItem *outItem);
    int insertTabFromTransfer(int index, const ExTabItem &item, bool activate);
    bool isPointInsideTearOutKeepZone(const QPoint &globalPos) const;
    QRect dropZoneLocalRect() const;
    int computeExternalDropIndex(const QPoint &localPos) const;
    void setExternalDropIndicator(int index);
    void setDragTornOutPreview(bool previewing);
    void reanchorLocalDragToCursor(const QPoint &globalPos);
    void releaseRegrabbedMouse();
    void commitPendingDragOrder();
    void clearLocalDragState();

    QMimeData *beginMimeDragSession(int tabIndex, const QPointF &grabOffsetInTab);
    void endMimeDragSession(const QPoint &releaseGlobalPos, bool droppedByAction, bool canceledByEscape);
    void startSystemDrag(int tabIndex, const QPointF &grabOffsetInTab);
    void finishSystemDrag(int dragTabId,
                          const QPointF &grabOffsetInTab,
                          const QPoint &releaseGlobalPos,
                          bool droppedOnBar,
                          bool canceledByEscape,
                          bool rejectedAtTarget,
                          bool closeSourceWindow);

    void handleDragMove(QDragMoveEvent *event, bool resetCache);
    void dragLeave(QDragLeaveEvent *event);
    void drop(QDropEvent *event);

    void updateHover(const QPoint &pos);
    bool mousePress(QMouseEvent *event);
    void mouseMove(QMouseEvent *event);
    bool mouseRelease(QMouseEvent *event);
    void mouseDoubleClick(QMouseEvent *event);
    void enter(const QPoint &pos);
    void leave();
    bool wheel(QWheelEvent *event);
    bool keyPress(QKeyEvent *event);
    bool contextMenu(QContextMenuEvent *event);
    void focusIn(QFocusEvent *event);
    void focusOut();
    bool tooltip(QEvent *event);
    void resize();

    ExTabBar *q_ptr = nullptr;

    ExTabTheme m_theme;
    ExTabTheme m_systemDarkTheme;
    ExTabTheme m_systemLightTheme;
    bool m_followSystemTheme = true;

    ExTabLayoutConfig m_cfg;
    ExTabLayoutResult m_layout;
    bool m_movable = true;
    bool m_canTearOutTabs = false;
    qreal m_tearOutThreshold = 20.0;
    bool m_activateOnInsert = true;
    bool m_dropdownHighlighted = false;

    // 供 ExTabView 绑定所属容器与跨栏页面迁移回调（不依赖 parentWidget）
    QPointer<QObject> m_ownerView;
    std::function<bool(ExTabBar *targetBar, int sourceIndex, int targetIndex, bool isTearOut)> m_transferHook;

    QVector<Entry> m_entries;
    int m_nextId = 1;
    int m_currentId = -1;

    // 在 tabCloseRequested 同步回调期间标记鼠标关闭，用于触发宽度锁定
    int m_pointerCloseGuardId = -1;

    QPointer<QWidget> m_headerWidget;
    QPointer<QWidget> m_footerWidget;

    qreal m_scrollDesired = 0.0;
    ExTabAnimatedValue m_scrollAnim;
    ExTabAnimatedValue m_addGroupXAnim;
    bool m_addGroupInitialized = false;

    QElapsedTimer m_clock;
    QTimer *m_animTimer = nullptr;

    // 连续鼠标关闭时的临时宽度锁定
    bool m_hasLockedWidth = false;
    qreal m_lockedWidth = 0.0;

    int m_hoveredId = -1;
    HitArea m_hoverArea = HitArea::None;
    HitArea m_pressedControl = HitArea::None;
    int m_pressedTabId = -1;
    int m_pressedCloseId = -1;
    bool m_hoveringAddGroup = false;
    bool m_mouseInside = false;
    QPoint m_hoverPos;
    bool m_keyboardFocus = false;

    std::optional<DragState> m_drag;
    bool m_dragTornOutPreview = false;         // 正在执行系统 QDrag
    bool m_regrabbedMouse = false;             // QDrag::cancel() 回到源栏后已重新 grabMouse
    bool m_ignoreNextSyntheticRelease = false; // 绕过 QTBUG-66447 在取消 QDrag 时合成的释放事件
    int m_externalDropIndicatorIndex = -1;
    int m_lastDropCheckIndex = -1;
    bool m_lastDropAllowed = true;
    QTimer *m_edgeTimer = nullptr;

    bool m_repeatActive = false;
    int m_repeatDir = 1;
    QTimer *m_repeatDelay = nullptr;
    QTimer *m_repeatTimer = nullptr;

    QFont m_titleFont;
    QFont m_titleFontActive;
    QFont m_iconFont;
};
