#pragma once

#include "extabbar.h"

#include <QFont>
#include <QRectF>
#include <QVector>

namespace ExTabMetrics {

constexpr qreal kDefaultTopPadding         = 8.0;
constexpr qreal kDefaultTabHeight          = 32.0;
constexpr qreal kDefaultTabMinWidth        = 100.0;
constexpr qreal kDefaultTabMaxWidth        = 240.0;
constexpr qreal kDefaultTrackPadding       = 4.0;
constexpr qreal kDefaultMinDragSpacer      = 48.0;
constexpr qreal kDefaultTopCornerRadius    = 8.0;
constexpr qreal kDefaultBottomCurveRadius  = 4.0;

constexpr qreal kTabPadLeft                = 8.0;
constexpr qreal kTabPadRightWithClose      = 4.0;
constexpr qreal kTabPadRightNoClose        = 8.0;
constexpr qreal kTabIconSize               = 16.0;
constexpr qreal kTabIconGap                = 10.0;
constexpr qreal kTabCloseWidth             = 32.0;
constexpr qreal kTabCloseHeight            = 24.0;
constexpr qreal kTabCloseGap               = 4.0;
constexpr qreal kCompactIconTabWidth       = 44.0;
constexpr qreal kCompactTextTabWidth       = 64.0;

constexpr qreal kDividerWidth              = 1.0;
constexpr qreal kDividerHeight             = 16.0;

constexpr qreal kControlButtonHeight       = 24.0;
constexpr qreal kControlCornerRadius       = 4.0;

constexpr qreal kScrollButtonWidth         = 32.0;
constexpr qreal kScrollButtonHeight        = 24.0;
constexpr qreal kScrollLeftOuterPad        = 8.0;
constexpr qreal kScrollViewportGap         = 3.0;
constexpr qreal kScrollRightOuterPad       = 8.0;

constexpr qreal kAddSingleWidth            = 32.0;
constexpr qreal kSplitPrimaryWidth         = 31.0;
constexpr qreal kSplitDividerWidth         = 1.0;
constexpr qreal kSplitSecondaryWidth       = 31.0;
constexpr qreal kAddGroupGapNonOverflow    = 4.0;

} // namespace ExTabMetrics

struct ExTabLayoutConfig {
    qreal topPadding          = ExTabMetrics::kDefaultTopPadding;
    qreal tabHeight           = ExTabMetrics::kDefaultTabHeight;
    qreal tabMinWidth         = ExTabMetrics::kDefaultTabMinWidth;
    qreal tabMaxWidth         = ExTabMetrics::kDefaultTabMaxWidth;
    qreal trackPadding        = ExTabMetrics::kDefaultTrackPadding;
    qreal minDragSpacerWidth  = ExTabMetrics::kDefaultMinDragSpacer;
    qreal topCornerRadius     = ExTabMetrics::kDefaultTopCornerRadius;
    qreal bottomCurveRadius   = ExTabMetrics::kDefaultBottomCurveRadius;

    ExTabBar::TabWidthMode widthMode = ExTabBar::TabWidthMode::Equal;
    ExTabBar::CloseButtonOverlayMode closeOverlayMode = ExTabBar::CloseButtonOverlayMode::Auto;
    ExTabBar::AddButtonMode addButtonMode = ExTabBar::AddButtonMode::Split;
    bool tabsClosable = true;

    qreal barHeight() const { return topPadding + tabHeight; }
    qreal controlTop() const { return topPadding + (tabHeight - ExTabMetrics::kControlButtonHeight) / 2.0; }
    qreal addGroupWidth() const;
};

struct ExTabLayoutItemInput {
    QString title;
    bool hasIcon = false;
    bool closable = true;
    bool isActive = false;
};

struct ExTabLayoutResult {
    bool isOverflowing = false;

    qreal headerX = 0.0;
    qreal headerW = 0.0;

    qreal scrollLeftX = 0.0;
    qreal viewportX = 0.0;
    qreal viewportW = 0.0;
    qreal scrollRightX = 0.0;

    qreal addGroupX = 0.0;
    qreal addGroupW = 0.0;

    qreal spacerX = 0.0;
    qreal spacerW = 0.0;

    qreal footerX = 0.0;
    qreal footerW = 0.0;

    qreal contentW = 0.0;
    qreal maxScroll = 0.0;
    qreal scrollOffset = 0.0;
    qreal equalTabW = 0.0;

    QVector<qreal> slotX; // 轨道坐标系下的各标签左边界
    QVector<qreal> slotW;

    QRectF scrollLeftRect(const ExTabLayoutConfig &cfg) const;
    QRectF scrollRightRect(const ExTabLayoutConfig &cfg) const;
    QRectF viewportRect(const ExTabLayoutConfig &cfg) const;
};

ExTabLayoutResult computeExTabLayout(const ExTabLayoutConfig &cfg,
                                     qreal barWidth,
                                     qreal headerWidth,
                                     qreal footerWidth,
                                     const QVector<ExTabLayoutItemInput> &items,
                                     const QFont &titleFont,
                                     const QFont &titleFontActive,
                                     bool hasLockedWidth,
                                     qreal lockedWidth,
                                     qreal desiredScroll);
