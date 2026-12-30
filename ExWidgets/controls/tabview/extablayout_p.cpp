#include "extablayout_p.h"

#include <QFontMetricsF>
#include <QtMath>

namespace {

qreal measureContentWidth(const ExTabLayoutConfig &cfg,
                          const ExTabLayoutItemInput &item,
                          const QFontMetricsF &fmNormal,
                          const QFontMetricsF &fmActive)
{
    using namespace ExTabMetrics;

    const bool canClose = cfg.tabsClosable && item.closable;
    const QFontMetricsF &fm = item.isActive ? fmActive : fmNormal;
    const qreal textW = qCeil(fm.horizontalAdvance(item.title));

    qreal w = kTabPadLeft;
    if (item.hasIcon)
        w += kTabIconSize + kTabIconGap;
    w += textW;
    if (canClose) {
        w += kTabCloseGap + kTabCloseWidth + kTabPadRightWithClose;
    } else {
        w += kTabPadRightNoClose;
    }
    return qBound(cfg.tabMinWidth, w, cfg.tabMaxWidth);
}

} // namespace

qreal ExTabLayoutConfig::addGroupWidth() const
{
    using namespace ExTabMetrics;
    switch (addButtonMode) {
    case ExTabBar::AddButtonMode::None:
        return 0.0;
    case ExTabBar::AddButtonMode::Single:
        return kAddSingleWidth;
    case ExTabBar::AddButtonMode::Split:
        return kSplitPrimaryWidth + kSplitDividerWidth + kSplitSecondaryWidth;
    }
    return 0.0;
}

QRectF ExTabLayoutResult::scrollLeftRect(const ExTabLayoutConfig &cfg) const
{
    if (!isOverflowing)
        return QRectF();
    return QRectF(scrollLeftX, cfg.controlTop(),
                  ExTabMetrics::kScrollButtonWidth,
                  ExTabMetrics::kScrollButtonHeight);
}

QRectF ExTabLayoutResult::scrollRightRect(const ExTabLayoutConfig &cfg) const
{
    if (!isOverflowing)
        return QRectF();
    return QRectF(scrollRightX, cfg.controlTop(),
                  ExTabMetrics::kScrollButtonWidth,
                  ExTabMetrics::kScrollButtonHeight);
}

QRectF ExTabLayoutResult::viewportRect(const ExTabLayoutConfig &cfg) const
{
    return QRectF(viewportX, 0.0, viewportW, cfg.barHeight());
}

ExTabLayoutResult computeExTabLayout(const ExTabLayoutConfig &cfg,
                                     qreal barWidth,
                                     qreal headerWidth,
                                     qreal footerWidth,
                                     const QVector<ExTabLayoutItemInput> &items,
                                     const QFont &titleFont,
                                     const QFont &titleFontActive,
                                     bool hasLockedWidth,
                                     qreal lockedWidth,
                                     qreal desiredScroll)
{
    using namespace ExTabMetrics;

    ExTabLayoutResult r;
    const int n = static_cast<int>(items.size());
    const qreal safeBarW = qMax<qreal>(0.0, barWidth);

    r.headerX = 0.0;
    r.headerW = qMax<qreal>(0.0, headerWidth);
    r.footerW = qMax<qreal>(0.0, footerWidth);
    r.footerX = qMax<qreal>(r.headerW, safeBarW - r.footerW);
    r.addGroupW = cfg.addGroupWidth();

    const qreal addGapNonOverflow = (r.addGroupW > 0.0) ? kAddGroupGapNonOverflow : 0.0;
    const qreal rightFixedNonOverflow = addGapNonOverflow + r.addGroupW + cfg.minDragSpacerWidth + r.footerW;
    const qreal maxViewportNoScroll = qMax<qreal>(0.0, safeBarW - r.headerW - rightFixedNonOverflow);

    // 计算自然/最小总宽以判断是否溢出
    QVector<qreal> widths(n, 0.0);
    qreal minTotalTabsW = 0.0;

    if (n > 0) {
        if (cfg.widthMode == ExTabBar::TabWidthMode::Equal) {
            minTotalTabsW = n * cfg.tabMinWidth;
        } else if (cfg.widthMode == ExTabBar::TabWidthMode::SizeToContent) {
            const QFontMetricsF fmNormal(titleFont);
            const QFontMetricsF fmActive(titleFontActive);
            for (int i = 0; i < n; ++i) {
                widths[i] = measureContentWidth(cfg, items[i], fmNormal, fmActive);
                minTotalTabsW += widths[i];
            }
        } else {
            for (int i = 0; i < n; ++i) {
                if (items[i].isActive) {
                    widths[i] = qBound(cfg.tabMinWidth, cfg.tabMaxWidth, cfg.tabMaxWidth);
                } else {
                    widths[i] = items[i].hasIcon ? kCompactIconTabWidth : kCompactTextTabWidth;
                }
                minTotalTabsW += widths[i];
            }
            // Compact 模式空间不足时，优先收缩激活标签至 tabMinWidth
            const qreal availTabsNoScroll = qMax<qreal>(0.0, maxViewportNoScroll - cfg.trackPadding * 2.0);
            if (minTotalTabsW > availTabsNoScroll) {
                qreal inactiveSum = 0.0;
                int activeIdx = -1;
                for (int i = 0; i < n; ++i) {
                    if (items[i].isActive)
                        activeIdx = i;
                    else
                        inactiveSum += widths[i];
                }
                if (activeIdx >= 0) {
                    const qreal activeAvail = availTabsNoScroll - inactiveSum;
                    widths[activeIdx] = qBound(cfg.tabMinWidth, activeAvail, cfg.tabMaxWidth);
                    minTotalTabsW = inactiveSum + widths[activeIdx];
                }
            }
        }
    }

    const qreal minContentW = (n > 0) ? (cfg.trackPadding * 2.0 + minTotalTabsW) : 0.0;
    r.isOverflowing = (n > 0) && (minContentW > maxViewportNoScroll + 0.01);

    // 计算视口、滚动按钮与新建按钮组位置
    if (r.isOverflowing) {
        const qreal leftScrollOuter = (r.headerW > 0.0) ? 4.0 : kScrollLeftOuterPad;
        const qreal rightAddGap = (r.addGroupW > 0.0) ? kScrollRightOuterPad : 0.0;

        r.scrollLeftX = r.headerW + leftScrollOuter;
        r.viewportX = r.scrollLeftX + kScrollButtonWidth + kScrollViewportGap;

        const qreal rightReserved = kScrollViewportGap + kScrollButtonWidth + rightAddGap
                                    + r.addGroupW + cfg.minDragSpacerWidth + r.footerW;
        r.viewportW = qMax<qreal>(0.0, safeBarW - r.viewportX - rightReserved);
        r.scrollRightX = r.viewportX + r.viewportW + kScrollViewportGap;
        r.addGroupX = r.scrollRightX + kScrollButtonWidth + rightAddGap;

        if (cfg.widthMode == ExTabBar::TabWidthMode::Equal) {
            r.equalTabW = cfg.tabMinWidth;
            for (int i = 0; i < n; ++i)
                widths[i] = cfg.tabMinWidth;
        }
    } else {
        r.viewportX = r.headerW;
        r.viewportW = maxViewportNoScroll;
        r.scrollLeftX = r.headerW;
        r.scrollRightX = 0.0;

        if (n > 0 && cfg.widthMode == ExTabBar::TabWidthMode::Equal) {
            const qreal availTabsW = qMax<qreal>(0.0, r.viewportW - cfg.trackPadding * 2.0);
            const qreal rawTabW = qBound(cfg.tabMinWidth, availTabsW / static_cast<qreal>(n), cfg.tabMaxWidth);
            // 宽度锁定时不放大，窗口缩小时仍按可用宽收缩
            const qreal effectiveW = hasLockedWidth ? qMin(lockedWidth, rawTabW) : rawTabW;
            r.equalTabW = effectiveW;
            for (int i = 0; i < n; ++i)
                widths[i] = effectiveW;
        }
    }

    // 汇总各标签坐标
    r.slotX.resize(n);
    r.slotW.resize(n);
    qreal cursor = cfg.trackPadding;
    for (int i = 0; i < n; ++i) {
        r.slotX[i] = cursor;
        r.slotW[i] = widths[i];
        cursor += widths[i];
    }
    r.contentW = (n > 0) ? (cursor + cfg.trackPadding) : 0.0;

    if (!r.isOverflowing) {
        r.addGroupX = r.viewportX + r.contentW + addGapNonOverflow;
    }

    r.maxScroll = qMax<qreal>(0.0, r.contentW - r.viewportW);
    r.scrollOffset = r.isOverflowing ? qBound<qreal>(0.0, desiredScroll, r.maxScroll) : 0.0;

    r.spacerX = r.addGroupX + r.addGroupW;
    r.spacerW = qMax<qreal>(0.0, r.footerX - r.spacerX);
    return r;
}
