#include "extabbar.h"
#include "extabbar_p.h"
#include "extabpainter_p.h"
#include "exfonticon.h"

#include <QApplication>
#include <QByteArray>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDataStream>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QDynamicPropertyChangeEvent>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHelpEvent>
#include <QIODevice>
#include <QKeyEvent>
#include <QLayout>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QScreen>
#include <QStyleHints>
#include <QTimer>
#include <QToolTip>
#include <QWheelEvent>
#include <QWindow>
#include <QtMath>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QEnterEvent>
#endif

#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

constexpr qreal kDragThresholdPx       = 4.0;
constexpr qreal kScrollStepPx          = 188.0;
constexpr qreal kRepeatScrollStepPx    = 141.0;
constexpr int kRepeatDelayMs           = 360;
constexpr int kRepeatIntervalMs        = 110;
constexpr qreal kEdgeScrollZonePx      = 28.0;
constexpr qreal kEdgeScrollSpeedPx     = 8.0;
constexpr int kEdgeTimerMs             = 16;

constexpr int kAnimTickMs              = 16;
constexpr int kLayoutAnimMs            = 160;
constexpr int kStateAnimMs             = 100;
constexpr int kCloseHoverAnimMs        = 90;
constexpr qreal kWheelDampTauMs        = 55.0;

template <typename Container>
void moveItem(Container &c, int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= c.size() || to >= c.size())
        return;
    if (from < to)
        std::rotate(c.begin() + from, c.begin() + from + 1, c.begin() + to + 1);
    else
        std::rotate(c.begin() + to, c.begin() + from, c.begin() + from + 1);
}

inline QPoint eventPos(const QMouseEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position().toPoint();
#else
    return e->pos();
#endif
}

inline QPoint eventGlobalPos(const QMouseEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->globalPosition().toPoint();
#else
    return e->globalPos();
#endif
}

inline QPoint dropEventPos(const QDropEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position().toPoint();
#else
    return e->pos();
#endif
}

bool hasFontFamily(const QString &family)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return QFontDatabase::hasFamily(family);
#else
    return QFontDatabase().families().contains(family);
#endif
}

int preferredAnimIntervalMs(const QWidget *w)
{
    qreal hz = 60.0;
    QScreen *scr = nullptr;
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    if (w)
        scr = w->screen();
#else
    if (w && w->window() && w->window()->windowHandle())
        scr = w->window()->windowHandle()->screen();
#endif
    if (!scr)
        scr = QGuiApplication::primaryScreen();
    if (scr)
        hz = scr->refreshRate();
    hz = qBound<qreal>(60.0, hz, 240.0);
    return qMax(4, qFloor(1000.0 / hz));
}

inline qreal clampReal(qreal v, qreal lo, qreal hi)
{
    return qMax(lo, qMin(hi, v));
}

QPoint computeBarOffsetInWindowFrame(const ExTabBar *bar,
                                     const QWidget *win,
                                     const QPoint &fallbackOffset)
{
    if (!bar || !win)
        return fallbackOffset;
    const QPoint measured = bar->mapToGlobal(QPoint(0, 0)) - win->frameGeometry().topLeft();
    // 首次 show 的带原生边框窗口可能尚未获取最终 frameGeometry，回退使用参考偏移
    const bool hasNativeFrame = !(win->windowFlags() & Qt::FramelessWindowHint);
    if (hasNativeFrame && win->frameGeometry() == win->geometry() && !fallbackOffset.isNull())
        return fallbackOffset;
    return measured;
}

// 进程内当前活跃的标签 QDrag 上下文
struct ActiveTabDragContext {
    quint64 token = 0;
    QPointer<ExTabBar> sourceBar;
    int draggedTabId = -1;
    QPointF grabOffsetInTab;
    bool droppedOnTabBar = false;
    bool returnedToSourceBar = false;
    bool closeSourceWindowAfterExec = false;
    bool rejectedByTargetBar = false;
    QPointer<ExTabBar> lastRejectedBar;

    bool isValid() const
    {
        return token != 0 && !sourceBar.isNull() && draggedTabId >= 0;
    }

    void reset()
    {
        token = 0;
        sourceBar.clear();
        draggedTabId = -1;
        grabOffsetInTab = {};
        droppedOnTabBar = false;
        returnedToSourceBar = false;
        closeSourceWindowAfterExec = false;
        rejectedByTargetBar = false;
        lastRejectedBar.clear();
    }
};

ActiveTabDragContext &activeTabDragContext()
{
    static ActiveTabDragContext s_ctx;
    return s_ctx;
}

quint64 nextDragToken()
{
    static quint64 s_seq = 1;
    return s_seq++;
}

QString tabDragMimeType()
{
    return QStringLiteral("application/x-extabbar-tab");
}

QMimeData *createTabDragMimeData(quint64 token)
{
    auto *mime = new QMimeData;
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out << static_cast<qint64>(QCoreApplication::applicationPid()) << token;
    mime->setData(tabDragMimeType(), payload);
    return mime;
}

bool matchesActiveTabDragMime(const QMimeData *mime)
{
    const auto &ctx = activeTabDragContext();
    if (!mime || !ctx.isValid() || !mime->hasFormat(tabDragMimeType()))
        return false;

    const QByteArray payload = mime->data(tabDragMimeType());
    QDataStream in(payload);
    qint64 pid = 0;
    quint64 token = 0;
    in >> pid >> token;
    if (in.status() != QDataStream::Ok)
        return false;
    return pid == static_cast<qint64>(QCoreApplication::applicationPid()) && token == ctx.token;
}

bool transferTabBetweenBars(ExTabBar *srcBar,
                            int srcIndex,
                            ExTabBar *dstBar,
                            int dstIndex,
                            bool isTearOut)
{
    if (!srcBar || !dstBar || srcBar == dstBar)
        return false;

    ExTabBarPrivate *srcD = ExTabBarPrivate::get(srcBar);
    ExTabBarPrivate *dstD = ExTabBarPrivate::get(dstBar);
    if (srcIndex < 0 || srcIndex >= srcD->m_entries.size())
        return false;

    if (srcD->m_transferHook && srcD->m_transferHook(dstBar, srcIndex, dstIndex, isTearOut))
        return true;

    ExTabItem item;
    if (!srcD->takeTabForTransfer(srcIndex, &item))
        return false;
    dstD->insertTabFromTransfer(dstIndex, item, true);
    return true;
}

void anchorWindowToCursor(ExTabBar *bar,
                          QWidget *win,
                          int tabIndex,
                          const QPoint &globalPos,
                          const QPointF &grabOffset,
                          const QPoint &fallbackFrameToBar)
{
    const QRectF tabR = bar->tabRect(tabIndex);
    const qreal tabW = tabR.width() > 1.0 ? tabR.width() : bar->tabMinWidth();
    const qreal tabH = tabR.height() > 1.0 ? tabR.height() : bar->tabHeight();
    const qreal ax = clampReal(grabOffset.x(), 8.0, qMax<qreal>(8.0, tabW - 8.0));
    const qreal ay = clampReal(grabOffset.y(), 4.0, qMax<qreal>(4.0, tabH - 4.0));
    const QPoint barInFrame = computeBarOffsetInWindowFrame(bar, win, fallbackFrameToBar);
    const QPoint anchorInFrame = barInFrame + tabR.topLeft().toPoint() + QPoint(qRound(ax), qRound(ay));
    win->move(globalPos - anchorInFrame);
}

bool isLeftMouseButtonPhysicallyDown()
{
#ifdef Q_OS_WIN
    return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
#else
    return (QGuiApplication::mouseButtons() & Qt::LeftButton) != 0;
#endif
}

bool isDragCanceledByEscape()
{
    // Windows 下按 Esc 取消 DoDragDrop 时，左键往往尚未抬起或 Esc 仍处于按下态
    if (isLeftMouseButtonPhysicallyDown())
        return true;
#ifdef Q_OS_WIN
    if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
        return true;
#endif
    return false;
}

} // namespace

ExTabBar::ExTabBar(QWidget *parent)
    : QWidget(parent)
    , d_ptr(new ExTabBarPrivate(this))
{
}

ExTabBar::~ExTabBar() = default;

int ExTabBar::addTab(const QString &title, const QIcon &icon)
{
    ExTabItem item;
    item.title = title;
    item.icon = icon;
    return addTab(item);
}

int ExTabBar::addTab(const ExTabItem &item)
{
    Q_D(ExTabBar);
    return d->insertTab(static_cast<int>(d->m_entries.size()), item);
}

int ExTabBar::insertTab(int index, const QString &title, const QIcon &icon)
{
    ExTabItem item;
    item.title = title;
    item.icon = icon;
    return insertTab(index, item);
}

int ExTabBar::insertTab(int index, const ExTabItem &item)
{
    Q_D(ExTabBar);
    return d->insertTab(index, item);
}

void ExTabBar::removeTab(int index)
{
    Q_D(ExTabBar);
    d->removeTab(index);
}

void ExTabBar::clear()
{
    Q_D(ExTabBar);
    d->clearTabs();
}

int ExTabBar::count() const
{
    Q_D(const ExTabBar);
    return static_cast<int>(d->m_entries.size());
}

int ExTabBar::currentIndex() const
{
    Q_D(const ExTabBar);
    return d->indexOfId(d->m_currentId);
}

void ExTabBar::setCurrentIndex(int index)
{
    Q_D(ExTabBar);
    d->setCurrentIndex(index, true);
}

void ExTabBar::setTabText(int index, const QString &text)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    if (d->m_entries[index].item.title == text)
        return;
    d->m_entries[index].item.title = text;
    if (d->m_cfg.widthMode == TabWidthMode::SizeToContent)
        d->relayout(true, true);
    else
        update();
}

QString ExTabBar::tabText(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->m_entries[index].item.title;
}

void ExTabBar::setTabIcon(int index, const QIcon &icon)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    const bool hadIcon = !d->m_entries[index].item.icon.isNull();
    d->m_entries[index].item.icon = icon;
    const bool hasIcon = !icon.isNull();
    if (hadIcon != hasIcon && d->m_cfg.widthMode != TabWidthMode::Equal)
        d->relayout(true, true);
    else
        update();
}

QIcon ExTabBar::tabIcon(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->m_entries[index].item.icon;
}

void ExTabBar::setTabToolTip(int index, const QString &toolTip)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    d->m_entries[index].item.toolTip = toolTip;
}

QString ExTabBar::tabToolTip(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->m_entries[index].item.toolTip;
}

void ExTabBar::setTabData(int index, const QVariant &data)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    d->m_entries[index].item.userData = data;
}

QVariant ExTabBar::tabData(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->m_entries[index].item.userData;
}

void ExTabBar::setTabColor(int index, const QColor &color)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    if (d->m_entries[index].item.tabColor == color)
        return;
    d->m_entries[index].item.tabColor = color;
    update();
}

QColor ExTabBar::tabColor(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->m_entries[index].item.tabColor;
}

void ExTabBar::setTabClosable(int index, bool closable)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    if (d->m_entries[index].item.closable == closable)
        return;
    d->m_entries[index].item.closable = closable;
    if (!closable && d->m_pressedCloseId == d->m_entries[index].item.id) {
        d->m_pressedCloseId = -1;
        if (d->m_pressedControl == HitArea::TabClose)
            d->m_pressedControl = HitArea::None;
    }
    if (d->m_cfg.widthMode == TabWidthMode::SizeToContent)
        d->relayout(true, true);
    else
        update();
}

bool ExTabBar::isTabClosable(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return false;
    return d->m_entries[index].item.closable;
}

void ExTabBar::setTabEnabled(int index, bool enabled)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    if (d->m_entries[index].item.enabled == enabled)
        return;
    d->m_entries[index].item.enabled = enabled;
    update();
}

bool ExTabBar::isTabEnabled(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return false;
    return d->m_entries[index].item.enabled;
}

ExTabItem ExTabBar::tabItem(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->m_entries[index].item;
}

void ExTabBar::setTabWidthMode(TabWidthMode mode)
{
    Q_D(ExTabBar);
    if (d->m_cfg.widthMode == mode)
        return;
    d->m_cfg.widthMode = mode;
    d->m_hasLockedWidth = false;
    if (d->m_currentId >= 0)
        d->ensureTabVisibleById(d->m_currentId, true);
    d->relayout(true, true);
}

ExTabBar::TabWidthMode ExTabBar::tabWidthMode() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.widthMode;
}

void ExTabBar::setCloseButtonOverlayMode(CloseButtonOverlayMode mode)
{
    Q_D(ExTabBar);
    if (d->m_cfg.closeOverlayMode == mode)
        return;
    d->m_cfg.closeOverlayMode = mode;
    update();
}

ExTabBar::CloseButtonOverlayMode ExTabBar::closeButtonOverlayMode() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.closeOverlayMode;
}

void ExTabBar::setAddButtonMode(AddButtonMode mode)
{
    Q_D(ExTabBar);
    if (d->m_cfg.addButtonMode == mode)
        return;
    d->m_cfg.addButtonMode = mode;
    if (mode != AddButtonMode::Split)
        d->m_dropdownHighlighted = false;
    d->relayout(true, true);
}

ExTabBar::AddButtonMode ExTabBar::addButtonMode() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.addButtonMode;
}

void ExTabBar::setDropdownHighlighted(bool highlighted)
{
    Q_D(ExTabBar);
    if (d->m_dropdownHighlighted == highlighted)
        return;
    d->m_dropdownHighlighted = highlighted;
    update();
}

bool ExTabBar::isDropdownHighlighted() const
{
    Q_D(const ExTabBar);
    return d->m_dropdownHighlighted;
}

void ExTabBar::setTabsClosable(bool closable)
{
    Q_D(ExTabBar);
    if (d->m_cfg.tabsClosable == closable)
        return;
    d->m_cfg.tabsClosable = closable;
    if (!closable) {
        d->m_pressedCloseId = -1;
        if (d->m_pressedControl == HitArea::TabClose)
            d->m_pressedControl = HitArea::None;
    }
    if (d->m_cfg.widthMode == TabWidthMode::SizeToContent)
        d->relayout(true, true);
    else
        update();
}

bool ExTabBar::tabsClosable() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.tabsClosable;
}

void ExTabBar::setMovable(bool movable)
{
    Q_D(ExTabBar);
    if (d->m_movable == movable)
        return;
    d->m_movable = movable;
    if (!movable && d->m_drag)
        d->finishDrag(true);
}

bool ExTabBar::isMovable() const
{
    Q_D(const ExTabBar);
    return d->m_movable;
}

void ExTabBar::setCanTearOutTabs(bool enabled)
{
    Q_D(ExTabBar);
    if (d->m_canTearOutTabs == enabled)
        return;
    d->m_canTearOutTabs = enabled;
    setAcceptDrops(enabled);
}

bool ExTabBar::canTearOutTabs() const
{
    Q_D(const ExTabBar);
    return d->m_canTearOutTabs;
}

void ExTabBar::setTearOutThreshold(qreal threshold)
{
    Q_D(ExTabBar);
    d->m_tearOutThreshold = clampReal(threshold, 0.0, 120.0);
}

qreal ExTabBar::tearOutThreshold() const
{
    Q_D(const ExTabBar);
    return d->m_tearOutThreshold;
}

void ExTabBar::setActivateOnInsert(bool activate)
{
    Q_D(ExTabBar);
    d->m_activateOnInsert = activate;
}

bool ExTabBar::activateOnInsert() const
{
    Q_D(const ExTabBar);
    return d->m_activateOnInsert;
}

void ExTabBar::setTopPadding(qreal padding)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(padding, 0.0, 32.0);
    if (qFuzzyCompare(v, d->m_cfg.topPadding))
        return;
    d->m_cfg.topPadding = v;
    d->syncHeightFromMetrics();
}

qreal ExTabBar::topPadding() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.topPadding;
}

void ExTabBar::setTabHeight(qreal height)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(height, 24.0, 64.0);
    if (qFuzzyCompare(v, d->m_cfg.tabHeight))
        return;
    d->m_cfg.tabHeight = v;
    d->syncHeightFromMetrics();
}

qreal ExTabBar::tabHeight() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.tabHeight;
}

qreal ExTabBar::barHeight() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.barHeight();
}

void ExTabBar::setTabMinWidth(qreal width)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(width, 48.0, d->m_cfg.tabMaxWidth);
    if (qFuzzyCompare(v, d->m_cfg.tabMinWidth))
        return;
    d->m_cfg.tabMinWidth = v;
    d->m_hasLockedWidth = false;
    d->relayout(true, true);
}

qreal ExTabBar::tabMinWidth() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.tabMinWidth;
}

void ExTabBar::setTabMaxWidth(qreal width)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(width, d->m_cfg.tabMinWidth, 800.0);
    if (qFuzzyCompare(v, d->m_cfg.tabMaxWidth))
        return;
    d->m_cfg.tabMaxWidth = v;
    d->m_hasLockedWidth = false;
    d->relayout(true, true);
}

qreal ExTabBar::tabMaxWidth() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.tabMaxWidth;
}

void ExTabBar::setTrackPadding(qreal padding)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(padding, 0.0, 24.0);
    if (qFuzzyCompare(v, d->m_cfg.trackPadding))
        return;
    d->m_cfg.trackPadding = v;
    d->m_hasLockedWidth = false;
    d->relayout(true, true);
}

qreal ExTabBar::trackPadding() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.trackPadding;
}

void ExTabBar::setMinDragSpacerWidth(qreal width)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(width, 0.0, 400.0);
    if (qFuzzyCompare(v, d->m_cfg.minDragSpacerWidth))
        return;
    d->m_cfg.minDragSpacerWidth = v;
    d->m_hasLockedWidth = false;
    d->relayout(true, true);
}

qreal ExTabBar::minDragSpacerWidth() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.minDragSpacerWidth;
}

void ExTabBar::setTabTopCornerRadius(qreal radius)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(radius, 0.0, 16.0);
    if (qFuzzyCompare(v, d->m_cfg.topCornerRadius))
        return;
    d->m_cfg.topCornerRadius = v;
    update();
}

qreal ExTabBar::tabTopCornerRadius() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.topCornerRadius;
}

void ExTabBar::setTabBottomCurveRadius(qreal radius)
{
    Q_D(ExTabBar);
    const qreal v = clampReal(radius, 0.0, 12.0);
    if (qFuzzyCompare(v, d->m_cfg.bottomCurveRadius))
        return;
    d->m_cfg.bottomCurveRadius = v;
    update();
}

qreal ExTabBar::tabBottomCurveRadius() const
{
    Q_D(const ExTabBar);
    return d->m_cfg.bottomCurveRadius;
}

void ExTabBar::setTabStripHeader(QWidget *widget)
{
    Q_D(ExTabBar);
    d->setHeaderWidget(widget);
}

QWidget *ExTabBar::tabStripHeader() const
{
    Q_D(const ExTabBar);
    return d->m_headerWidget;
}

void ExTabBar::setTabStripFooter(QWidget *widget)
{
    Q_D(ExTabBar);
    d->setFooterWidget(widget);
}

QWidget *ExTabBar::tabStripFooter() const
{
    Q_D(const ExTabBar);
    return d->m_footerWidget;
}

void ExTabBar::setTheme(const ExTabTheme &theme)
{
    Q_D(ExTabBar);
    d->m_followSystemTheme = false;
    d->applyTheme(theme, true);
}

const ExTabTheme &ExTabBar::theme() const
{
    Q_D(const ExTabBar);
    return d->m_theme;
}

QColor ExTabBar::effectiveBarBg() const
{
    Q_D(const ExTabBar);
    return d->effectiveBarBg();
}

void ExTabBar::setThemePreset(ExTabTheme::Preset preset)
{
    switch (preset) {
    case ExTabTheme::Preset::Dark:
        setTheme(ExTabTheme::terminalDark());
        break;
    case ExTabTheme::Preset::Light:
        setTheme(ExTabTheme::terminalLight());
        break;
    case ExTabTheme::Preset::System:
        setSystemThemePair(ExTabTheme::terminalDark(), ExTabTheme::terminalLight());
        setFollowSystemTheme(true);
        break;
    case ExTabTheme::Preset::LegacyDark:
        setTheme(ExTabTheme::terminalLegacyDark());
        break;
    case ExTabTheme::Preset::LegacyLight:
        setTheme(ExTabTheme::terminalLegacyLight());
        break;
    case ExTabTheme::Preset::LegacySystem:
        setSystemThemePair(ExTabTheme::terminalLegacyDark(), ExTabTheme::terminalLegacyLight());
        setFollowSystemTheme(true);
        break;
    case ExTabTheme::Preset::WinUiDark:
        setTheme(ExTabTheme::winuiDark());
        break;
    case ExTabTheme::Preset::WinUiLight:
        setTheme(ExTabTheme::winuiLight());
        break;
    case ExTabTheme::Preset::WinUiSystem:
        setSystemThemePair(ExTabTheme::winuiDark(), ExTabTheme::winuiLight());
        setFollowSystemTheme(true);
        break;
    }
}

void ExTabBar::setFollowSystemTheme(bool follow)
{
    Q_D(ExTabBar);
    if (d->m_followSystemTheme == follow)
        return;
    d->m_followSystemTheme = follow;
    if (follow)
        d->applySystemTheme();
}

bool ExTabBar::followsSystemTheme() const
{
    Q_D(const ExTabBar);
    return d->m_followSystemTheme;
}

void ExTabBar::setSystemThemePair(const ExTabTheme &darkTheme, const ExTabTheme &lightTheme)
{
    Q_D(ExTabBar);
    d->m_systemDarkTheme = darkTheme;
    d->m_systemLightTheme = lightTheme;
    if (d->m_followSystemTheme)
        d->applySystemTheme();
}

ExTabBar::HitArea ExTabBar::hitTest(const QPoint &pos) const
{
    Q_D(const ExTabBar);
    return d->hitTest(pos);
}

int ExTabBar::tabAt(const QPoint &pos) const
{
    Q_D(const ExTabBar);
    return d->tabIndexAt(pos);
}

QRectF ExTabBar::tabRect(int index) const
{
    Q_D(const ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return {};
    return d->entryScreenRect(index);
}

QRectF ExTabBar::addButtonRect() const
{
    Q_D(const ExTabBar);
    return d->currentAddButtonRect();
}

QRectF ExTabBar::dropdownButtonRect() const
{
    Q_D(const ExTabBar);
    return d->currentDropdownButtonRect();
}

bool ExTabBar::isOverflowing() const
{
    Q_D(const ExTabBar);
    return d->m_layout.isOverflowing;
}

void ExTabBar::ensureTabVisible(int index)
{
    Q_D(ExTabBar);
    if (index < 0 || index >= d->m_entries.size())
        return;
    d->ensureTabVisibleById(d->m_entries[index].item.id, true);
}

QSize ExTabBar::sizeHint() const
{
    Q_D(const ExTabBar);
    const int h = qRound(d->m_cfg.barHeight());
    const int minW = qRound(d->effectiveHeaderWidth() + d->effectiveFooterWidth()
                            + d->m_cfg.addGroupWidth() + d->m_cfg.minDragSpacerWidth + 240.0);
    return {minW, h};
}

QSize ExTabBar::minimumSizeHint() const
{
    Q_D(const ExTabBar);
    const int h = qRound(d->m_cfg.barHeight());
    const int minW = qRound(d->effectiveHeaderWidth() + d->effectiveFooterWidth()
                            + d->m_cfg.addGroupWidth() + d->m_cfg.minDragSpacerWidth + d->m_cfg.tabMinWidth);
    return {qMax(160, minW), h};
}

void ExTabBar::changeEvent(QEvent *event)
{
    Q_D(ExTabBar);
    switch (event->type()) {
    case QEvent::FontChange:
        d->updateFonts();
        if (d->m_cfg.widthMode == TabWidthMode::SizeToContent)
            d->relayout(false, false);
        else
            update();
        break;
    case QEvent::StyleChange:
    case QEvent::PaletteChange:
    case QEvent::ApplicationPaletteChange:
        if (d->m_followSystemTheme)
            d->applySystemTheme(true);
        break;
    case QEvent::ActivationChange:
        if (!isActiveWindow() && d->m_regrabbedMouse) {
            d->releaseRegrabbedMouse();
            if (d->m_drag)
                d->finishDrag(false);
        }
        if (d->m_theme.barUnfocusedBg.isValid()) {
            setAttribute(Qt::WA_OpaquePaintEvent, d->effectiveBarBg().alpha() == 255);
            update();
        }
        break;
    default:
        break;
    }
    QWidget::changeEvent(event);
}

void ExTabBar::paintEvent(QPaintEvent *)
{
    Q_D(ExTabBar);
    QPainter p(this);
    ExTabPainter::paintTabBar(p, *d);
}

void ExTabBar::resizeEvent(QResizeEvent *event)
{
    Q_D(ExTabBar);
    QWidget::resizeEvent(event);
    d->resize();
}

void ExTabBar::mousePressEvent(QMouseEvent *event)
{
    Q_D(ExTabBar);
    if (!d->mousePress(event))
        QWidget::mousePressEvent(event);
}

void ExTabBar::mouseMoveEvent(QMouseEvent *event)
{
    Q_D(ExTabBar);
    d->mouseMove(event);
}

void ExTabBar::mouseReleaseEvent(QMouseEvent *event)
{
    Q_D(ExTabBar);
    if (!d->mouseRelease(event))
        QWidget::mouseReleaseEvent(event);
}

void ExTabBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    Q_D(ExTabBar);
    d->mouseDoubleClick(event);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void ExTabBar::enterEvent(QEnterEvent *event)
{
    Q_D(ExTabBar);
    d->enter(event->position().toPoint());
    QWidget::enterEvent(event);
}
#else
void ExTabBar::enterEvent(QEvent *event)
{
    Q_D(ExTabBar);
    d->enter(mapFromGlobal(QCursor::pos()));
    QWidget::enterEvent(event);
}
#endif

void ExTabBar::leaveEvent(QEvent *event)
{
    Q_D(ExTabBar);
    d->leave();
    QWidget::leaveEvent(event);
}

void ExTabBar::wheelEvent(QWheelEvent *event)
{
    Q_D(ExTabBar);
    if (!d->wheel(event))
        QWidget::wheelEvent(event);
}

void ExTabBar::keyPressEvent(QKeyEvent *event)
{
    Q_D(ExTabBar);
    if (!d->keyPress(event))
        QWidget::keyPressEvent(event);
}

void ExTabBar::contextMenuEvent(QContextMenuEvent *event)
{
    Q_D(ExTabBar);
    if (!d->contextMenu(event))
        QWidget::contextMenuEvent(event);
}

void ExTabBar::dragEnterEvent(QDragEnterEvent *event)
{
    Q_D(ExTabBar);
    d->handleDragMove(event, true);
}

void ExTabBar::dragMoveEvent(QDragMoveEvent *event)
{
    Q_D(ExTabBar);
    d->handleDragMove(event, false);
}

void ExTabBar::dragLeaveEvent(QDragLeaveEvent *event)
{
    Q_D(ExTabBar);
    d->dragLeave(event);
}

void ExTabBar::dropEvent(QDropEvent *event)
{
    Q_D(ExTabBar);
    d->drop(event);
}

void ExTabBar::focusInEvent(QFocusEvent *event)
{
    Q_D(ExTabBar);
    d->focusIn(event);
    QWidget::focusInEvent(event);
}

void ExTabBar::focusOutEvent(QFocusEvent *event)
{
    Q_D(ExTabBar);
    d->focusOut();
    QWidget::focusOutEvent(event);
}

bool ExTabBar::event(QEvent *event)
{
    Q_D(ExTabBar);
    if (d->tooltip(event))
        return true;
    return QWidget::event(event);
}

bool ExTabBar::eventFilter(QObject *watched, QEvent *event)
{
    Q_D(ExTabBar);
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange) {
        auto *propEv = static_cast<QDynamicPropertyChangeEvent *>(event);
        if (propEv->propertyName() == "_q_colorscheme" && d->m_followSystemTheme)
            d->applySystemTheme(true);
        return false;
    }
    if (watched == d->m_headerWidget || watched == d->m_footerWidget) {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::LayoutRequest:
        case QEvent::Resize:
            d->relayout(false, false);
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

ExTabBarPrivate::ExTabBarPrivate(ExTabBar *q)
    : q_ptr(q)
    , m_theme(ExTabTheme::terminalDark())
    , m_systemDarkTheme(ExTabTheme::terminalDark())
    , m_systemLightTheme(ExTabTheme::terminalLight())
{
    q_ptr->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    q_ptr->setFixedHeight(qRound(m_cfg.barHeight()));
    q_ptr->setMouseTracking(true);
    q_ptr->setFocusPolicy(Qt::StrongFocus);
    q_ptr->setAttribute(Qt::WA_OpaquePaintEvent, m_theme.barBg.alpha() == 255);
    q_ptr->setCursor(Qt::ArrowCursor);

    m_clock.start();
    updateFonts();

    m_animTimer = new QTimer(q_ptr);
    m_animTimer->setInterval(kAnimTickMs);
    QObject::connect(m_animTimer, &QTimer::timeout, q_ptr, [this]() { onAnimTick(); });

    m_edgeTimer = new QTimer(q_ptr);
    m_edgeTimer->setInterval(kEdgeTimerMs);
    QObject::connect(m_edgeTimer, &QTimer::timeout, q_ptr, [this]() { onEdgeScrollTick(); });

    m_repeatDelay = new QTimer(q_ptr);
    m_repeatDelay->setSingleShot(true);
    m_repeatDelay->setInterval(kRepeatDelayMs);
    QObject::connect(m_repeatDelay, &QTimer::timeout, q_ptr, [this]() {
        if (!m_repeatActive || scrollButtonDisabled(m_repeatDir)) {
            stopRepeatScroll();
            return;
        }
        scrollByStep(m_repeatDir * kRepeatScrollStepPx, true, true);
        m_repeatTimer->start();
    });

    m_repeatTimer = new QTimer(q_ptr);
    m_repeatTimer->setInterval(kRepeatIntervalMs);
    QObject::connect(m_repeatTimer, &QTimer::timeout, q_ptr, [this]() {
        if (!m_repeatActive || scrollButtonDisabled(m_repeatDir)) {
            stopRepeatScroll();
            return;
        }
        scrollByStep(m_repeatDir * kRepeatScrollStepPx, true, true);
    });

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, q_ptr,
                     [this](Qt::ColorScheme) {
                         if (m_followSystemTheme)
                             applySystemTheme(true);
                     });
#endif

    if (qApp)
        qApp->installEventFilter(q_ptr);

    if (m_followSystemTheme)
        applySystemTheme(false);

    relayout(false, false);
}

ExTabBarPrivate::~ExTabBarPrivate()
{
    releaseRegrabbedMouse();
    if (activeTabDragContext().sourceBar == q_ptr)
        activeTabDragContext().reset();
    if (qApp)
        qApp->removeEventFilter(q_ptr);
}

void ExTabBarPrivate::updateFonts()
{
    // 确保 ExFontIcon 已尝试加载内置 Segoe Fluent Icons 字体资源
    ExFontIcon::instance();

    // 禁用子像素抗锯齿，避免标题裁剪边缘出现 ClearType 彩边
    m_titleFont = q_ptr->font();
    m_titleFont.setWeight(QFont::Normal);
    m_titleFont.setHintingPreference(QFont::PreferDefaultHinting);
    m_titleFont.setStyleStrategy(QFont::NoSubpixelAntialias);

    m_titleFontActive = m_titleFont;
    m_titleFontActive.setWeight(QFont::Bold);

    // 禁用字体合并，避免 Segoe Fluent Icons 字形回退到 MDL2
    const bool hasFluentIcons = hasFontFamily(QStringLiteral("Segoe Fluent Icons"));
    m_iconFont = QFont(hasFluentIcons ? QStringLiteral("Segoe Fluent Icons")
                                      : QStringLiteral("Segoe MDL2 Assets"));
    m_iconFont.setWeight(QFont::Bold);
    m_iconFont.setStyleStrategy(QFont::StyleStrategy(QFont::NoFontMerging));
}

ExTabTheme ExTabBarPrivate::resolveGlobalTheme() const
{
    // _q_colorscheme: 0 = Light, 1 = Dark, 2 = System
    if (qApp) {
        const QVariant prop = qApp->property("_q_colorscheme");
        if (prop.isValid()) {
            bool ok = false;
            const int scheme = prop.toInt(&ok);
            if (ok) {
                if (scheme == 0)
                    return m_systemLightTheme;
                if (scheme == 1)
                    return m_systemDarkTheme;
            }
        }
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme == Qt::ColorScheme::Light)
        return m_systemLightTheme;
    if (scheme == Qt::ColorScheme::Dark)
        return m_systemDarkTheme;
#endif

    const bool dark = q_ptr->palette().color(QPalette::Window).lightness() < 128;
    return dark ? m_systemDarkTheme : m_systemLightTheme;
}

QColor ExTabBarPrivate::effectiveBarBg() const
{
    if (!q_ptr->isActiveWindow() && m_theme.barUnfocusedBg.isValid())
        return m_theme.barUnfocusedBg;
    return m_theme.barBg;
}

void ExTabBarPrivate::applyTheme(const ExTabTheme &theme, bool emitSignal)
{
    const bool changed = (m_theme != theme);
    m_theme = theme;
    q_ptr->setAttribute(Qt::WA_OpaquePaintEvent, effectiveBarBg().alpha() == 255);
    q_ptr->update();
    if (emitSignal && changed)
        Q_EMIT q_ptr->themeChanged(m_theme);
}

void ExTabBarPrivate::applySystemTheme(bool emitSignal)
{
    applyTheme(resolveGlobalTheme(), emitSignal);
}

int ExTabBarPrivate::indexOfId(int id) const
{
    if (id < 0)
        return -1;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].item.id == id)
            return i;
    }
    return -1;
}

int ExTabBarPrivate::insertTab(int index, const ExTabItem &item)
{
    index = qBound(0, index, static_cast<int>(m_entries.size()));

    ExTabItem stored = item;
    stored.id = m_nextId++;

    m_hasLockedWidth = false;

    Entry entry;
    entry.item = stored;
    entry.fresh = true;
    m_entries.insert(index, entry);

    const bool shouldActivate = m_activateOnInsert || (m_currentId < 0);
    const bool activeChanged = shouldActivate && stored.enabled && (m_currentId != stored.id);
    if (activeChanged)
        m_currentId = stored.id;

    relayout(true, true);
    if (activeChanged)
        ensureTabVisibleById(stored.id, true);

    const int newIndex = indexOfId(stored.id);
    Q_EMIT q_ptr->countChanged(static_cast<int>(m_entries.size()));
    if (activeChanged)
        Q_EMIT q_ptr->currentChanged(newIndex);
    return newIndex;
}

void ExTabBarPrivate::removeTab(int index)
{
    if (index < 0 || index >= m_entries.size())
        return;

    const int closedId = m_entries[index].item.id;
    const int oldCurrentIndex = indexOfId(m_currentId);
    const int oldCount = static_cast<int>(m_entries.size());
    const bool wasLast = (index == oldCount - 1);
    const bool wasActive = (closedId == m_currentId);
    const bool fromPointer = (closedId == m_pointerCloseGuardId);

    // 等宽非溢出模式下，鼠标关闭非末尾标签时暂锁宽度，方便连续点击关闭
    if (m_cfg.widthMode == TabWidthMode::Equal && fromPointer && !wasLast
        && oldCount > 1 && !m_layout.isOverflowing) {
        m_hasLockedWidth = true;
        m_lockedWidth = m_layout.equalTabW;
    } else if (wasLast || oldCount <= 1) {
        m_hasLockedWidth = false;
    }

    m_entries.removeAt(index);

    if (wasActive) {
        int nextIdx = -1;
        for (int i = index; i < m_entries.size(); ++i) {
            if (m_entries[i].item.enabled) {
                nextIdx = i;
                break;
            }
        }
        if (nextIdx < 0) {
            for (int i = qMin(index - 1, static_cast<int>(m_entries.size()) - 1); i >= 0; --i) {
                if (m_entries[i].item.enabled) {
                    nextIdx = i;
                    break;
                }
            }
        }
        if (nextIdx < 0 && !m_entries.isEmpty())
            nextIdx = qMin(index, static_cast<int>(m_entries.size()) - 1);
        m_currentId = (nextIdx >= 0) ? m_entries[nextIdx].item.id : -1;
    }

    if (m_hoveredId == closedId)
        m_hoveredId = -1;
    if (m_pressedTabId == closedId)
        m_pressedTabId = -1;
    if (m_pressedCloseId == closedId) {
        m_pressedCloseId = -1;
        if (m_pressedControl == HitArea::TabClose)
            m_pressedControl = HitArea::None;
    }
    if (m_drag && m_drag->id == closedId) {
        m_edgeTimer->stop();
        m_drag.reset();
        m_dragTornOutPreview = false;
        releaseRegrabbedMouse();
    }

    const bool empty = m_entries.isEmpty();
    relayout(true, true);
    if (wasActive && m_currentId >= 0)
        ensureTabVisibleById(m_currentId, true);

    if (m_mouseInside)
        updateHover(m_hoverPos);

    const int newCurrentIndex = indexOfId(m_currentId);
    Q_EMIT q_ptr->countChanged(static_cast<int>(m_entries.size()));
    if (wasActive || newCurrentIndex != oldCurrentIndex)
        Q_EMIT q_ptr->currentChanged(newCurrentIndex);
    if (empty)
        Q_EMIT q_ptr->lastTabClosed();
}

void ExTabBarPrivate::clearTabs()
{
    if (m_entries.isEmpty())
        return;

    const bool hadCurrent = (m_currentId >= 0);
    m_edgeTimer->stop();
    stopRepeatScroll();
    m_drag.reset();
    m_dragTornOutPreview = false;
    releaseRegrabbedMouse();
    m_entries.clear();
    m_currentId = -1;
    m_hoveredId = -1;
    m_pressedTabId = -1;
    m_pressedCloseId = -1;
    m_pressedControl = HitArea::None;
    m_hasLockedWidth = false;
    m_scrollDesired = 0.0;

    relayout(false, false);

    Q_EMIT q_ptr->countChanged(0);
    if (hadCurrent)
        Q_EMIT q_ptr->currentChanged(-1);
    Q_EMIT q_ptr->lastTabClosed();
}

void ExTabBarPrivate::setCurrentIndex(int index, bool ensureVisible)
{
    if (index < -1 || index >= static_cast<int>(m_entries.size()))
        return;
    if (index >= 0 && !m_entries[index].item.enabled)
        return;

    const int newId = (index >= 0) ? m_entries[index].item.id : -1;
    if (newId == m_currentId) {
        if (ensureVisible && newId >= 0)
            ensureTabVisibleById(newId, true);
        return;
    }

    m_currentId = newId;
    relayout(true, true);
    if (ensureVisible && newId >= 0)
        ensureTabVisibleById(newId, true);

    Q_EMIT q_ptr->currentChanged(index);
}

void ExTabBarPrivate::requestCloseTab(int index, bool fromPointer)
{
    if (index < 0 || index >= m_entries.size())
        return;
    if (!m_cfg.tabsClosable || !m_entries[index].item.closable)
        return;

    const int targetId = m_entries[index].item.id;
    m_pointerCloseGuardId = fromPointer ? targetId : -1;
    Q_EMIT q_ptr->tabCloseRequested(index);
    m_pointerCloseGuardId = -1;
}

void ExTabBarPrivate::setHeaderWidget(QWidget *widget)
{
    if (m_headerWidget == widget)
        return;
    if (m_headerWidget) {
        m_headerWidget->removeEventFilter(q_ptr);
        m_headerWidget->hide();
        m_headerWidget->setParent(nullptr);
    }
    m_headerWidget = widget;
    if (m_headerWidget) {
        m_headerWidget->setParent(q_ptr);
        m_headerWidget->installEventFilter(q_ptr);
        m_headerWidget->show();
    }
    relayout(false, false);
}

void ExTabBarPrivate::setFooterWidget(QWidget *widget)
{
    if (m_footerWidget == widget)
        return;
    if (m_footerWidget) {
        m_footerWidget->removeEventFilter(q_ptr);
        m_footerWidget->hide();
        m_footerWidget->setParent(nullptr);
    }
    m_footerWidget = widget;
    if (m_footerWidget) {
        m_footerWidget->setParent(q_ptr);
        m_footerWidget->installEventFilter(q_ptr);
        m_footerWidget->show();
    }
    relayout(false, false);
}

namespace {

qreal resolveSlotWidgetWidth(const QWidget *w)
{
    if (!w || w->isHidden())
        return 0.0;
    int width = w->sizeHint().width();
    if (width < 0)
        width = w->minimumSizeHint().width();
    if (width < 0)
        width = w->width();
    width = qBound(w->minimumWidth(), width, w->maximumWidth());
    return qMax<qreal>(0.0, static_cast<qreal>(width));
}

qreal resolveSlotWidgetHeight(const QWidget *w, qreal availH)
{
    int height = w->sizeHint().height();
    if (height < 0)
        height = w->minimumSizeHint().height();
    if (height < 0)
        height = w->height();
    height = qBound(w->minimumHeight(), height, w->maximumHeight());
    if (height <= 0 || height > availH)
        return availH;
    return static_cast<qreal>(height);
}

} // namespace

qreal ExTabBarPrivate::effectiveHeaderWidth() const
{
    return resolveSlotWidgetWidth(m_headerWidget);
}

qreal ExTabBarPrivate::effectiveFooterWidth() const
{
    return resolveSlotWidgetWidth(m_footerWidget);
}

void ExTabBarPrivate::positionSlotWidgets()
{
    const qreal availH = qMax<qreal>(1.0, m_cfg.tabHeight - 1.0); // 留出底边线 1px
    auto placeWidget = [&](QWidget *w, qreal x, qreal width) {
        if (!w || w->isHidden())
            return;
        const qreal targetH = resolveSlotWidgetHeight(w, availH);
        const qreal y = m_cfg.topPadding + (availH - targetH) / 2.0;
        const QRect geom(qRound(x), qRound(y), qRound(width), qRound(targetH));
        if (w->geometry() != geom)
            w->setGeometry(geom);
    };

    placeWidget(m_headerWidget, m_layout.headerX, m_layout.headerW);
    placeWidget(m_footerWidget, m_layout.footerX, m_layout.footerW);
}

qint64 ExTabBarPrivate::nowMs() const
{
    return m_clock.elapsed();
}

void ExTabBarPrivate::ensureAnimClockRunning()
{
    const int interval = preferredAnimIntervalMs(q_ptr);
    if (m_animTimer->interval() != interval)
        m_animTimer->setInterval(interval);
    if (!m_animTimer->isActive())
        m_animTimer->start();
}

void ExTabBarPrivate::onAnimTick()
{
    const qint64 t = nowMs();
    bool anyActive = false;

    const bool wasScrolling = m_scrollAnim.active;
    anyActive |= m_scrollAnim.step(t);
    anyActive |= m_addGroupXAnim.step(t);

    // 滚屏推进时同步刷新指针下的悬停项
    if (wasScrolling && m_mouseInside && !(m_drag && m_drag->active) && m_pressedControl == HitArea::None) {
        const HitArea hit = hitTest(m_hoverPos);
        int newHoveredId = -1;
        if (hit == HitArea::Tab || hit == HitArea::TabClose) {
            const int idx = tabIndexAt(m_hoverPos);
            newHoveredId = (idx >= 0) ? m_entries[idx].item.id : -1;
        }
        if (hit != m_hoverArea || newHoveredId != m_hoveredId) {
            m_hoverArea = hit;
            m_hoveredId = newHoveredId;
            updateVisualTransitions(true);
        }
    }

    for (Entry &e : m_entries) {
        anyActive |= e.x.step(t);
        anyActive |= e.w.step(t);
        anyActive |= e.hoverAlpha.step(t);
        anyActive |= e.dividerAlpha.step(t);
        anyActive |= e.closeHoverAlpha.step(t);
    }

    if (!anyActive)
        m_animTimer->stop();

    q_ptr->update();
}

void ExTabBarPrivate::syncHeightFromMetrics()
{
    q_ptr->setFixedHeight(qRound(m_cfg.barHeight()));
    q_ptr->updateGeometry();
    relayout(false, false);
}

QVector<ExTabLayoutItemInput> ExTabBarPrivate::buildLayoutInputs() const
{
    QVector<ExTabLayoutItemInput> inputs;
    inputs.reserve(m_entries.size());
    for (const Entry &e : m_entries) {
        ExTabLayoutItemInput in;
        in.title = e.item.title;
        in.hasIcon = !e.item.icon.isNull();
        in.closable = e.item.closable;
        in.isActive = (e.item.id == m_currentId);
        inputs.append(in);
    }
    return inputs;
}

void ExTabBarPrivate::relayout(bool animateItems, bool animateTrack)
{
    const qint64 t = nowMs();
    const auto inputs = buildLayoutInputs();

    m_layout = computeExTabLayout(m_cfg,
                                  q_ptr->width(),
                                  effectiveHeaderWidth(),
                                  effectiveFooterWidth(),
                                  inputs,
                                  m_titleFont,
                                  m_titleFontActive,
                                  m_hasLockedWidth,
                                  m_lockedWidth,
                                  m_scrollDesired);

    m_scrollDesired = m_layout.scrollOffset;
    positionSlotWidgets();

    bool anyAnim = false;

    if (animateTrack) {
        m_scrollAnim.animateTo(m_layout.scrollOffset, t, kLayoutAnimMs);
        if (!m_addGroupInitialized) {
            m_addGroupXAnim.snapTo(m_layout.addGroupX);
            m_addGroupInitialized = true;
        } else {
            m_addGroupXAnim.animateTo(m_layout.addGroupX, t, kLayoutAnimMs);
        }
    } else {
        m_scrollAnim.snapTo(m_layout.scrollOffset);
        m_addGroupXAnim.snapTo(m_layout.addGroupX);
        m_addGroupInitialized = true;
    }
    anyAnim |= m_scrollAnim.active || m_addGroupXAnim.active;

    for (int i = 0; i < m_entries.size(); ++i) {
        Entry &e = m_entries[i];
        const qreal targetX = m_layout.slotX[i];
        const qreal targetW = m_layout.slotW[i];

        if (e.fresh || !animateItems) {
            e.fresh = false;
            e.x.snapTo(targetX);
            e.w.snapTo(targetW);
            e.hoverAlpha.snapTo(0.0);
            e.closeHoverAlpha.snapTo(0.0);
            e.dividerAlpha.snapTo(shouldShowDivider(i) ? 1.0 : 0.0);
        } else {
            e.x.animateTo(targetX, t, kLayoutAnimMs);
            e.w.animateTo(targetW, t, kLayoutAnimMs);
        }
        anyAnim |= e.x.active || e.w.active;
    }

    updateVisualTransitions(animateItems || animateTrack);
    if (anyAnim)
        ensureAnimClockRunning();
    q_ptr->update();
}

void ExTabBarPrivate::updateVisualTransitions(bool animate)
{
    const qint64 t = nowMs();
    bool anyAnim = false;

    for (int i = 0; i < m_entries.size(); ++i) {
        Entry &e = m_entries[i];
        const bool isActive = (e.item.id == m_currentId);
        const bool isHovered = (e.item.id == m_hoveredId) && e.item.enabled;
        const bool isCloseHovered = isHovered && (m_hoverArea == HitArea::TabClose);

        const qreal targetHover = (!isActive && isHovered) ? 1.0 : 0.0;
        const qreal targetDivider = shouldShowDivider(i) ? 1.0 : 0.0;
        const qreal targetCloseHover = isCloseHovered ? 1.0 : 0.0;

        if (animate) {
            e.hoverAlpha.animateTo(targetHover, t, kStateAnimMs, ExTabAnimatedValue::Curve::Linear);
            e.dividerAlpha.animateTo(targetDivider, t, kStateAnimMs, ExTabAnimatedValue::Curve::Linear);
            e.closeHoverAlpha.animateTo(targetCloseHover, t, kCloseHoverAnimMs, ExTabAnimatedValue::Curve::Linear);
        } else {
            e.hoverAlpha.snapTo(targetHover);
            e.dividerAlpha.snapTo(targetDivider);
            e.closeHoverAlpha.snapTo(targetCloseHover);
        }

        anyAnim |= e.hoverAlpha.active || e.dividerAlpha.active || e.closeHoverAlpha.active;
    }

    if (anyAnim)
        ensureAnimClockRunning();
}

QRectF ExTabBarPrivate::entryScreenRect(int index) const
{
    const Entry &e = m_entries[index];
    qreal trackX = e.x.current;
    qreal tabW = e.w.current;
    const int draggedIdx = (m_drag && m_drag->active) ? indexOfId(m_drag->id) : -1;
    if (index == draggedIdx) {
        trackX = m_drag->currentX;
        tabW = m_drag->draggedW;
    }
    const qreal screenX = m_layout.viewportX + trackX - m_scrollAnim.current;
    return QRectF(screenX, m_cfg.topPadding, tabW, m_cfg.tabHeight);
}

bool ExTabBarPrivate::shouldShowCloseButton(int index) const
{
    if (index < 0 || index >= m_entries.size())
        return false;
    const Entry &e = m_entries[index];
    if (!m_cfg.tabsClosable || !e.item.closable)
        return false;

    const bool isActive = (e.item.id == m_currentId);
    const bool isDragging = (m_drag && m_drag->active && m_drag->id == e.item.id);
    if (m_cfg.widthMode == TabWidthMode::Compact && !isActive && !isDragging)
        return false;

    if (m_cfg.closeOverlayMode == CloseButtonOverlayMode::Auto)
        return true;

    const bool isHovered = (e.item.id == m_hoveredId);
    const bool closePressed = (m_pressedControl == HitArea::TabClose && m_pressedCloseId == e.item.id);
    return isActive || isHovered || closePressed || isDragging;
}

QRectF ExTabBarPrivate::closeButtonRectFor(int index) const
{
    using namespace ExTabMetrics;
    const QRectF r = entryScreenRect(index);
    const qreal btnH = qMin(kTabCloseHeight, qMax<qreal>(16.0, r.height() - 4.0));
    return QRectF(r.right() - kTabPadRightWithClose - kTabCloseWidth,
                  r.top() + (r.height() - btnH) / 2.0,
                  kTabCloseWidth,
                  btnH);
}

QRectF ExTabBarPrivate::currentAddGroupRect() const
{
    if (m_layout.addGroupW <= 0.0)
        return {};
    return QRectF(m_addGroupXAnim.current, m_cfg.controlTop(),
                  m_layout.addGroupW, ExTabMetrics::kControlButtonHeight);
}

QRectF ExTabBarPrivate::currentAddButtonRect() const
{
    if (m_cfg.addButtonMode == AddButtonMode::None)
        return {};
    const qreal w = (m_cfg.addButtonMode == AddButtonMode::Split)
                        ? ExTabMetrics::kSplitPrimaryWidth
                        : ExTabMetrics::kAddSingleWidth;
    return QRectF(m_addGroupXAnim.current, m_cfg.controlTop(),
                  w, ExTabMetrics::kControlButtonHeight);
}

QRectF ExTabBarPrivate::currentDropdownButtonRect() const
{
    if (m_cfg.addButtonMode != AddButtonMode::Split)
        return {};
    const qreal x = m_addGroupXAnim.current
                    + ExTabMetrics::kSplitPrimaryWidth
                    + ExTabMetrics::kSplitDividerWidth;
    return QRectF(x, m_cfg.controlTop(),
                  ExTabMetrics::kSplitSecondaryWidth,
                  ExTabMetrics::kControlButtonHeight);
}

int ExTabBarPrivate::tabIndexAt(const QPoint &pos) const
{
    const qreal x = pos.x();
    if (x < m_layout.viewportX || x >= m_layout.viewportX + m_layout.viewportW)
        return -1;
    if (m_entries.isEmpty())
        return -1;

    const int dragIdx = (m_drag && m_drag->active) ? indexOfId(m_drag->id) : -1;
    if (dragIdx >= 0 && entryScreenRect(dragIdx).contains(pos))
        return dragIdx;

    const int curIdx = indexOfId(m_currentId);
    if (curIdx >= 0 && entryScreenRect(curIdx).contains(pos))
        return curIdx;

    for (int i = 0; i < m_entries.size(); ++i) {
        if (i == curIdx || i == dragIdx)
            continue;
        if (entryScreenRect(i).contains(pos))
            return i;
    }
    return -1;
}

ExTabBar::HitArea ExTabBarPrivate::hitTest(const QPoint &pos) const
{
    const qreal x = pos.x();
    const qreal y = pos.y();
    if (x < 0.0 || x >= q_ptr->width() || y < 0.0 || y >= q_ptr->height())
        return HitArea::None;

    if (m_headerWidget && !m_headerWidget->isHidden() && m_headerWidget->geometry().contains(pos))
        return HitArea::HeaderWidget;
    if (m_footerWidget && !m_footerWidget->isHidden() && m_footerWidget->geometry().contains(pos))
        return HitArea::FooterWidget;

    if (m_cfg.addButtonMode != AddButtonMode::None) {
        if (currentAddButtonRect().contains(pos))
            return HitArea::AddButton;
        if (m_cfg.addButtonMode == AddButtonMode::Split && currentDropdownButtonRect().contains(pos))
            return HitArea::DropdownButton;
        if (currentAddGroupRect().contains(pos))
            return HitArea::None;
    }

    if (m_layout.isOverflowing) {
        if (m_layout.scrollLeftRect(m_cfg).contains(pos))
            return HitArea::ScrollLeft;
        if (m_layout.scrollRightRect(m_cfg).contains(pos))
            return HitArea::ScrollRight;
    }

    const int idx = tabIndexAt(pos);
    if (idx >= 0) {
        if (shouldShowCloseButton(idx) && closeButtonRectFor(idx).contains(pos))
            return HitArea::TabClose;
        return HitArea::Tab;
    }

    if (x >= m_layout.spacerX && x < m_layout.footerX)
        return HitArea::Caption;
    if (y < m_cfg.topPadding)
        return HitArea::Caption;

    return HitArea::None;
}

bool ExTabBarPrivate::isHighlighted(int index) const
{
    if (index < 0 || index >= m_entries.size())
        return false;
    const int id = m_entries[index].item.id;
    if (id == m_currentId)
        return true;
    if (id == m_hoveredId && m_entries[index].item.enabled)
        return true;
    if (m_drag && m_drag->active && m_drag->id == id)
        return true;
    return false;
}

bool ExTabBarPrivate::shouldShowDivider(int index) const
{
    if (isHighlighted(index))
        return false;
    if (index + 1 < m_entries.size())
        return !isHighlighted(index + 1);
    return !m_layout.isOverflowing && !m_hoveringAddGroup;
}

bool ExTabBarPrivate::scrollButtonDisabled(int direction) const
{
    if (direction < 0)
        return m_scrollDesired <= 0.5;
    return m_scrollDesired >= m_layout.maxScroll - 0.5;
}

void ExTabBarPrivate::scrollByStep(qreal delta, bool animate, bool smoothDamp)
{
    if (!m_layout.isOverflowing)
        return;
    const qreal next = clampReal(m_scrollDesired + delta, 0.0, m_layout.maxScroll);
    if (qAbs(next - m_scrollDesired) < 0.25)
        return;
    m_scrollDesired = next;
    m_layout.scrollOffset = next;

    if (!animate) {
        m_scrollAnim.snapTo(next);
    } else if (smoothDamp) {
        m_scrollAnim.smoothDampTo(next, nowMs(), kWheelDampTauMs);
        ensureAnimClockRunning();
    } else {
        m_scrollAnim.animateTo(next, nowMs(), kLayoutAnimMs);
        ensureAnimClockRunning();
    }
    q_ptr->update();
}

void ExTabBarPrivate::ensureTabVisibleById(int id, bool animate)
{
    const int idx = indexOfId(id);
    if (idx < 0 || idx >= m_layout.slotX.size())
        return;

    if (!m_layout.isOverflowing) {
        m_scrollDesired = 0.0;
        if (animate) {
            m_scrollAnim.animateTo(0.0, nowMs(), kLayoutAnimMs);
            ensureAnimClockRunning();
        } else {
            m_scrollAnim.snapTo(0.0);
        }
        return;
    }

    const qreal slotL = m_layout.slotX[idx];
    const qreal slotR = slotL + m_layout.slotW[idx];
    const qreal pad = m_cfg.trackPadding;

    qreal target = m_scrollDesired;
    if (slotL < target + pad)
        target = slotL - pad;
    else if (slotR > target + m_layout.viewportW - pad)
        target = slotR - m_layout.viewportW + pad;

    target = clampReal(target, 0.0, m_layout.maxScroll);
    if (qAbs(target - m_scrollDesired) < 0.5)
        return;

    m_scrollDesired = target;
    m_layout.scrollOffset = target;
    if (animate) {
        m_scrollAnim.animateTo(target, nowMs(), kLayoutAnimMs);
        ensureAnimClockRunning();
    } else {
        m_scrollAnim.snapTo(target);
    }
    q_ptr->update();
}

void ExTabBarPrivate::stopRepeatScroll()
{
    m_repeatActive = false;
    if (m_repeatDelay)
        m_repeatDelay->stop();
    if (m_repeatTimer)
        m_repeatTimer->stop();
}

void ExTabBarPrivate::unlockWidth()
{
    if (!m_hasLockedWidth)
        return;
    m_hasLockedWidth = false;
    relayout(true, true);
}

void ExTabBarPrivate::updateDraggedPosition()
{
    if (!m_drag || !m_drag->active)
        return;

    const int curIdx = indexOfId(m_drag->id);
    if (curIdx < 0)
        return;

    const qreal dx = m_drag->pointerX - m_drag->startPointerX;
    const qreal dScroll = m_scrollAnim.current - m_drag->startScroll;
    const qreal minX = m_cfg.trackPadding;
    const qreal maxX = qMax(minX, m_layout.contentW - m_cfg.trackPadding - m_drag->draggedW);
    m_drag->currentX = clampReal(m_drag->initialX + dx + dScroll, minX, maxX);

    // 按其余标签的中点确定插入位，不等宽模式下避免往复抖动
    const qreal dragCenter = m_drag->currentX + m_drag->draggedW * 0.5;
    qreal cursor = m_cfg.trackPadding;
    int targetIdx = 0;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (i == curIdx)
            continue;
        const qreal otherW = (i < m_layout.slotW.size()) ? m_layout.slotW[i] : m_entries[i].w.target;
        if (dragCenter > cursor + otherW * 0.5)
            ++targetIdx;
        cursor += otherW;
    }

    targetIdx = qBound(0, targetIdx, static_cast<int>(m_entries.size()) - 1);
    if (targetIdx != curIdx) {
        moveItem(m_entries, curIdx, targetIdx);
        relayout(true, false);
    } else {
        q_ptr->update();
    }
}

void ExTabBarPrivate::finishDrag(bool cancel)
{
    if (!m_drag)
        return;

    m_edgeTimer->stop();

    const int id = m_drag->id;
    const bool wasActive = m_drag->active;
    const qreal releaseX = m_drag->currentX;
    const QVector<int> originalIds = m_drag->originalIds;
    const int fromIdx = originalIds.indexOf(id);
    const int activeId = m_currentId;
    const int activeIdxBefore = originalIds.indexOf(activeId);

    if (cancel && wasActive) {
        QVector<Entry> restored;
        restored.reserve(originalIds.size());
        for (int oid : originalIds) {
            const int k = indexOfId(oid);
            if (k >= 0)
                restored.append(m_entries[k]);
        }
        if (restored.size() == m_entries.size())
            m_entries = restored;
    }

    const int toIdx = indexOfId(id);
    if (wasActive && toIdx >= 0)
        m_entries[toIdx].x.snapTo(releaseX);

    m_drag.reset();
    m_dragTornOutPreview = false;
    releaseRegrabbedMouse();
    m_pressedControl = HitArea::None;
    m_pressedTabId = -1;
    m_pressedCloseId = -1;
    relayout(true, true);

    if (toIdx >= 0)
        ensureTabVisibleById(id, true);

    if (!cancel && wasActive && fromIdx >= 0 && toIdx >= 0 && fromIdx != toIdx)
        Q_EMIT q_ptr->tabMoved(fromIdx, toIdx);

    const int newActiveIdx = indexOfId(activeId);
    if (wasActive && activeIdxBefore >= 0 && newActiveIdx >= 0 && newActiveIdx != activeIdxBefore)
        Q_EMIT q_ptr->currentChanged(newActiveIdx);

    if (m_mouseInside)
        updateHover(m_hoverPos);
}

void ExTabBarPrivate::onEdgeScrollTick()
{
    if (!m_drag || !m_drag->active) {
        m_edgeTimer->stop();
        return;
    }
    if (!m_layout.isOverflowing)
        return;

    const qreal localX = m_drag->pointerX - m_layout.viewportX;
    qreal delta = 0.0;
    if (localX < kEdgeScrollZonePx && m_scrollDesired > 0.0)
        delta = -kEdgeScrollSpeedPx;
    else if (localX > m_layout.viewportW - kEdgeScrollZonePx && m_scrollDesired < m_layout.maxScroll)
        delta = kEdgeScrollSpeedPx;

    if (delta != 0.0) {
        m_scrollDesired = clampReal(m_scrollDesired + delta, 0.0, m_layout.maxScroll);
        m_layout.scrollOffset = m_scrollDesired;
        m_scrollAnim.snapTo(m_scrollDesired);
        updateDraggedPosition();
        q_ptr->update();
    }
}

bool ExTabBarPrivate::takeTabForTransfer(int index, ExTabItem *outItem)
{
    if (index < 0 || index >= m_entries.size())
        return false;

    const int takenId = m_entries[index].item.id;
    const int oldCurrentIndex = indexOfId(m_currentId);
    const bool wasActive = (takenId == m_currentId);

    if (outItem)
        *outItem = m_entries[index].item;

    m_hasLockedWidth = false;
    m_entries.removeAt(index);

    if (wasActive) {
        int nextIdx = -1;
        for (int i = index; i < m_entries.size(); ++i) {
            if (m_entries[i].item.enabled) {
                nextIdx = i;
                break;
            }
        }
        if (nextIdx < 0) {
            for (int i = qMin(index - 1, static_cast<int>(m_entries.size()) - 1); i >= 0; --i) {
                if (m_entries[i].item.enabled) {
                    nextIdx = i;
                    break;
                }
            }
        }
        if (nextIdx < 0 && !m_entries.isEmpty())
            nextIdx = qMin(index, static_cast<int>(m_entries.size()) - 1);
        m_currentId = (nextIdx >= 0) ? m_entries[nextIdx].item.id : -1;
    }

    if (m_hoveredId == takenId)
        m_hoveredId = -1;
    if (m_pressedTabId == takenId)
        m_pressedTabId = -1;
    if (m_pressedCloseId == takenId)
        m_pressedCloseId = -1;
    if (m_drag && m_drag->id == takenId) {
        m_edgeTimer->stop();
        m_drag.reset();
        m_dragTornOutPreview = false;
        releaseRegrabbedMouse();
    }

    // 跨栏转移不触发关闭宽度锁定和 lastTabClosed
    relayout(true, true);
    if (wasActive && m_currentId >= 0)
        ensureTabVisibleById(m_currentId, true);

    const int newCurrentIndex = indexOfId(m_currentId);
    Q_EMIT q_ptr->countChanged(static_cast<int>(m_entries.size()));
    if (wasActive || newCurrentIndex != oldCurrentIndex)
        Q_EMIT q_ptr->currentChanged(newCurrentIndex);
    return true;
}

int ExTabBarPrivate::insertTabFromTransfer(int index, const ExTabItem &item, bool activate)
{
    index = qBound(0, index, static_cast<int>(m_entries.size()));

    ExTabItem stored = item;
    stored.id = m_nextId++;

    m_hasLockedWidth = false;

    Entry entry;
    entry.item = stored;
    entry.fresh = true;
    m_entries.insert(index, entry);

    const bool activeChanged = (activate || m_currentId < 0) && stored.enabled && (m_currentId != stored.id);
    if (activeChanged)
        m_currentId = stored.id;

    relayout(true, true);
    if (activeChanged)
        ensureTabVisibleById(stored.id, false);

    const int newIndex = indexOfId(stored.id);
    Q_EMIT q_ptr->countChanged(static_cast<int>(m_entries.size()));
    if (activeChanged)
        Q_EMIT q_ptr->currentChanged(newIndex);
    return newIndex;
}

bool ExTabBarPrivate::isPointInsideTearOutKeepZone(const QPoint &globalPos) const
{
    const QPoint local = q_ptr->mapFromGlobal(globalPos);
    // 单标签移出标签栏即进入系统拖放，多标签外扩 tearOutThreshold 防误触
    const qreal m = (m_entries.size() <= 1) ? 0.0 : m_tearOutThreshold;
    return local.x() >= -m && local.x() <= q_ptr->width() + m
           && local.y() >= -m && local.y() <= q_ptr->height() + m;
}

QRect ExTabBarPrivate::dropZoneLocalRect() const
{
    qreal leftX = m_layout.viewportX;
    if (m_layout.isOverflowing)
        leftX = qMin(leftX, m_layout.scrollLeftRect(m_cfg).left());

    qreal rightX = m_layout.footerX;
    if (!m_entries.isEmpty()) {
        if (m_cfg.addButtonMode != AddButtonMode::None && m_layout.addGroupW > 0.0) {
            rightX = qMin(m_layout.footerX, currentAddGroupRect().right() + 24.0);
        } else if (m_layout.isOverflowing) {
            rightX = qMin(m_layout.footerX, m_layout.scrollRightRect(m_cfg).right() + 24.0);
        } else {
            const qreal lastRight = entryScreenRect(static_cast<int>(m_entries.size()) - 1).right();
            rightX = qMin(m_layout.footerX, lastRight + 48.0);
        }
    }
    rightX = qMax(rightX, leftX + 24.0);

    return QRect(qFloor(leftX), 0, qCeil(rightX - leftX), q_ptr->height());
}

int ExTabBarPrivate::computeExternalDropIndex(const QPoint &localPos) const
{
    if (m_entries.isEmpty())
        return 0;

    const qreal localX = localPos.x();
    for (int i = 0; i < m_entries.size(); ++i) {
        const QRectF r = entryScreenRect(i);
        if (localX < r.center().x())
            return i;
    }
    return static_cast<int>(m_entries.size());
}

void ExTabBarPrivate::setExternalDropIndicator(int index)
{
    if (m_externalDropIndicatorIndex == index)
        return;
    m_externalDropIndicatorIndex = index;
    q_ptr->update();
}

void ExTabBarPrivate::setDragTornOutPreview(bool previewing)
{
    if (m_dragTornOutPreview == previewing)
        return;
    m_dragTornOutPreview = previewing;
    if (previewing)
        m_edgeTimer->stop();
    else if (m_drag && m_drag->active)
        m_edgeTimer->start();
    q_ptr->update();
}

void ExTabBarPrivate::reanchorLocalDragToCursor(const QPoint &globalPos)
{
    if (!m_drag)
        return;
    const QPoint localPos = q_ptr->mapFromGlobal(globalPos);
    const qreal anchorX = clampReal(m_drag->grabOffsetInTab.x(), 8.0, qMax<qreal>(8.0, m_drag->draggedW - 8.0));
    const qreal minX = m_cfg.trackPadding;
    const qreal maxX = qMax(minX, m_layout.contentW - m_cfg.trackPadding - m_drag->draggedW);
    const qreal alignedTrackX = clampReal((localPos.x() - anchorX) - m_layout.viewportX + m_scrollAnim.current,
                                          minX, maxX);
    m_drag->active = true;
    m_drag->startPointerX = localPos.x();
    m_drag->startPointerY = localPos.y();
    m_drag->pointerX = localPos.x();
    m_drag->startScroll = m_scrollAnim.current;
    m_drag->initialX = alignedTrackX;
    m_drag->currentX = alignedTrackX;
    m_hoverPos = localPos;
    m_mouseInside = q_ptr->rect().contains(localPos);
    q_ptr->update();
}

void ExTabBarPrivate::releaseRegrabbedMouse()
{
    m_ignoreNextSyntheticRelease = false;
    if (!m_regrabbedMouse)
        return;
    m_regrabbedMouse = false;
    if (QWidget::mouseGrabber() == q_ptr)
        q_ptr->releaseMouse();
}

QMimeData *ExTabBarPrivate::beginMimeDragSession(int tabIndex, const QPointF &grabOffsetInTab)
{
    if (tabIndex < 0 || tabIndex >= m_entries.size())
        return nullptr;

    // 进入系统拖放前先提交栏内已发生的重排，保持页面索引同步
    commitPendingDragOrder();
    if (tabIndex < 0 || tabIndex >= m_entries.size())
        return nullptr;

    const int dragTabId = m_entries[tabIndex].item.id;
    setDragTornOutPreview(true);

    auto &ctx = activeTabDragContext();
    ctx.reset();
    ctx.token = nextDragToken();
    ctx.sourceBar = q_ptr;
    ctx.draggedTabId = dragTabId;
    ctx.grabOffsetInTab = grabOffsetInTab;

    return createTabDragMimeData(ctx.token);
}

void ExTabBarPrivate::endMimeDragSession(const QPoint &releaseGlobalPos,
                                         bool droppedByAction,
                                         bool canceledByEscape)
{
    auto &ctx = activeTabDragContext();
    const int dragTabId = ctx.draggedTabId;
    const QPointF grabOffsetInTab = ctx.grabOffsetInTab;
    const bool droppedOnBar = ctx.droppedOnTabBar || droppedByAction;
    const bool closeSourceWindow = ctx.closeSourceWindowAfterExec;

    bool rejectedAtTarget = false;
    if (ctx.rejectedByTargetBar && ctx.lastRejectedBar) {
        const QPoint localInRejected = ctx.lastRejectedBar->mapFromGlobal(releaseGlobalPos);
        rejectedAtTarget = ExTabBarPrivate::get(ctx.lastRejectedBar)->dropZoneLocalRect().contains(localInRejected);
    }
    ctx.reset();

    finishSystemDrag(dragTabId, grabOffsetInTab, releaseGlobalPos,
                     droppedOnBar, canceledByEscape, rejectedAtTarget, closeSourceWindow);
}

void ExTabBarPrivate::startSystemDrag(int tabIndex, const QPointF &grabOffsetInTab)
{
    if (tabIndex < 0 || tabIndex >= m_entries.size())
        return;

    // 若持有 grabMouse()，不能在 drag->exec() 前释放，否则 startDoDragDrop() 会因无 capture 阻塞
    const ExTabItem itemCopy = m_entries[tabIndex].item;
    const QRectF tabR = q_ptr->tabRect(tabIndex);
    const QSizeF cardSize(tabR.width() > 1.0 ? tabR.width() : m_cfg.tabMinWidth,
                          tabR.height() > 1.0 ? tabR.height() : m_cfg.tabHeight);

    QMimeData *mime = beginMimeDragSession(tabIndex, grabOffsetInTab);
    if (!mime)
        return;

    QPoint hotSpot;
    const QPixmap dragPm = ExTabPainter::renderDragPixmap(itemCopy,
                                                          m_theme,
                                                          m_titleFontActive,
                                                          cardSize,
                                                          m_cfg.topCornerRadius,
                                                          q_ptr->devicePixelRatioF(),
                                                          grabOffsetInTab,
                                                          &hotSpot);

    QPointer<ExTabBar> selfGuard(q_ptr);
    auto *drag = new QDrag(q_ptr);
    drag->setMimeData(mime);
    drag->setPixmap(dragPm);
    drag->setHotSpot(hotSpot);

    const Qt::DropAction action = drag->exec(Qt::MoveAction, Qt::MoveAction);

    const bool droppedByAction = (action == Qt::MoveAction);
    const bool returnedToSource = activeTabDragContext().returnedToSourceBar && !activeTabDragContext().droppedOnTabBar;
    const bool droppedOnBar = activeTabDragContext().droppedOnTabBar || droppedByAction;
    const QPoint releaseGlobal = QCursor::pos();

    if (!selfGuard) {
        activeTabDragContext().reset();
        return;
    }

    releaseRegrabbedMouse();

    // 拖回源标签栏后由 QDrag::cancel() 回到栏内拖动
    if (returnedToSource) {
        activeTabDragContext().reset();
        setDragTornOutPreview(false);

        if (isLeftMouseButtonPhysicallyDown() && m_drag) {
            reanchorLocalDragToCursor(releaseGlobal);
            if (m_movable && m_entries.size() > 1)
                updateDraggedPosition();
            m_edgeTimer->start();
            q_ptr->grabMouse();
            m_regrabbedMouse = true;
            // Qt 6 Windows 在 DRAGDROP_S_CANCEL 时会合成一条 MouseButtonRelease(LeftButton) (QTBUG-66447)
            m_ignoreNextSyntheticRelease = true;
            updateVisualTransitions(true);
            return;
        }

        finishDrag(false);
        return;
    }

    const bool canceledByEscape = !droppedOnBar && isDragCanceledByEscape();
    endMimeDragSession(releaseGlobal, droppedByAction, canceledByEscape);
}

void ExTabBarPrivate::finishSystemDrag(int dragTabId,
                                       const QPointF &grabOffsetInTab,
                                       const QPoint &releaseGlobalPos,
                                       bool droppedOnBar,
                                       bool canceledByEscape,
                                       bool rejectedAtTarget,
                                       bool closeSourceWindow)
{
    setDragTornOutPreview(false);

    if (droppedOnBar) {
        clearLocalDragState();
        if (closeSourceWindow && m_entries.isEmpty()) {
            if (QWidget *srcWin = q_ptr->window())
                srcWin->close();
        }
        return;
    }

    // 未落入其他标签栏时，多标签情况下请求宿主创建新窗口
    int srcIdx = indexOfId(dragTabId);
    const bool releasedInsideSelf = q_ptr->rect().contains(q_ptr->mapFromGlobal(releaseGlobalPos));
    if (!canceledByEscape && !rejectedAtTarget && !releasedInsideSelf
        && srcIdx >= 0 && m_entries.size() > 1) {
        QPointer<QWidget> srcWin = q_ptr->window();
        QSize suggestedSize;
        if (srcWin) {
            suggestedSize = srcWin->isMaximized() ? srcWin->normalGeometry().size() : srcWin->size();
            if (!suggestedSize.isValid() || suggestedSize.isEmpty())
                suggestedSize = srcWin->size();
        }
        const QPoint fallbackFrameToBar = srcWin
                                              ? (q_ptr->mapToGlobal(QPoint(0, 0)) - srcWin->frameGeometry().topLeft())
                                              : QPoint(0, 0);

        ExTabTearOutWindowRequest req;
        req.sourceIndex = srcIdx;
        req.item = m_entries[srcIdx].item;
        req.globalPos = releaseGlobalPos;
        req.suggestedWindowSize = suggestedSize;
        req.targetBar = nullptr;
        Q_EMIT q_ptr->tabTearOutWindowRequested(&req);

        srcIdx = indexOfId(dragTabId);
        QPointer<ExTabBar> newBar = req.targetBar;
        if (srcIdx >= 0 && newBar && newBar != q_ptr && newBar->window()) {
            QPointer<QWidget> newWin = newBar->window();
            clearLocalDragState();

            if (transferTabBetweenBars(q_ptr, srcIdx, newBar, 0, true)) {
                if (!newWin->isVisible() && suggestedSize.isValid() && !suggestedSize.isEmpty())
                    newWin->resize(suggestedSize);

                const QPoint preAnchor = fallbackFrameToBar
                                         + QPoint(qRound(newBar->trackPadding() + grabOffsetInTab.x()),
                                                  qRound(newBar->topPadding() + grabOffsetInTab.y()));
                newWin->move(releaseGlobalPos - preAnchor);
                newWin->show();
                newWin->raise();
                newWin->activateWindow();

                if (newWin->layout())
                    newWin->layout()->activate();
                ExTabBarPrivate::get(newBar)->relayout(false, false);

                anchorWindowToCursor(newBar, newWin, 0, releaseGlobalPos, grabOffsetInTab, fallbackFrameToBar);
                Q_EMIT q_ptr->tabTornOut(srcIdx, newBar, 0);
                return;
            }
        }
    }

    finishDrag(canceledByEscape);
}

void ExTabBarPrivate::handleDragMove(QDragMoveEvent *event, bool resetCache)
{
    if (!m_canTearOutTabs || !matchesActiveTabDragMime(event->mimeData())) {
        setExternalDropIndicator(-1);
        event->ignore();
        return;
    }

    if (resetCache) {
        m_lastDropCheckIndex = -1;
        m_lastDropAllowed = true;
    }

    auto &ctx = activeTabDragContext();
    if (ctx.sourceBar == q_ptr) {
        // 拖回源标签栏：中止系统拖放，交回栏内拖动
        setExternalDropIndicator(-1);
        ctx.returnedToSourceBar = true;
        ctx.rejectedByTargetBar = false;
        event->acceptProposedAction();
        QDrag::cancel();
        return;
    }

    const QPoint localPos = dropEventPos(event);
    if (!dropZoneLocalRect().contains(localPos)) {
        setExternalDropIndicator(-1);
        m_lastDropCheckIndex = -1;
        event->ignore();
        return;
    }

    const int dropIndex = computeExternalDropIndex(localPos);

    if (resetCache || dropIndex != m_lastDropCheckIndex) {
        ExTabBarPrivate *srcD = ExTabBarPrivate::get(ctx.sourceBar);
        const int srcIdx = srcD ? srcD->indexOfId(ctx.draggedTabId) : -1;
        if (srcIdx < 0) {
            setExternalDropIndicator(-1);
            event->ignore();
            return;
        }

        ExTabExternalDropRequest req;
        req.sourceBar = ctx.sourceBar;
        req.sourceIndex = srcIdx;
        req.item = srcD->m_entries[srcIdx].item;
        req.dropIndex = dropIndex;
        req.allowDrop = true;
        Q_EMIT q_ptr->externalTabDropping(&req);

        m_lastDropCheckIndex = dropIndex;
        m_lastDropAllowed = req.allowDrop;
    }

    if (m_lastDropAllowed) {
        setExternalDropIndicator(dropIndex);
        ctx.rejectedByTargetBar = false;
        event->acceptProposedAction();
    } else {
        setExternalDropIndicator(-1);
        ctx.rejectedByTargetBar = true;
        ctx.lastRejectedBar = q_ptr;
        event->ignore();
    }
}

void ExTabBarPrivate::dragLeave(QDragLeaveEvent *event)
{
    setExternalDropIndicator(-1);
    m_lastDropCheckIndex = -1;
    m_lastDropAllowed = true;
    event->accept();
}

void ExTabBarPrivate::drop(QDropEvent *event)
{
    setExternalDropIndicator(-1);
    m_lastDropCheckIndex = -1;

    if (!m_canTearOutTabs || !matchesActiveTabDragMime(event->mimeData())) {
        event->ignore();
        return;
    }

    const QPoint localPos = dropEventPos(event);
    if (!dropZoneLocalRect().contains(localPos)) {
        event->ignore();
        return;
    }

    auto &ctx = activeTabDragContext();
    QPointer<ExTabBar> srcBar = ctx.sourceBar;
    ExTabBarPrivate *srcD = ExTabBarPrivate::get(srcBar);
    const int srcIdx = srcD ? srcD->indexOfId(ctx.draggedTabId) : -1;
    if (srcIdx < 0) {
        event->ignore();
        return;
    }

    const int dropIndex = computeExternalDropIndex(localPos);

    if (srcBar == q_ptr) {
        const int targetIdx = qBound(0, (dropIndex > srcIdx) ? (dropIndex - 1) : dropIndex,
                                     static_cast<int>(m_entries.size()) - 1);
        if (targetIdx != srcIdx) {
            const int activeBefore = indexOfId(m_currentId);
            moveItem(m_entries, srcIdx, targetIdx);
            relayout(true, true);
            ensureTabVisibleById(ctx.draggedTabId, true);
            Q_EMIT q_ptr->tabMoved(srcIdx, targetIdx);
            const int activeAfter = indexOfId(m_currentId);
            if (activeAfter != activeBefore)
                Q_EMIT q_ptr->currentChanged(activeAfter);
        }
        ctx.droppedOnTabBar = true;
        ctx.rejectedByTargetBar = false;
        event->acceptProposedAction();
        return;
    }

    ExTabExternalDropRequest req;
    req.sourceBar = srcBar;
    req.sourceIndex = srcIdx;
    req.item = srcD->m_entries[srcIdx].item;
    req.dropIndex = dropIndex;
    req.allowDrop = true;
    Q_EMIT q_ptr->externalTabDropping(&req);

    if (!req.allowDrop) {
        ctx.rejectedByTargetBar = true;
        ctx.lastRejectedBar = q_ptr;
        event->ignore();
        return;
    }

    srcD->clearLocalDragState();
    if (!transferTabBetweenBars(srcBar, srcIdx, q_ptr, dropIndex, false)) {
        event->ignore();
        return;
    }

    const int insertedIdx = qBound(0, dropIndex, static_cast<int>(m_entries.size()) - 1);
    ctx.droppedOnTabBar = true;
    ctx.rejectedByTargetBar = false;
    ctx.closeSourceWindowAfterExec = (srcBar && srcBar->count() == 0 && srcBar->window() != q_ptr->window());

    if (QWidget *targetWin = q_ptr->window()) {
        targetWin->raise();
        targetWin->activateWindow();
    }

    Q_EMIT q_ptr->externalTabDropped(srcBar, srcIdx, insertedIdx);
    event->acceptProposedAction();
}

void ExTabBarPrivate::commitPendingDragOrder()
{
    if (!m_drag || !m_drag->active)
        return;

    const int id = m_drag->id;
    const int fromIdx = m_drag->originalIds.indexOf(id);
    const int toIdx = indexOfId(id);
    const int activeIdxBefore = m_drag->originalIds.indexOf(m_currentId);

    m_drag->originalIds.clear();
    for (const Entry &en : m_entries)
        m_drag->originalIds.append(en.item.id);

    if (fromIdx >= 0 && toIdx >= 0 && fromIdx != toIdx)
        Q_EMIT q_ptr->tabMoved(fromIdx, toIdx);

    const int newActiveIdx = indexOfId(m_currentId);
    if (activeIdxBefore >= 0 && newActiveIdx >= 0 && newActiveIdx != activeIdxBefore)
        Q_EMIT q_ptr->currentChanged(newActiveIdx);
}

void ExTabBarPrivate::clearLocalDragState()
{
    m_edgeTimer->stop();
    m_drag.reset();
    m_dragTornOutPreview = false;
    releaseRegrabbedMouse();
    m_pressedControl = HitArea::None;
    m_pressedTabId = -1;
    m_pressedCloseId = -1;
    m_hoveredId = -1;
    m_hoverArea = HitArea::None;
    m_hoveringAddGroup = false;
    updateVisualTransitions(false);
    q_ptr->update();
}

void ExTabBarPrivate::updateHover(const QPoint &pos)
{
    const HitArea hit = hitTest(pos);
    m_hoverArea = hit;

    if (m_drag && m_drag->active) {
        m_hoveredId = m_drag->id;
    } else if (hit == HitArea::Tab || hit == HitArea::TabClose) {
        const int idx = tabIndexAt(pos);
        m_hoveredId = (idx >= 0) ? m_entries[idx].item.id : -1;
    } else {
        m_hoveredId = -1;
    }

    m_hoveringAddGroup = (m_cfg.addButtonMode != AddButtonMode::None) && currentAddGroupRect().contains(pos);

    Qt::CursorShape shape = Qt::ArrowCursor;
    if (hit == HitArea::TabClose || hit == HitArea::AddButton || hit == HitArea::DropdownButton) {
        shape = Qt::PointingHandCursor;
    } else if (hit == HitArea::ScrollLeft || hit == HitArea::ScrollRight) {
        const int dir = (hit == HitArea::ScrollLeft) ? -1 : 1;
        if (!scrollButtonDisabled(dir))
            shape = Qt::PointingHandCursor;
    }
    if (q_ptr->cursor().shape() != shape)
        q_ptr->setCursor(shape);

    updateVisualTransitions(true);
    q_ptr->update();
}

bool ExTabBarPrivate::mousePress(QMouseEvent *event)
{
    const QPoint pos = eventPos(event);
    m_hoverPos = pos;
    m_mouseInside = true;

    if (event->button() == Qt::MiddleButton) {
        const HitArea hit = hitTest(pos);
        if (hit == HitArea::Tab || hit == HitArea::TabClose) {
            const int idx = tabIndexAt(pos);
            if (idx >= 0 && m_cfg.tabsClosable && m_entries[idx].item.closable) {
                requestCloseTab(idx, true);
                event->accept();
                return true;
            }
        }
        event->ignore();
        return true;
    }

    if (event->button() != Qt::LeftButton)
        return false;

    stopRepeatScroll();
    m_pressedControl = HitArea::None;
    m_pressedTabId = -1;
    m_pressedCloseId = -1;

    const HitArea hit = hitTest(pos);
    switch (hit) {
    case HitArea::TabClose: {
        const int idx = tabIndexAt(pos);
        if (idx >= 0) {
            m_pressedControl = HitArea::TabClose;
            m_pressedCloseId = m_entries[idx].item.id;
        }
        event->accept();
        break;
    }
    case HitArea::Tab: {
        const int idx = tabIndexAt(pos);
        if (idx >= 0 && m_entries[idx].item.enabled) {
            // 按下先不滚屏，避免边缘标签在准备拖拽时移开光标
            setCurrentIndex(idx, false);
            q_ptr->setFocus(Qt::MouseFocusReason);

            m_pressedControl = HitArea::Tab;
            m_pressedTabId = m_entries[idx].item.id;

            if (m_movable || m_canTearOutTabs) {
                DragState d;
                d.id = m_entries[idx].item.id;
                d.startPointerX = pos.x();
                d.startPointerY = pos.y();
                d.pointerX = pos.x();
                d.startScroll = m_scrollAnim.current;
                d.initialX = (idx < m_layout.slotX.size()) ? m_layout.slotX[idx] : m_entries[idx].x.current;
                d.currentX = d.initialX;
                d.draggedW = (idx < m_layout.slotW.size()) ? m_layout.slotW[idx] : m_entries[idx].w.current;
                d.grabOffsetInTab = QPointF(pos) - entryScreenRect(idx).topLeft();
                d.active = false;
                for (const Entry &en : m_entries)
                    d.originalIds.append(en.item.id);
                m_drag = d;
            }
        }
        event->accept();
        break;
    }
    case HitArea::ScrollLeft:
    case HitArea::ScrollRight: {
        const int dir = (hit == HitArea::ScrollLeft) ? -1 : 1;
        if (!scrollButtonDisabled(dir)) {
            m_pressedControl = hit;
            m_repeatDir = dir;
            m_repeatActive = true;
            m_hasLockedWidth = false;
            scrollByStep(dir * kScrollStepPx, true);
            m_repeatDelay->start();
        }
        event->accept();
        break;
    }
    case HitArea::AddButton:
    case HitArea::DropdownButton:
        m_pressedControl = hit;
        event->accept();
        break;
    case HitArea::Caption:
        return false; // 交由外层无边框窗口处理拖动
    default:
        return false;
    }

    updateHover(pos);
    q_ptr->update();
    return true;
}

void ExTabBarPrivate::mouseMove(QMouseEvent *event)
{
    if (m_dragTornOutPreview)
        return;

    const QPoint pos = eventPos(event);
    const QPoint globalPos = eventGlobalPos(event);
    m_hoverPos = pos;
    m_mouseInside = q_ptr->rect().contains(pos);

    const bool leftDown = (event->buttons() & Qt::LeftButton)
                          || (m_regrabbedMouse && isLeftMouseButtonPhysicallyDown());
    if (m_drag && leftDown) {
        m_drag->pointerX = pos.x();
        const bool exceeded = m_canTearOutTabs
                                  ? (qAbs(pos.x() - m_drag->startPointerX) >= kDragThresholdPx
                                     || qAbs(pos.y() - m_drag->startPointerY) >= kDragThresholdPx)
                                  : (qAbs(pos.x() - m_drag->startPointerX) >= kDragThresholdPx);
        if (!m_drag->active && exceeded) {
            m_hasLockedWidth = false;
            m_drag->active = true;
            m_edgeTimer->start();
            updateVisualTransitions(true);
        }
        if (m_drag->active) {
            if (m_canTearOutTabs && !isPointInsideTearOutKeepZone(globalPos)) {
                const int idx = indexOfId(m_drag->id);
                const QPointF grabOffset = m_drag->grabOffsetInTab;
                if (idx >= 0) {
                    event->accept();
                    startSystemDrag(idx, grabOffset);
                    return;
                }
            }
            if (m_movable && m_entries.size() > 1)
                updateDraggedPosition();
            event->accept();
            return;
        }
    } else if (m_regrabbedMouse && !leftDown) {
        releaseRegrabbedMouse();
        if (m_drag)
            finishDrag(false);
    }

    if (m_repeatActive && hitTest(pos) != m_pressedControl)
        stopRepeatScroll();

    updateHover(pos);
    event->accept();
}

bool ExTabBarPrivate::mouseRelease(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return false;

    // 忽略 QDrag::cancel() 在 Windows 上合成的假释放事件 (QTBUG-66447)
    if (m_ignoreNextSyntheticRelease) {
        m_ignoreNextSyntheticRelease = false;
        if ((event->buttons() & Qt::LeftButton) || isLeftMouseButtonPhysicallyDown()) {
            event->accept();
            return true;
        }
    }

    const QPoint pos = eventPos(event);
    m_hoverPos = pos;

    if (m_drag) {
        finishDrag(false);
        m_pressedControl = HitArea::None;
        m_pressedTabId = -1;
        m_pressedCloseId = -1;
        if (m_mouseInside)
            updateHover(pos);
        q_ptr->update();
        return true;
    }

    stopRepeatScroll();

    const HitArea pressed = m_pressedControl;
    const int pressedTabId = m_pressedTabId;
    const int pressedCloseId = m_pressedCloseId;
    const HitArea hit = hitTest(pos);

    m_pressedControl = HitArea::None;
    m_pressedTabId = -1;
    m_pressedCloseId = -1;

    switch (pressed) {
    case HitArea::Tab: {
        if (pressedTabId >= 0)
            ensureTabVisibleById(pressedTabId, true);
        break;
    }
    case HitArea::TabClose: {
        if (hit == HitArea::TabClose) {
            const int idx = tabIndexAt(pos);
            if (idx >= 0 && m_entries[idx].item.id == pressedCloseId)
                requestCloseTab(idx, true);
        }
        break;
    }
    case HitArea::AddButton: {
        if (hit == HitArea::AddButton) {
            m_hasLockedWidth = false;
            Q_EMIT q_ptr->newTabRequested();
        }
        break;
    }
    case HitArea::DropdownButton: {
        if (hit == HitArea::DropdownButton) {
            const QRectF r = currentDropdownButtonRect();
            const QPoint anchor = q_ptr->mapToGlobal(QPoint(qRound(r.left()), qRound(r.bottom()) + 4));
            Q_EMIT q_ptr->dropdownRequested(anchor);
        }
        break;
    }
    default:
        break;
    }

    if (m_mouseInside)
        updateHover(pos);
    else
        q_ptr->update();
    return true;
}

void ExTabBarPrivate::mouseDoubleClick(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const QPoint pos = eventPos(event);
        if (hitTest(pos) == HitArea::Caption) {
            Q_EMIT q_ptr->captionDoubleClicked();
            event->accept();
            return;
        }
    }
    // 其余区域按普通点击处理，支持连续点击关闭按钮
    q_ptr->mousePressEvent(event);
}

void ExTabBarPrivate::enter(const QPoint &pos)
{
    m_mouseInside = true;
    m_hoverPos = pos;
    updateHover(m_hoverPos);
}

void ExTabBarPrivate::leave()
{
    m_mouseInside = false;
    stopRepeatScroll();

    if (m_drag && m_drag->active)
        return;

    m_hoveredId = -1;
    m_hoverArea = HitArea::None;
    m_hoveringAddGroup = false;
    q_ptr->setCursor(Qt::ArrowCursor);
    updateVisualTransitions(true);
    q_ptr->update();

    unlockWidth();
}

bool ExTabBarPrivate::wheel(QWheelEvent *event)
{
    if (!m_layout.isOverflowing)
        return false;

#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QPointF p = event->position();
#else
    const QPointF p = event->posF();
#endif
    const bool inScrollZone = m_layout.viewportRect(m_cfg).contains(p)
                              || m_layout.scrollLeftRect(m_cfg).contains(p)
                              || m_layout.scrollRightRect(m_cfg).contains(p);
    if (!inScrollZone)
        return false;

    // 触控板逐像素滚动，普通滚轮用指数阻尼平滑滚动
    const QPoint pd = event->pixelDelta();
    if (!pd.isNull()) {
        const qreal delta = (qAbs(pd.x()) > qAbs(pd.y())) ? -pd.x() : -pd.y();
        if (delta != 0.0)
            scrollByStep(delta, false);
        event->accept();
        return true;
    }

    const QPoint angle = event->angleDelta();
    qreal delta = 0.0;
    if (qAbs(angle.x()) > qAbs(angle.y()))
        delta = -angle.x();
    else if (angle.y() != 0)
        delta = -angle.y();

    if (delta != 0.0)
        scrollByStep(delta, true, true);
    event->accept();
    return true;
}

bool ExTabBarPrivate::keyPress(QKeyEvent *event)
{
    const int count = static_cast<int>(m_entries.size());
    const int idx = indexOfId(m_currentId);

    if ((event->modifiers() & Qt::ControlModifier) && (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab)) {
        if (count > 1) {
            const bool backward = (event->key() == Qt::Key_Backtab)
                                  || (event->modifiers() & Qt::ShiftModifier);
            const int step = backward ? -1 : 1;
            for (int offset = 1; offset <= count; ++offset) {
                const int cand = (idx + step * offset + count) % count;
                if (m_entries[cand].item.enabled) {
                    m_keyboardFocus = true;
                    setCurrentIndex(cand, true);
                    event->accept();
                    return true;
                }
            }
        }
        return false;
    }

    if ((event->key() == Qt::Key_Delete)
        || ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_F4)) {
        if (idx >= 0 && m_cfg.tabsClosable && m_entries[idx].item.closable) {
            requestCloseTab(idx, false);
            event->accept();
            return true;
        }
        return false;
    }

    switch (event->key()) {
    case Qt::Key_Left:
    case Qt::Key_Right: {
        if (idx >= 0 && count > 1) {
            const int step = (event->key() == Qt::Key_Left) ? -1 : 1;
            for (int next = idx + step; next >= 0 && next < count; next += step) {
                if (m_entries[next].item.enabled) {
                    m_keyboardFocus = true;
                    setCurrentIndex(next, true);
                    event->accept();
                    return true;
                }
            }
        }
        break;
    }
    case Qt::Key_Escape: {
        if (m_drag && m_drag->active) {
            finishDrag(true);
            event->accept();
            return true;
        }
        break;
    }
    default:
        break;
    }
    return false;
}

bool ExTabBarPrivate::contextMenu(QContextMenuEvent *event)
{
    const int idx = tabIndexAt(event->pos());
    if (idx < 0)
        return false;
    Q_EMIT q_ptr->tabContextMenuRequested(idx, event->globalPos());
    event->accept();
    return true;
}

void ExTabBarPrivate::focusIn(QFocusEvent *event)
{
    switch (event->reason()) {
    case Qt::TabFocusReason:
    case Qt::BacktabFocusReason:
    case Qt::ShortcutFocusReason:
        m_keyboardFocus = true;
        break;
    default:
        m_keyboardFocus = false;
        break;
    }
    q_ptr->update();
}

void ExTabBarPrivate::focusOut()
{
    m_keyboardFocus = false;
    q_ptr->update();
}

bool ExTabBarPrivate::tooltip(QEvent *event)
{
    if (event->type() != QEvent::ToolTip)
        return false;
    auto *help = static_cast<QHelpEvent *>(event);
    const int idx = tabIndexAt(help->pos());
    if (idx >= 0) {
        const auto &item = m_entries[idx].item;
        const QString text = item.toolTip.isEmpty() ? item.title : item.toolTip;
        if (!text.isEmpty()) {
            const QRectF r = entryScreenRect(idx);
            QToolTip::showText(help->globalPos(), text, q_ptr, r.toAlignedRect());
            return true;
        }
    }
    QToolTip::hideText();
    return true;
}

void ExTabBarPrivate::resize()
{
    m_edgeTimer->stop();
    m_hasLockedWidth = false;

    const bool wasOverflowing = m_layout.isOverflowing;
    relayout(false, false);

    if (!wasOverflowing && m_layout.isOverflowing && m_currentId >= 0)
        ensureTabVisibleById(m_currentId, false);
}
