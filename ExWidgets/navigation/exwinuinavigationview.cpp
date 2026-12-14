#include "exwinuinavigationview.h"

#include "exnavtreewidget.h"
#include "exstackedwidget.h"

#include <QEasingCurve>
#include <QEvent>
#include <QFont>
#include <QFrame>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QToolButton>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMath>

namespace
{
constexpr int NavigationPageRole = Qt::UserRole;

static void setPageIndexWithAnimation(QStackedWidget *stackedWidget, int pageIndex)
{
    if (!stackedWidget)
        return;

    if (ExStackedWidget *exStack = qobject_cast<ExStackedWidget *>(stackedWidget))
    {
        exStack->setCurrentIndex(pageIndex);
        return;
    }

    stackedWidget->setCurrentIndex(pageIndex);
}

// WinUI 3 风格手绘汉堡折叠按钮：像素对齐的三条圆头细横线 + 按下向中心微缩回弹动效
class NavPaneToggleButton final : public QToolButton
{
public:
    explicit NavPaneToggleButton(QWidget *parent = nullptr)
        : QToolButton(parent)
    {
        setAutoRaise(true);
        setCursor(Qt::PointingHandCursor);
        setToolButtonStyle(Qt::ToolButtonIconOnly);

        m_pressAnim = new QVariantAnimation(this);
        m_pressAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_pressAnim,
                &QVariantAnimation::valueChanged,
                this,
                [this](const QVariant &value)
                {
                    m_pressProgress = value.toReal();
                    update();
                });
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event && event->button() == Qt::LeftButton)
            animatePress(1.0, 100);
        QToolButton::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        animatePress(0.0, 160);
        QToolButton::mouseReleaseEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        if (!isDown())
            animatePress(0.0, 160);
        QToolButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        // 先由当前 QStyle 绘制按钮背景（保留悬停/按下底色与跨样式兼容）
        QStylePainter painter(this);
        QStyleOptionToolButton opt;
        initStyleOption(&opt);
        opt.text.clear();
        opt.icon = QIcon();
        painter.drawComplexControl(QStyle::CC_ToolButton, opt);

        // 直接复用同一个 QStylePainter 手绘三条像素对齐的圆头细横线
        painter.setRenderHint(QPainter::Antialiasing, true);

        QColor lineColor = opt.palette.color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText);
        if (isEnabled() && isDown())
            lineColor.setAlphaF(lineColor.alphaF() * 0.72);

        constexpr qreal kRestLength = 14.0;
        constexpr qreal kPressedLength = 9.0;
        constexpr qreal kLineGap = 5.0;
        constexpr qreal kLineThickness = 1.15;

        const qreal lineLength = kRestLength + (kPressedLength - kRestLength) * m_pressProgress;
        const qreal centerX = width() / 2.0;
        const qreal centerY = qFloor(height() / 2.0) + 0.5;
        const qreal leftX = centerX - lineLength / 2.0;
        const qreal rightX = centerX + lineLength / 2.0;

        QPen pen(lineColor, kLineThickness, Qt::SolidLine, Qt::RoundCap);
        painter.setPen(pen);
        painter.drawLine(QPointF(leftX, centerY - kLineGap), QPointF(rightX, centerY - kLineGap));
        painter.drawLine(QPointF(leftX, centerY), QPointF(rightX, centerY));
        painter.drawLine(QPointF(leftX, centerY + kLineGap), QPointF(rightX, centerY + kLineGap));
    }

private:
    void animatePress(qreal target, int durationMs)
    {
        if (!m_pressAnim)
            return;
        m_pressAnim->stop();
        m_pressAnim->setDuration(durationMs);
        m_pressAnim->setStartValue(m_pressProgress);
        m_pressAnim->setEndValue(target);
        m_pressAnim->start();
    }

    QVariantAnimation *m_pressAnim{nullptr};
    qreal m_pressProgress{0.0};
};
}

class ExWinUINavigationViewPrivate
{
public:
    QStackedWidget *stackedWidget{nullptr};
    QToolButton *paneToggleButton{nullptr};
    ExNavTreeWidget *mainNav{nullptr};
    ExNavTreeWidget *footerNav{nullptr};
    QFrame *line{nullptr};
    bool paneToggleButtonVisible{true};

    void syncPaneToggleButton(bool expanded) const
    {
        if (!paneToggleButton)
            return;

        const int buttonWidth = mainNav ? mainNav->compactWidth() : 44;
        int buttonHeight = mainNav ? mainNav->property("ItemHeight").toInt() : 38;
        if (buttonHeight <= 0)
            buttonHeight = 38;
        paneToggleButton->setFixedSize(buttonWidth, buttonHeight);
        paneToggleButton->setToolTip(expanded ? ExWinUINavigationView::tr("折叠导航")
                                              : ExWinUINavigationView::tr("展开导航"));
    }
};

ExWinUINavigationView::ExWinUINavigationView(QWidget *parent)
    : QWidget(parent), d_ptr(new ExWinUINavigationViewPrivate)
{
    Q_D(ExWinUINavigationView);
    setObjectName(QStringLiteral("ExWinUINavigationView"));

    d->mainNav = new ExNavTreeWidget(this);
    d->mainNav->setObjectName(QStringLiteral("mainNavView"));

    d->line = new QFrame(this);
    d->line->setObjectName(QStringLiteral("line"));
    d->line->setFrameShape(QFrame::HLine);
    d->line->setFrameShadow(QFrame::Plain);
    d->line->setLineWidth(1);
    d->line->setFixedHeight(1);
    d->line->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);

    d->footerNav = new ExNavTreeWidget(this);
    d->footerNav->setObjectName(QStringLiteral("footerNavView"));
    d->footerNav->setAnimated(false);
    d->footerNav->setAutoHeightByItemsEnabled(true);

    d->mainNav->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Expanding);
    d->mainNav->setIndentation(20);
    QFont mainFont = d->mainNav->font();
    mainFont.setPointSize(10);
    d->mainNav->setFont(mainFont);

    d->footerNav->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
    d->footerNav->setIndentation(20);
    d->footerNav->setFont(mainFont);

    auto *mainContainer = new QWidget(this);
    mainContainer->setAutoFillBackground(false);
    mainContainer->setAttribute(Qt::WA_StyledBackground, false);

    // 顶部内置手绘 WinUI 3 汉堡折叠按钮，与下方导航项紧凑列宽和行高对齐
    d->paneToggleButton = new NavPaneToggleButton(mainContainer);
    d->paneToggleButton->setObjectName(QStringLiteral("paneToggleButton"));

    auto *mainLayout = new QVBoxLayout(mainContainer);
    mainLayout->setContentsMargins(6, 6, 6, 0);
    mainLayout->setSpacing(4);
    mainLayout->addWidget(d->paneToggleButton, 0, Qt::AlignLeft);
    mainLayout->addWidget(d->mainNav, 1);

    auto *footerContainer = new QWidget(this);
    footerContainer->setAutoFillBackground(false);
    footerContainer->setAttribute(Qt::WA_StyledBackground, false);
    auto *footerLayout = new QVBoxLayout(footerContainer);
    footerLayout->setContentsMargins(6, 0, 6, 6);
    footerLayout->setSpacing(0);
    footerLayout->addWidget(d->footerNav);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addWidget(mainContainer, 1);
    lay->addWidget(d->line, 0);
    lay->addWidget(footerContainer, 0);

    d->syncPaneToggleButton(navigationExpanded());
    d->paneToggleButton->setVisible(d->paneToggleButtonVisible);

    connect(d->paneToggleButton,
            &QToolButton::clicked,
            this,
            [this]()
            {
                toggleNavigationExpanded(true);
            });

    connect(d->mainNav,
            &QTreeWidget::currentItemChanged,
            this,
            [this, d](QTreeWidgetItem *current, QTreeWidgetItem *)
            {
                handleCrossViewSelection(d->mainNav, d->footerNav, current);
            });
    connect(d->footerNav,
            &QTreeWidget::currentItemChanged,
            this,
            [this, d](QTreeWidgetItem *current, QTreeWidgetItem *)
            {
                handleCrossViewSelection(d->footerNav, d->mainNav, current);
            });

    connect(d->mainNav,
            &ExNavTreeWidget::pageIndexChanged,
            this,
            [this, d](int pageIndex)
            {
                setPageIndexWithAnimation(d->stackedWidget, pageIndex);
                emit pageIndexChanged(pageIndex);
            });
    connect(d->footerNav,
            &ExNavTreeWidget::pageIndexChanged,
            this,
            [this, d](int pageIndex)
            {
                setPageIndexWithAnimation(d->stackedWidget, pageIndex);
                emit pageIndexChanged(pageIndex);
            });
}

ExWinUINavigationView::~ExWinUINavigationView() = default;

ExNavTreeWidget *ExWinUINavigationView::mainNavView() const
{
    Q_D(const ExWinUINavigationView);
    return d->mainNav;
}

ExNavTreeWidget *ExWinUINavigationView::footerNavView() const
{
    Q_D(const ExWinUINavigationView);
    return d->footerNav;
}

QToolButton *ExWinUINavigationView::paneToggleButton() const
{
    Q_D(const ExWinUINavigationView);
    return d->paneToggleButton;
}

bool ExWinUINavigationView::isPaneToggleButtonVisible() const
{
    Q_D(const ExWinUINavigationView);
    return d->paneToggleButtonVisible;
}

void ExWinUINavigationView::setPaneToggleButtonVisible(bool visible)
{
    Q_D(ExWinUINavigationView);
    if (d->paneToggleButtonVisible == visible)
        return;

    d->paneToggleButtonVisible = visible;
    if (d->paneToggleButton)
        d->paneToggleButton->setVisible(visible);
    emit paneToggleButtonVisibleChanged(visible);
}

void ExWinUINavigationView::setStackedWidget(QStackedWidget *stack)
{
    Q_D(ExWinUINavigationView);
    d->stackedWidget = stack;
    setPageIndexWithAnimation(d->stackedWidget, selectedPageIndex());
}

QStackedWidget *ExWinUINavigationView::stackedWidget() const
{
    Q_D(const ExWinUINavigationView);
    return d->stackedWidget;
}

bool ExWinUINavigationView::setSelectedPageIndex(int pageIndex)
{
    Q_D(ExWinUINavigationView);
    const auto matchByPage = [pageIndex](QTreeWidgetItem *item)
    {
        return item && item->data(0, NavigationPageRole).toInt() == pageIndex;
    };

    for (QTreeWidgetItemIterator it(d->mainNav); *it; ++it)
    {
        if (matchByPage(*it))
        {
            d->mainNav->setCurrentItem(*it);
            return true;
        }
    }

    for (QTreeWidgetItemIterator it(d->footerNav); *it; ++it)
    {
        if (matchByPage(*it))
        {
            d->footerNav->setCurrentItem(*it);
            return true;
        }
    }

    return false;
}

int ExWinUINavigationView::selectedPageIndex() const
{
    Q_D(const ExWinUINavigationView);
    const auto itemPage = [](QTreeWidgetItem *item) -> int
    {
        if (!item)
            return -1;
        const QVariant pageData = item->data(0, NavigationPageRole);
        return pageData.isValid() ? pageData.toInt() : -1;
    };

    const int mainPage = itemPage(d->mainNav ? d->mainNav->currentItem() : nullptr);
    if (mainPage >= 0)
        return mainPage;
    return itemPage(d->footerNav ? d->footerNav->currentItem() : nullptr);
}

void ExWinUINavigationView::setNavigationExpanded(bool expanded)
{
    setNavigationExpanded(expanded, true);
}

void ExWinUINavigationView::setNavigationExpanded(bool expanded, bool animated)
{
    Q_D(ExWinUINavigationView);
    const bool wasExpanded = navigationExpanded();
    if (d->mainNav)
        d->mainNav->setNavigationExpanded(expanded, animated);
    if (d->footerNav)
        d->footerNav->setNavigationExpanded(expanded, animated);
    d->syncPaneToggleButton(expanded);
    if (wasExpanded != expanded)
        emit navigationExpandedChanged(expanded);
}

void ExWinUINavigationView::toggleNavigationExpanded(bool animated)
{
    setNavigationExpanded(!navigationExpanded(), animated);
}

bool ExWinUINavigationView::navigationExpanded() const
{
    Q_D(const ExWinUINavigationView);
    return d->mainNav && d->mainNav->navigationExpanded();
}

QTreeWidgetItem *ExWinUINavigationView::addNavigationItem(const QString &text,
                                                          int pageIndex,
                                                          const QString &iconCode)
{
    return addMainNavigationItem(text, pageIndex, iconCode);
}

QTreeWidgetItem *ExWinUINavigationView::addNavigationItem(const QString &text,
                                                          int pageIndex,
                                                          SegoeIcon::Type icon)
{
    return addMainNavigationItem(text, pageIndex, icon);
}

QTreeWidgetItem *ExWinUINavigationView::addMainNavigationItem(const QString &text,
                                                              int pageIndex,
                                                              const QString &iconCode)
{
    Q_D(ExWinUINavigationView);
    if (!d->mainNav)
        return nullptr;
    QTreeWidgetItem *item = d->mainNav->addNavigationItem(text, pageIndex, iconCode);
    if (item && !d->mainNav->currentItem() && d->mainNav->topLevelItemCount() == 1)
        d->mainNav->setCurrentItem(item);
    return item;
}

QTreeWidgetItem *ExWinUINavigationView::addMainNavigationItem(const QString &text,
                                                              int pageIndex,
                                                              SegoeIcon::Type icon)
{
    return addMainNavigationItem(text, pageIndex, ExFontIcon::iconString(icon));
}

QTreeWidgetItem *ExWinUINavigationView::addFooterNavigationItem(const QString &text,
                                                                int pageIndex,
                                                                const QString &iconCode)
{
    Q_D(ExWinUINavigationView);
    return d->footerNav ? d->footerNav->addNavigationItem(text, pageIndex, iconCode) : nullptr;
}

QTreeWidgetItem *ExWinUINavigationView::addFooterNavigationItem(const QString &text,
                                                                int pageIndex,
                                                                SegoeIcon::Type icon)
{
    return addFooterNavigationItem(text, pageIndex, ExFontIcon::iconString(icon));
}

void ExWinUINavigationView::setCurrentMainItem(QTreeWidgetItem *item)
{
    Q_D(ExWinUINavigationView);
    if (d->mainNav)
        d->mainNav->setCurrentItem(item);
}

void ExWinUINavigationView::clearFooterSelection()
{
    Q_D(ExWinUINavigationView);
    if (!d->footerNav)
        return;

    d->footerNav->clearSelection();
    d->footerNav->setCurrentIndex(QModelIndex());
}

void ExWinUINavigationView::handleCrossViewSelection(ExNavTreeWidget *activatedNav,
                                                     ExNavTreeWidget *peerNav,
                                                     QTreeWidgetItem *current)
{
    if (!current || !activatedNav || !peerNav || !peerNav->selectionModel() ||
        !peerNav->selectionModel()->hasSelection())
    {
        return;
    }

    const bool activatedIsFooter = (activatedNav == footerNavView());
    peerNav->setProperty("navigationDirection",
                         activatedIsFooter ? QStringLiteral("down") : QStringLiteral("up"));
    activatedNav->setProperty("navigationDirection",
                              activatedIsFooter ? QStringLiteral("up") : QStringLiteral("down"));

    peerNav->clearSelection();
    peerNav->setCurrentIndex(QModelIndex());
    if (peerNav->viewport())
        peerNav->viewport()->update();
}
