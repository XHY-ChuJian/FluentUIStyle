#include "extabview.h"
#include "extabview_p.h"
#include "extabbar_p.h"

#include <QPainter>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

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

ExTabView *ownerViewOfBar(ExTabBar *bar)
{
    if (!bar)
        return nullptr;
    if (ExTabBarPrivate *d = ExTabBarPrivate::get(bar))
        return qobject_cast<ExTabView *>(d->m_ownerView.data());
    return nullptr;
}

// 使用 tabActiveBg 自绘的内容区容器
class ContentSurfaceWidget : public QWidget {
public:
    explicit ContentSurfaceWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_OpaquePaintEvent, true);
    }

    void setSurfaceColor(const QColor &color)
    {
        if (m_color == color)
            return;
        m_color = color;
        setAttribute(Qt::WA_OpaquePaintEvent, m_color.alpha() == 255);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_color.alpha() == 0)
            return;
        QPainter p(this);
        p.fillRect(rect(), m_color);
    }

private:
    QColor m_color;
};

} // namespace

ExTabViewPrivate::ExTabViewPrivate(ExTabView *q)
    : q_ptr(q)
{
}

ExTabViewPrivate::~ExTabViewPrivate()
{
    detaching = true;
    if (bar) {
        if (ExTabBarPrivate *barD = ExTabBarPrivate::get(bar)) {
            if (barD->m_ownerView == q_ptr)
                barD->m_ownerView.clear();
            barD->m_transferHook = nullptr;
        }
    }
}

void ExTabViewPrivate::init()
{
    auto *root = new QVBoxLayout(q_ptr);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    bar = new ExTabBar(q_ptr);
    root->addWidget(bar);

    auto *surface = new ContentSurfaceWidget(q_ptr);
    contentSurface = surface;
    auto *surfaceLayout = new QVBoxLayout(contentSurface);
    surfaceLayout->setContentsMargins(0, 0, 0, 0);
    surfaceLayout->setSpacing(0);

    stack = new QStackedWidget(contentSurface);
    stack->setAutoFillBackground(false);
    surfaceLayout->addWidget(stack);
    root->addWidget(contentSurface, 1);

    q_ptr->setFocusProxy(bar);

    QObject::connect(bar, &ExTabBar::currentChanged, q_ptr, [this](int index) {
        syncCurrentPage();
        Q_EMIT q_ptr->currentChanged(index);
    });
    QObject::connect(bar, &ExTabBar::countChanged, q_ptr, &ExTabView::countChanged);
    QObject::connect(bar, &ExTabBar::tabCloseRequested, q_ptr, &ExTabView::tabCloseRequested);
    QObject::connect(bar, &ExTabBar::tabMoved, q_ptr, [this](int from, int to) {
        if (from >= 0 && from < pages.size() && to >= 0 && to < pages.size()) {
            moveItem(pages, from, to);
            reorderStackedWidget(from, to);
        }
        syncCurrentPage();
        Q_EMIT q_ptr->tabMoved(from, to);
    });
    QObject::connect(bar, &ExTabBar::newTabRequested, q_ptr, &ExTabView::newTabRequested);
    QObject::connect(bar, &ExTabBar::dropdownRequested, q_ptr, &ExTabView::dropdownRequested);
    QObject::connect(bar, &ExTabBar::tabContextMenuRequested, q_ptr,
                     &ExTabView::tabContextMenuRequested);
    QObject::connect(bar, &ExTabBar::captionDoubleClicked, q_ptr,
                     &ExTabView::captionDoubleClicked);
    QObject::connect(bar, &ExTabBar::lastTabClosed, q_ptr, &ExTabView::lastTabClosed);

    QObject::connect(bar, &ExTabBar::themeChanged, q_ptr, [this](const ExTabTheme &theme) {
        applyThemeToContent();
        Q_EMIT q_ptr->themeChanged(theme);
    });

    // 绑定宿主视图并注入跨栏迁移回调（支持 bar 被 takeTabBar() 移至外部标题栏）
    ExTabBarPrivate *barD = ExTabBarPrivate::get(bar);
    barD->m_ownerView = q_ptr;
    barD->m_transferHook =
        [this](ExTabBar *targetBar, int sourceIndex, int targetIndex, bool /*isTearOut*/) -> bool {
            ExTabView *targetView = ownerViewOfBar(targetBar);
            if (!targetView || targetView == q_ptr)
                return false;
            return transferTabToView(sourceIndex, targetView, targetIndex);
        };

    QObject::connect(bar, &ExTabBar::tabTearOutWindowRequested, q_ptr,
                     [this](ExTabTearOutWindowRequest *barReq) {
                         if (!barReq)
                             return;
                         ExTabViewTearOutWindowRequest viewReq;
                         viewReq.sourceIndex = barReq->sourceIndex;
                         viewReq.page = (barReq->sourceIndex >= 0 && barReq->sourceIndex < pages.size())
                                            ? pages.at(barReq->sourceIndex)
                                            : nullptr;
                         viewReq.item = barReq->item;
                         viewReq.globalPos = barReq->globalPos;
                         viewReq.suggestedWindowSize = barReq->suggestedWindowSize;
                         Q_EMIT q_ptr->tearOutWindowRequested(&viewReq);
                         if (viewReq.targetTabView && viewReq.targetTabView != q_ptr)
                             barReq->targetBar = viewReq.targetTabView->tabBar();
                     });

    QObject::connect(bar, &ExTabBar::tabTornOut, q_ptr,
                     [this](int /*sourceIndex*/, ExTabBar *targetBar, int targetIndex) {
                         ExTabView *targetView = ownerViewOfBar(targetBar);
                         QWidget *page = targetView ? targetView->widget(targetIndex) : nullptr;
                         Q_EMIT q_ptr->tabTornOut(page, targetView, targetIndex);
                     });

    QObject::connect(bar, &ExTabBar::externalTabDropping, q_ptr,
                     [this](ExTabExternalDropRequest *barReq) {
                         if (!barReq)
                             return;
                         ExTabView *srcView = ownerViewOfBar(barReq->sourceBar);
                         ExTabViewExternalDropRequest viewReq;
                         viewReq.sourceTabView = srcView;
                         viewReq.sourceIndex = barReq->sourceIndex;
                         viewReq.page = srcView ? srcView->widget(barReq->sourceIndex) : nullptr;
                         viewReq.item = barReq->item;
                         viewReq.dropIndex = barReq->dropIndex;
                         viewReq.allowDrop = barReq->allowDrop;
                         Q_EMIT q_ptr->externalTabDropping(&viewReq);
                         barReq->allowDrop = viewReq.allowDrop;
                     });

    QObject::connect(bar, &ExTabBar::externalTabDropped, q_ptr,
                     [this](ExTabBar *sourceBar, int /*sourceIndex*/, int dropIndex) {
                         ExTabView *srcView = ownerViewOfBar(sourceBar);
                         QWidget *page = q_ptr->widget(dropIndex);
                         Q_EMIT q_ptr->externalTabDropped(page, srcView, dropIndex);
                     });

    applyThemeToContent();
}

int ExTabViewPrivate::insertTabPage(int index, QWidget *page, const ExTabItem &item)
{
    if (!page)
        return -1;

    index = qBound(0, index, static_cast<int>(pages.size()));

    // 页面已存在时移至新位置
    const int existing = pages.indexOf(page);
    if (existing >= 0) {
        int target = index;
        if (target > existing)
            --target;
        {
            QSignalBlocker blocker(bar);
            bar->removeTab(existing);
            detachPage(existing, false);
        }
        index = qBound(0, target, static_cast<int>(pages.size()));
    }

    const int oldCurrent = bar->currentIndex();
    QWidget *oldPage = (oldCurrent >= 0 && oldCurrent < pages.size()) ? pages.at(oldCurrent) : nullptr;
    const int oldCount = static_cast<int>(pages.size());

    int newIndex = -1;
    {
        QSignalBlocker blocker(bar);
        newIndex = bar->insertTab(index, item);
        pages.insert(newIndex, page);
        stack->insertWidget(newIndex, page);
        QObject::disconnect(page, &QObject::destroyed, q_ptr, nullptr);
        QObject::connect(page, &QObject::destroyed, q_ptr,
                         [this](QObject *obj) { onPageDestroyed(obj); });
        syncCurrentPage();
    }

    if (static_cast<int>(pages.size()) != oldCount)
        Q_EMIT q_ptr->countChanged(static_cast<int>(pages.size()));

    const int newCurrent = bar->currentIndex();
    QWidget *newPage = (newCurrent >= 0 && newCurrent < pages.size()) ? pages.at(newCurrent) : nullptr;
    if (newCurrent != oldCurrent || newPage != oldPage)
        Q_EMIT q_ptr->currentChanged(newCurrent);

    return newIndex;
}

void ExTabViewPrivate::removeTabAt(int index)
{
    if (index < 0 || index >= pages.size())
        return;

    const int oldIdx = bar->currentIndex();
    QWidget *oldCurrent = (oldIdx >= 0 && oldIdx < pages.size()) ? pages.at(oldIdx) : nullptr;

    {
        QSignalBlocker blocker(bar);
        // 先移除标签以保留连续关闭时的宽度锁定
        bar->removeTab(index);
        detachPage(index, autoDelete);
        syncCurrentPage();
    }

    const int newIdx = bar->currentIndex();
    QWidget *newCurrent = (newIdx >= 0 && newIdx < pages.size()) ? pages.at(newIdx) : nullptr;

    Q_EMIT q_ptr->countChanged(static_cast<int>(pages.size()));
    if (newCurrent != oldCurrent || newIdx != oldIdx)
        Q_EMIT q_ptr->currentChanged(newIdx);
    if (pages.isEmpty())
        Q_EMIT q_ptr->lastTabClosed();
}

QWidget *ExTabViewPrivate::takeTabForTransfer(int index, ExTabItem *outItem)
{
    if (index < 0 || index >= pages.size())
        return nullptr;

    const int oldIdx = bar->currentIndex();
    QWidget *oldCurrent = (oldIdx >= 0 && oldIdx < pages.size()) ? pages.at(oldIdx) : nullptr;
    QWidget *takenPage = pages.at(index);

    {
        QSignalBlocker blocker(bar);
        ExTabBarPrivate::get(bar)->takeTabForTransfer(index, outItem);
        detachPage(index, false);
        syncCurrentPage();
    }

    const int newIdx = bar->currentIndex();
    QWidget *newCurrent = (newIdx >= 0 && newIdx < pages.size()) ? pages.at(newIdx) : nullptr;

    Q_EMIT q_ptr->countChanged(static_cast<int>(pages.size()));
    if (newCurrent != oldCurrent || newIdx != oldIdx)
        Q_EMIT q_ptr->currentChanged(newIdx);
    return takenPage;
}

int ExTabViewPrivate::insertTabFromTransfer(int index, QWidget *page, const ExTabItem &item)
{
    if (!page)
        return -1;

    const int oldCurrent = bar->currentIndex();
    QWidget *oldPage = (oldCurrent >= 0 && oldCurrent < pages.size()) ? pages.at(oldCurrent) : nullptr;
    const int oldCount = static_cast<int>(pages.size());

    int newIndex = -1;
    {
        QSignalBlocker blocker(bar);
        newIndex = ExTabBarPrivate::get(bar)->insertTabFromTransfer(index, item, true);
        pages.insert(newIndex, page);
        stack->insertWidget(newIndex, page);
        QObject::disconnect(page, &QObject::destroyed, q_ptr, nullptr);
        QObject::connect(page, &QObject::destroyed, q_ptr,
                         [this](QObject *obj) { onPageDestroyed(obj); });
        syncCurrentPage();
    }

    if (static_cast<int>(pages.size()) != oldCount)
        Q_EMIT q_ptr->countChanged(static_cast<int>(pages.size()));

    const int newCurrent = bar->currentIndex();
    QWidget *newPage = (newCurrent >= 0 && newCurrent < pages.size()) ? pages.at(newCurrent) : nullptr;
    if (newCurrent != oldCurrent || newPage != oldPage)
        Q_EMIT q_ptr->currentChanged(newCurrent);

    return newIndex;
}

bool ExTabViewPrivate::transferTabToView(int sourceIndex, ExTabView *targetView, int targetIndex)
{
    if (!targetView || targetView == q_ptr)
        return false;
    if (sourceIndex < 0 || sourceIndex >= pages.size())
        return false;

    ExTabItem item;
    QWidget *page = takeTabForTransfer(sourceIndex, &item);
    if (!page)
        return false;

    ExTabViewPrivate::get(targetView)->insertTabFromTransfer(targetIndex, page, item);
    return true;
}

void ExTabViewPrivate::clearAll()
{
    if (pages.isEmpty())
        return;

    const bool hadCurrent = (bar->currentIndex() >= 0);

    {
        QSignalBlocker blocker(bar);
        bar->clear();
        while (!pages.isEmpty())
            detachPage(static_cast<int>(pages.size()) - 1, autoDelete);
    }

    Q_EMIT q_ptr->countChanged(0);
    if (hadCurrent)
        Q_EMIT q_ptr->currentChanged(-1);
    Q_EMIT q_ptr->lastTabClosed();
}

void ExTabViewPrivate::detachPage(int index, bool deletePage)
{
    if (index < 0 || index >= pages.size())
        return;

    const bool prevDetaching = detaching;
    detaching = true;

    QWidget *page = pages.takeAt(index);
    if (page) {
        QObject::disconnect(page, &QObject::destroyed, q_ptr, nullptr);
        stack->removeWidget(page);
        if (deletePage) {
            page->deleteLater();
        } else {
            page->hide();
            page->setParent(nullptr);
        }
    }

    detaching = prevDetaching;
}

void ExTabViewPrivate::reorderStackedWidget(int from, int to)
{
    if (from < 0 || from >= stack->count() || to < 0 || to >= stack->count() || from == to)
        return;
    const QSignalBlocker blocker(stack);
    QWidget *w = stack->widget(from);
    if (!w)
        return;
    stack->removeWidget(w);
    stack->insertWidget(to, w);
}

void ExTabViewPrivate::syncCurrentPage()
{
    const int idx = bar->currentIndex();
    if (idx >= 0 && idx < pages.size() && pages.at(idx))
        stack->setCurrentWidget(pages.at(idx));
}

void ExTabViewPrivate::applyThemeToContent()
{
    auto *surface = static_cast<ContentSurfaceWidget *>(contentSurface);
    surface->setSurfaceColor(bar->theme().tabActiveBg);
}

void ExTabViewPrivate::onPageDestroyed(QObject *obj)
{
    if (detaching)
        return;
    for (int i = 0; i < pages.size(); ++i) {
        if (static_cast<QObject *>(pages.at(i)) == obj) {
            const int oldIdx = bar->currentIndex();
            pages.removeAt(i);
            const QSignalBlocker blocker(bar);
            bar->removeTab(i);
            syncCurrentPage();
            Q_EMIT q_ptr->countChanged(static_cast<int>(pages.size()));
            if (i == oldIdx || bar->currentIndex() != oldIdx)
                Q_EMIT q_ptr->currentChanged(bar->currentIndex());
            if (pages.isEmpty())
                Q_EMIT q_ptr->lastTabClosed();
            break;
        }
    }
}

ExTabView::ExTabView(QWidget *parent)
    : QWidget(parent)
    , d_ptr(new ExTabViewPrivate(this))
{
    d_ptr->init();
}

ExTabView::~ExTabView() = default;

int ExTabView::addTab(QWidget *page, const QString &label)
{
    return insertTab(count(), page, label);
}

int ExTabView::addTab(QWidget *page, const QIcon &icon, const QString &label)
{
    return insertTab(count(), page, icon, label);
}

int ExTabView::addTab(QWidget *page, const ExTabItem &item)
{
    return insertTab(count(), page, item);
}

int ExTabView::insertTab(int index, QWidget *page, const QString &label)
{
    ExTabItem item;
    item.title = label;
    return insertTab(index, page, item);
}

int ExTabView::insertTab(int index, QWidget *page, const QIcon &icon, const QString &label)
{
    ExTabItem item;
    item.title = label;
    item.icon = icon;
    return insertTab(index, page, item);
}

int ExTabView::insertTab(int index, QWidget *page, const ExTabItem &item)
{
    Q_D(ExTabView);
    return d->insertTabPage(index, page, item);
}

void ExTabView::removeTab(int index)
{
    Q_D(ExTabView);
    d->removeTabAt(index);
}

QWidget *ExTabView::takeTab(int index, ExTabItem *outItem)
{
    Q_D(ExTabView);
    return d->takeTabForTransfer(index, outItem);
}

int ExTabView::count() const
{
    Q_D(const ExTabView);
    return d->bar->count();
}

int ExTabView::currentIndex() const
{
    Q_D(const ExTabView);
    return d->bar->currentIndex();
}

QWidget *ExTabView::currentWidget() const
{
    return widget(currentIndex());
}

QWidget *ExTabView::widget(int index) const
{
    Q_D(const ExTabView);
    if (index < 0 || index >= d->pages.size())
        return nullptr;
    return d->pages.at(index);
}

int ExTabView::indexOf(QWidget *page) const
{
    if (!page)
        return -1;
    Q_D(const ExTabView);
    return d->pages.indexOf(page);
}

QString ExTabView::tabText(int index) const
{
    Q_D(const ExTabView);
    return d->bar->tabText(index);
}

void ExTabView::setTabText(int index, const QString &text)
{
    Q_D(ExTabView);
    d->bar->setTabText(index, text);
}

QIcon ExTabView::tabIcon(int index) const
{
    Q_D(const ExTabView);
    return d->bar->tabIcon(index);
}

void ExTabView::setTabIcon(int index, const QIcon &icon)
{
    Q_D(ExTabView);
    d->bar->setTabIcon(index, icon);
}

QString ExTabView::tabToolTip(int index) const
{
    Q_D(const ExTabView);
    return d->bar->tabToolTip(index);
}

void ExTabView::setTabToolTip(int index, const QString &toolTip)
{
    Q_D(ExTabView);
    d->bar->setTabToolTip(index, toolTip);
}

QVariant ExTabView::tabData(int index) const
{
    Q_D(const ExTabView);
    return d->bar->tabData(index);
}

void ExTabView::setTabData(int index, const QVariant &data)
{
    Q_D(ExTabView);
    d->bar->setTabData(index, data);
}

QColor ExTabView::tabColor(int index) const
{
    Q_D(const ExTabView);
    return d->bar->tabColor(index);
}

void ExTabView::setTabColor(int index, const QColor &color)
{
    Q_D(ExTabView);
    d->bar->setTabColor(index, color);
}

bool ExTabView::isTabClosable(int index) const
{
    Q_D(const ExTabView);
    return d->bar->isTabClosable(index);
}

void ExTabView::setTabClosable(int index, bool closable)
{
    Q_D(ExTabView);
    d->bar->setTabClosable(index, closable);
}

bool ExTabView::isTabEnabled(int index) const
{
    Q_D(const ExTabView);
    return d->bar->isTabEnabled(index);
}

void ExTabView::setTabEnabled(int index, bool enabled)
{
    Q_D(ExTabView);
    d->bar->setTabEnabled(index, enabled);
}

ExTabItem ExTabView::tabItem(int index) const
{
    Q_D(const ExTabView);
    return d->bar->tabItem(index);
}

void ExTabView::setTabWidthMode(TabWidthMode mode)
{
    Q_D(ExTabView);
    d->bar->setTabWidthMode(mode);
}

ExTabView::TabWidthMode ExTabView::tabWidthMode() const
{
    Q_D(const ExTabView);
    return d->bar->tabWidthMode();
}

void ExTabView::setCloseButtonOverlayMode(CloseButtonOverlayMode mode)
{
    Q_D(ExTabView);
    d->bar->setCloseButtonOverlayMode(mode);
}

ExTabView::CloseButtonOverlayMode ExTabView::closeButtonOverlayMode() const
{
    Q_D(const ExTabView);
    return d->bar->closeButtonOverlayMode();
}

void ExTabView::setAddButtonMode(AddButtonMode mode)
{
    Q_D(ExTabView);
    d->bar->setAddButtonMode(mode);
}

ExTabView::AddButtonMode ExTabView::addButtonMode() const
{
    Q_D(const ExTabView);
    return d->bar->addButtonMode();
}

void ExTabView::setDropdownHighlighted(bool highlighted)
{
    Q_D(ExTabView);
    d->bar->setDropdownHighlighted(highlighted);
}

bool ExTabView::isDropdownHighlighted() const
{
    Q_D(const ExTabView);
    return d->bar->isDropdownHighlighted();
}

void ExTabView::setTabsClosable(bool closable)
{
    Q_D(ExTabView);
    d->bar->setTabsClosable(closable);
}

bool ExTabView::tabsClosable() const
{
    Q_D(const ExTabView);
    return d->bar->tabsClosable();
}

void ExTabView::setMovable(bool movable)
{
    Q_D(ExTabView);
    d->bar->setMovable(movable);
}

bool ExTabView::isMovable() const
{
    Q_D(const ExTabView);
    return d->bar->isMovable();
}

void ExTabView::setCanTearOutTabs(bool enabled)
{
    Q_D(ExTabView);
    d->bar->setCanTearOutTabs(enabled);
}

bool ExTabView::canTearOutTabs() const
{
    Q_D(const ExTabView);
    return d->bar->canTearOutTabs();
}

void ExTabView::setTearOutThreshold(qreal threshold)
{
    Q_D(ExTabView);
    d->bar->setTearOutThreshold(threshold);
}

qreal ExTabView::tearOutThreshold() const
{
    Q_D(const ExTabView);
    return d->bar->tearOutThreshold();
}

void ExTabView::setActivateOnInsert(bool activate)
{
    Q_D(ExTabView);
    d->bar->setActivateOnInsert(activate);
}

bool ExTabView::activateOnInsert() const
{
    Q_D(const ExTabView);
    return d->bar->activateOnInsert();
}

void ExTabView::setAutoDeletePages(bool on)
{
    Q_D(ExTabView);
    d->autoDelete = on;
}

bool ExTabView::autoDeletePages() const
{
    Q_D(const ExTabView);
    return d->autoDelete;
}

void ExTabView::setTopPadding(qreal padding)
{
    Q_D(ExTabView);
    d->bar->setTopPadding(padding);
}

qreal ExTabView::topPadding() const
{
    Q_D(const ExTabView);
    return d->bar->topPadding();
}

void ExTabView::setTabHeight(qreal height)
{
    Q_D(ExTabView);
    d->bar->setTabHeight(height);
}

qreal ExTabView::tabHeight() const
{
    Q_D(const ExTabView);
    return d->bar->tabHeight();
}

qreal ExTabView::barHeight() const
{
    Q_D(const ExTabView);
    return d->bar->barHeight();
}

void ExTabView::setTabMinWidth(qreal width)
{
    Q_D(ExTabView);
    d->bar->setTabMinWidth(width);
}

qreal ExTabView::tabMinWidth() const
{
    Q_D(const ExTabView);
    return d->bar->tabMinWidth();
}

void ExTabView::setTabMaxWidth(qreal width)
{
    Q_D(ExTabView);
    d->bar->setTabMaxWidth(width);
}

qreal ExTabView::tabMaxWidth() const
{
    Q_D(const ExTabView);
    return d->bar->tabMaxWidth();
}

void ExTabView::setTrackPadding(qreal padding)
{
    Q_D(ExTabView);
    d->bar->setTrackPadding(padding);
}

qreal ExTabView::trackPadding() const
{
    Q_D(const ExTabView);
    return d->bar->trackPadding();
}

void ExTabView::setMinDragSpacerWidth(qreal width)
{
    Q_D(ExTabView);
    d->bar->setMinDragSpacerWidth(width);
}

qreal ExTabView::minDragSpacerWidth() const
{
    Q_D(const ExTabView);
    return d->bar->minDragSpacerWidth();
}

void ExTabView::setTabTopCornerRadius(qreal radius)
{
    Q_D(ExTabView);
    d->bar->setTabTopCornerRadius(radius);
}

qreal ExTabView::tabTopCornerRadius() const
{
    Q_D(const ExTabView);
    return d->bar->tabTopCornerRadius();
}

void ExTabView::setTabBottomCurveRadius(qreal radius)
{
    Q_D(ExTabView);
    d->bar->setTabBottomCurveRadius(radius);
}

qreal ExTabView::tabBottomCurveRadius() const
{
    Q_D(const ExTabView);
    return d->bar->tabBottomCurveRadius();
}

void ExTabView::setTabStripHeader(QWidget *widget)
{
    Q_D(ExTabView);
    d->bar->setTabStripHeader(widget);
}

QWidget *ExTabView::tabStripHeader() const
{
    Q_D(const ExTabView);
    return d->bar->tabStripHeader();
}

void ExTabView::setTabStripFooter(QWidget *widget)
{
    Q_D(ExTabView);
    d->bar->setTabStripFooter(widget);
}

QWidget *ExTabView::tabStripFooter() const
{
    Q_D(const ExTabView);
    return d->bar->tabStripFooter();
}

void ExTabView::setTheme(const ExTabTheme &theme)
{
    Q_D(ExTabView);
    d->bar->setTheme(theme);
}

const ExTabTheme &ExTabView::theme() const
{
    Q_D(const ExTabView);
    return d->bar->theme();
}

void ExTabView::setThemePreset(ExTabTheme::Preset preset)
{
    Q_D(ExTabView);
    d->bar->setThemePreset(preset);
}

void ExTabView::setFollowSystemTheme(bool follow)
{
    Q_D(ExTabView);
    d->bar->setFollowSystemTheme(follow);
}

bool ExTabView::followsSystemTheme() const
{
    Q_D(const ExTabView);
    return d->bar->followsSystemTheme();
}

void ExTabView::setSystemThemePair(const ExTabTheme &darkTheme, const ExTabTheme &lightTheme)
{
    Q_D(ExTabView);
    d->bar->setSystemThemePair(darkTheme, lightTheme);
}

ExTabBar *ExTabView::tabBar() const
{
    Q_D(const ExTabView);
    return d->bar;
}

ExTabBar *ExTabView::takeTabBar()
{
    Q_D(ExTabView);
    if (!d->bar)
        return nullptr;
    if (QLayout *lay = layout())
        lay->removeWidget(d->bar);
    if (d->bar->parentWidget() == this)
        d->bar->setParent(nullptr);
    return d->bar;
}

QStackedWidget *ExTabView::stackedWidget() const
{
    Q_D(const ExTabView);
    return d->stack;
}

ExTabView::HitArea ExTabView::hitTest(const QPoint &pos) const
{
    Q_D(const ExTabView);
    const QPoint barPos = d->bar->mapFrom(this, pos);
    return d->bar->hitTest(barPos);
}

void ExTabView::setCurrentIndex(int index)
{
    Q_D(ExTabView);
    if (index < -1 || index >= count())
        return;
    if (index == currentIndex())
        return;
    {
        QSignalBlocker blocker(d->bar);
        d->bar->setCurrentIndex(index);
        d->syncCurrentPage();
    }
    Q_EMIT currentChanged(currentIndex());
}

void ExTabView::setCurrentWidget(QWidget *page)
{
    const int idx = indexOf(page);
    if (idx >= 0)
        setCurrentIndex(idx);
}

void ExTabView::clear()
{
    Q_D(ExTabView);
    d->clearAll();
}
