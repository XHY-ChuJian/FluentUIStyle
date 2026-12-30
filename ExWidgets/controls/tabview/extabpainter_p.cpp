#include "extabpainter_p.h"

#include "extabbar_p.h"

#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QVariant>
#include <QWindow>
#include <QtMath>

#include <cmath>

namespace {

// Segoe Fluent Icons / Segoe MDL2 Assets 码点
constexpr ushort kGlyphCaretLeft    = 0xEDD9;
constexpr ushort kGlyphCaretRight   = 0xEDDA;
constexpr ushort kGlyphCancel       = 0xE711;
constexpr ushort kGlyphAdd          = 0xE710;
constexpr ushort kGlyphChevronDown  = 0xE96E;

constexpr int kScrollGlyphPx        = 8;
constexpr int kCloseGlyphPx         = 12;
constexpr int kAddGlyphPx           = 12;
constexpr int kChevronGlyphPx       = 10;

QColor lerpColor(const QColor &a, const QColor &b, qreal t)
{
    t = qBound<qreal>(0.0, t, 1.0);
    return QColor::fromRgbF(
        qBound<qreal>(0.0, a.redF() + (b.redF() - a.redF()) * t, 1.0),
        qBound<qreal>(0.0, a.greenF() + (b.greenF() - a.greenF()) * t, 1.0),
        qBound<qreal>(0.0, a.blueF() + (b.blueF() - a.blueF()) * t, 1.0),
        qBound<qreal>(0.0, a.alphaF() + (b.alphaF() - a.alphaF()) * t, 1.0));
}

// 激活标签填充路径（顶部圆角 + 底部外扩内凹弧，底部多延展 0.5px 避免高分屏细缝）
QPainterPath buildActiveTabFillPath(const QRectF &r, qreal rt, qreal rb)
{
    QPainterPath p;
    const qreal x = r.left();
    const qreal y = r.top();
    const qreal w = r.width();
    const qreal h = r.height();
    const qreal bottom = y + h;
    const qreal fillBottom = bottom + 0.5;

    const qreal effRb = qBound<qreal>(0.0, rb, h * 0.5);
    const qreal effRt = qBound<qreal>(0.0, rt, qMin(w * 0.5, qMax<qreal>(0.0, h - effRb)));

    p.moveTo(x - effRb, fillBottom);
    p.lineTo(x - effRb, bottom);
    if (effRb > 0.01) {
        p.arcTo(QRectF(x - 2.0 * effRb, bottom - 2.0 * effRb, 2.0 * effRb, 2.0 * effRb), 270.0, 90.0);
    } else {
        p.lineTo(x, bottom);
    }
    p.lineTo(x, y + effRt);
    if (effRt > 0.01) {
        p.arcTo(QRectF(x, y, 2.0 * effRt, 2.0 * effRt), 180.0, -90.0);
    }
    p.lineTo(x + w - effRt, y);
    if (effRt > 0.01) {
        p.arcTo(QRectF(x + w - 2.0 * effRt, y, 2.0 * effRt, 2.0 * effRt), 90.0, -90.0);
    }
    p.lineTo(x + w, bottom - effRb);
    if (effRb > 0.01) {
        p.arcTo(QRectF(x + w, bottom - 2.0 * effRb, 2.0 * effRb, 2.0 * effRb), 180.0, 90.0);
    } else {
        p.lineTo(x + w, bottom);
    }
    p.lineTo(x + w + effRb, fillBottom);
    p.closeSubpath();
    return p;
}

// 激活标签 1px 描边路径（底边开放，0.5px 中心对齐）
QPainterPath buildActiveTabStrokePath(const QRectF &r, qreal rt, qreal rb,
                                      qreal &outLeftEndX, qreal &outRightEndX)
{
    QPainterPath p;
    const qreal lx = r.left() + 0.5;
    const qreal rx = r.right() - 0.5;
    const qreal ty = r.top() + 0.5;
    const qreal by = r.bottom() - 0.5;
    const qreal spanW = qMax<qreal>(0.0, rx - lx);
    const qreal spanH = qMax<qreal>(0.0, by - ty);

    const qreal effRb = qBound<qreal>(0.0, rb, spanH * 0.5);
    const qreal effRt = qBound<qreal>(0.0, rt, qMin(spanW * 0.5, qMax<qreal>(0.0, spanH - effRb)));

    outLeftEndX = lx - effRb;
    outRightEndX = rx + effRb;

    p.moveTo(outLeftEndX, by);
    if (effRb > 0.01) {
        p.arcTo(QRectF(lx - 2.0 * effRb, by - 2.0 * effRb, 2.0 * effRb, 2.0 * effRb), 270.0, 90.0);
    } else {
        p.lineTo(lx, by);
    }
    p.lineTo(lx, ty + effRt);
    if (effRt > 0.01) {
        p.arcTo(QRectF(lx, ty, 2.0 * effRt, 2.0 * effRt), 180.0, -90.0);
    }
    p.lineTo(rx - effRt, ty);
    if (effRt > 0.01) {
        p.arcTo(QRectF(rx - 2.0 * effRt, ty, 2.0 * effRt, 2.0 * effRt), 90.0, -90.0);
    }
    p.lineTo(rx, by - effRb);
    if (effRb > 0.01) {
        p.arcTo(QRectF(rx, by - 2.0 * effRb, 2.0 * effRb, 2.0 * effRb), 180.0, 90.0);
    } else {
        p.lineTo(rx, by);
    }
    return p;
}

// 顶部圆角、底部平直路径
QPainterPath buildTopRoundedRectPath(const QRectF &r, qreal rt)
{
    QPainterPath p;
    const qreal x = r.left();
    const qreal y = r.top();
    const qreal w = r.width();
    const qreal h = r.height();
    const qreal effRt = qBound<qreal>(0.0, rt, qMin(w * 0.5, h));

    p.moveTo(x, y + h);
    p.lineTo(x, y + effRt);
    if (effRt > 0.01) {
        p.arcTo(QRectF(x, y, 2.0 * effRt, 2.0 * effRt), 180.0, -90.0);
    }
    p.lineTo(x + w - effRt, y);
    if (effRt > 0.01) {
        p.arcTo(QRectF(x + w - 2.0 * effRt, y, 2.0 * effRt, 2.0 * effRt), 90.0, -90.0);
    }
    p.lineTo(x + w, y + h);
    p.closeSubpath();
    return p;
}

// 仅左侧圆角路径
QPainterPath buildLeftRoundedRectPath(const QRectF &r, qreal rad)
{
    QPainterPath p;
    const qreal x = r.left();
    const qreal y = r.top();
    const qreal w = r.width();
    const qreal h = r.height();
    const qreal cr = qBound<qreal>(0.0, rad, qMin(w * 0.5, h * 0.5));

    p.moveTo(x + w, y);
    p.lineTo(x + cr, y);
    if (cr > 0.01)
        p.arcTo(QRectF(x, y, 2.0 * cr, 2.0 * cr), 90.0, 90.0);
    p.lineTo(x, y + h - cr);
    if (cr > 0.01)
        p.arcTo(QRectF(x, y + h - 2.0 * cr, 2.0 * cr, 2.0 * cr), 180.0, 90.0);
    p.lineTo(x + w, y + h);
    p.closeSubpath();
    return p;
}

// 仅右侧圆角路径
QPainterPath buildRightRoundedRectPath(const QRectF &r, qreal rad)
{
    QPainterPath p;
    const qreal x = r.left();
    const qreal y = r.top();
    const qreal w = r.width();
    const qreal h = r.height();
    const qreal cr = qBound<qreal>(0.0, rad, qMin(w * 0.5, h * 0.5));

    p.moveTo(x, y);
    p.lineTo(x + w - cr, y);
    if (cr > 0.01)
        p.arcTo(QRectF(x + w - 2.0 * cr, y, 2.0 * cr, 2.0 * cr), 90.0, -90.0);
    p.lineTo(x + w, y + h - cr);
    if (cr > 0.01)
        p.arcTo(QRectF(x + w - 2.0 * cr, y + h - 2.0 * cr, 2.0 * cr, 2.0 * cr), 0.0, -90.0);
    p.lineTo(x, y + h);
    p.closeSubpath();
    return p;
}

void drawGlyph(QPainter &p, const QFont &iconFont, const QRectF &rect, ushort code,
               int pixelSize, const QColor &color)
{
    QFont f = iconFont;
    f.setPixelSize(pixelSize);
    p.save();
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.setFont(f);
    p.setPen(color);
    p.drawText(rect, Qt::AlignCenter, QString(QChar(code)));
    p.restore();
}

QPixmap extractIconPixmap(const QIcon &icon, const QSize &logicalSize, qreal dpr,
                          QIcon::Mode mode, const QWidget *widget)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    Q_UNUSED(widget);
    return icon.pixmap(logicalSize, dpr, mode, QIcon::Off);
#else
    QWindow *win = widget ? widget->windowHandle() : nullptr;
    if (win)
        return icon.pixmap(win, logicalSize, mode, QIcon::Off);
    const QSize physSize(qMax(1, qRound(logicalSize.width() * dpr)),
                         qMax(1, qRound(logicalSize.height() * dpr)));
    QPixmap pm = icon.pixmap(physSize, mode, QIcon::Off);
    if (!pm.isNull())
        pm.setDevicePixelRatio(dpr);
    return pm;
#endif
}

// 按当前设备像素比提取并对齐整数物理像素绘制图标
void drawCrispIcon(QPainter &p, const QIcon &icon, const QRectF &logicalRect,
                   qreal dpr, bool enabled, const QWidget *widget = nullptr)
{
    if (icon.isNull())
        return;
    if (dpr <= 0.0)
        dpr = 1.0;

    const QIcon::Mode mode = enabled ? QIcon::Normal : QIcon::Disabled;
    const QSize logicalSize(qRound(logicalRect.width()), qRound(logicalRect.height()));
    if (logicalSize.isEmpty())
        return;

    QPixmap pm = extractIconPixmap(icon, logicalSize, dpr, mode, widget);
    if (pm.isNull())
        return;

    const QSize targetPhysSize(qMax(1, qRound(logicalRect.width() * dpr)),
                               qMax(1, qRound(logicalRect.height() * dpr)));

    if (pm.size() != targetPhysSize) {
        const QPixmap hiRes = extractIconPixmap(icon, logicalSize * 2, dpr, mode, widget);
        const QPixmap &src = (hiRes.width() > pm.width() && hiRes.height() > pm.height()) ? hiRes : pm;
        pm = src.scaled(targetPhysSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        pm.setDevicePixelRatio(dpr);
    }

    const qreal pmDpr = (pm.devicePixelRatioF() > 0.0) ? pm.devicePixelRatioF() : 1.0;
    const qreal drawW = pm.width() / pmDpr;
    const qreal drawH = pm.height() / pmDpr;
    const qreal physX = std::round((logicalRect.left() + (logicalRect.width() - drawW) * 0.5) * dpr);
    const qreal physY = std::round((logicalRect.top() + (logicalRect.height() - drawH) * 0.5) * dpr);

    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawPixmap(QPointF(physX / dpr, physY / dpr), pm);
    p.restore();
}

void drawBottomSegment(QPainter &p, qreal x1, qreal x2, qreal y, const QColor &color)
{
    if (x2 <= x1 + 0.01 || color.alpha() == 0)
        return;
    p.save();
    QPen pen(color, 1.0);
    pen.setCapStyle(Qt::FlatCap);
    p.setPen(pen);
    p.drawLine(QPointF(x1, y), QPointF(x2, y));
    p.restore();
}

void drawTabContent(QPainter &p, const ExTabBarPrivate &d, int index, const QRectF &tabRect,
                    bool isActive, bool isHovered, bool isPressed, bool isDragging)
{
    using namespace ExTabMetrics;
    const auto &e = d.m_entries[index];
    const auto &theme = d.m_theme;
    const auto colors = ExTabColorUtil::resolveTabColors(theme, e.item.tabColor);

    QColor fg;
    if (!e.item.enabled) {
        fg = theme.textDisabled;
    } else if (isActive || isDragging) {
        fg = colors.activeFg;
    } else if (isPressed) {
        fg = colors.pressedFg;
    } else {
        fg = lerpColor(colors.inactiveFg, colors.hoverFg, e.hoverAlpha.current);
    }

    const bool compactCollapsed =
        (d.m_cfg.widthMode == ExTabBar::TabWidthMode::Compact) && !isActive && !isDragging;
    const bool hasIcon = !e.item.icon.isNull();

    const qreal dpr = d.q_ptr->devicePixelRatioF();

    if (compactCollapsed && hasIcon) {
        const qreal iconX = tabRect.left() + (tabRect.width() - kTabIconSize) / 2.0;
        const qreal iconY = tabRect.top() + (tabRect.height() - kTabIconSize) / 2.0;
        drawCrispIcon(p, e.item.icon, QRectF(iconX, iconY, kTabIconSize, kTabIconSize), dpr, e.item.enabled, d.q_ptr);
        return;
    }

    qreal contentLeft = tabRect.left() + kTabPadLeft;
    if (hasIcon) {
        const qreal iconY = tabRect.top() + (tabRect.height() - kTabIconSize) / 2.0;
        const QRectF iconRect(contentLeft, iconY, kTabIconSize, kTabIconSize);
        drawCrispIcon(p, e.item.icon, iconRect, dpr, e.item.enabled, d.q_ptr);
        contentLeft = iconRect.right() + kTabIconGap;
    }

    const bool showClose = !compactCollapsed && d.shouldShowCloseButton(index);
    QRectF closeRect;
    if (showClose) {
        const qreal btnH = qMin(kTabCloseHeight, qMax<qreal>(16.0, tabRect.height() - 4.0));
        closeRect = QRectF(tabRect.right() - kTabPadRightWithClose - kTabCloseWidth,
                           tabRect.top() + (tabRect.height() - btnH) / 2.0,
                           kTabCloseWidth,
                           btnH);
    }
    const qreal titleRight = showClose ? (closeRect.left() - kTabCloseGap)
                                       : (tabRect.right() - kTabPadRightNoClose);
    const qreal titleW = titleRight - contentLeft;

    if (titleW > 0.0 && !e.item.title.isEmpty()) {
        const QRectF textRect(contentLeft, tabRect.top(), titleW, tabRect.height());
        const QFont &font = (isActive || isDragging) ? d.m_titleFontActive : d.m_titleFont;
        p.save();
        p.setClipRect(textRect, Qt::IntersectClip);
        p.setFont(font);
        p.setPen(fg);
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, e.item.title);
        p.restore();
    }

    if (!showClose)
        return;

    const bool closeHovered = (d.m_hoverArea == ExTabBar::HitArea::TabClose)
                              && (d.m_hoveredId == e.item.id)
                              && !isDragging;
    const bool closePressed = (d.m_pressedControl == ExTabBar::HitArea::TabClose)
                              && (d.m_pressedCloseId == e.item.id)
                              && closeHovered;

    if (closePressed) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(theme.btnPressedBg);
        p.drawRoundedRect(closeRect, kControlCornerRadius, kControlCornerRadius);
        p.restore();
    } else if (e.closeHoverAlpha.current > 0.005) {
        QColor bg = theme.btnHoverBg;
        bg.setAlphaF(bg.alphaF() * e.closeHoverAlpha.current);
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(closeRect, kControlCornerRadius, kControlCornerRadius);
        p.restore();
    }

    QColor closeFg = e.item.tabColor.isValid() ? fg : theme.btnForeground;
    if (!e.item.enabled) {
        closeFg = theme.textDisabled;
    } else if (closePressed) {
        closeFg = e.item.tabColor.isValid() ? colors.pressedFg : theme.btnForegroundPressed;
    } else if (closeHovered || isActive || isHovered) {
        closeFg = e.item.tabColor.isValid() ? (isActive ? colors.activeFg : colors.hoverFg)
                                            : theme.btnForegroundHover;
    }

    drawGlyph(p, d.m_iconFont, closeRect, kGlyphCancel, kCloseGlyphPx, closeFg);
}

void drawDivider(QPainter &p, const ExTabBarPrivate &d, const QRectF &tabRect, qreal alpha)
{
    if (alpha <= 0.005)
        return;
    using namespace ExTabMetrics;
    QColor c = d.m_theme.dividerColor;
    c.setAlphaF(c.alphaF() * alpha);
    const qreal x = tabRect.right() - kDividerWidth;
    const qreal y = tabRect.top() + (tabRect.height() - kDividerHeight) / 2.0;
    p.fillRect(QRectF(x, y, kDividerWidth, kDividerHeight), c);
}

void drawSimpleToolButton(QPainter &p, const ExTabBarPrivate &d, const QRectF &rect,
                          ushort glyph, int pixelSize, ExTabBar::HitArea area, bool disabled)
{
    using namespace ExTabMetrics;
    const auto &theme = d.m_theme;
    const bool hovered = !disabled && (d.m_hoverArea == area);
    const bool pressed = hovered && (d.m_pressedControl == area);

    if (hovered || pressed) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(pressed ? theme.btnPressedBg : theme.btnHoverBg);
        p.drawRoundedRect(rect, kControlCornerRadius, kControlCornerRadius);
        p.restore();
    }

    QColor fg = theme.btnForeground;
    if (disabled)
        fg = theme.btnForegroundDisabled;
    else if (pressed)
        fg = theme.btnForegroundPressed;
    else if (hovered)
        fg = theme.btnForegroundHover;

    drawGlyph(p, d.m_iconFont, rect, glyph, pixelSize, fg);
}

void drawSplitAddButton(QPainter &p, const ExTabBarPrivate &d)
{
    using namespace ExTabMetrics;
    const auto &theme = d.m_theme;
    const QRectF addRect = d.currentAddButtonRect();
    const QRectF dropRect = d.currentDropdownButtonRect();

    const bool addHovered = (d.m_hoverArea == ExTabBar::HitArea::AddButton);
    const bool addPressed = addHovered && (d.m_pressedControl == ExTabBar::HitArea::AddButton);
    const bool dropHovered = (d.m_hoverArea == ExTabBar::HitArea::DropdownButton);
    const bool dropPressed = (dropHovered && (d.m_pressedControl == ExTabBar::HitArea::DropdownButton))
                             || d.m_dropdownHighlighted;

    if (addPressed || addHovered) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(addPressed ? theme.btnPressedBg : theme.btnHoverBg);
        p.fillPath(buildLeftRoundedRectPath(addRect, kControlCornerRadius), p.brush());
        p.restore();
    }
    const QColor addFg = addPressed ? theme.btnForegroundPressed
                       : addHovered ? theme.btnForegroundHover
                                    : theme.btnForeground;
    drawGlyph(p, d.m_iconFont, addRect, kGlyphAdd, kAddGlyphPx, addFg);

    const qreal sepX = addRect.right();
    p.fillRect(QRectF(sepX, addRect.top(), kSplitDividerWidth, addRect.height()), theme.splitDividerColor);

    if (dropPressed || dropHovered) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(dropPressed ? theme.btnPressedBg : theme.btnHoverBg);
        p.fillPath(buildRightRoundedRectPath(dropRect, kControlCornerRadius), p.brush());
        p.restore();
    }
    const QColor dropFg = dropPressed ? theme.btnForegroundPressed
                        : dropHovered ? theme.btnForegroundHover
                                      : theme.btnForeground;
    drawGlyph(p, d.m_iconFont, dropRect, kGlyphChevronDown, kChevronGlyphPx, dropFg);
}

} // namespace

namespace ExTabPainter {

void paintTabBar(QPainter &p, const ExTabBarPrivate &d)
{
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const qreal barW = d.q_ptr->width();
    const qreal barH = d.q_ptr->height();
    const qreal bottomY = barH - 0.5;
    const auto &theme = d.m_theme;
    const auto &cfg = d.m_cfg;

    // 背景
    const QColor barBg = d.effectiveBarBg();
    if (barBg.alpha() > 0) {
        p.fillRect(QRectF(0.0, 0.0, barW, barH), barBg);
    }

    const int curIdx = d.indexOfId(d.m_currentId);
    const int dragIdx = (d.m_drag && d.m_drag->active) ? d.indexOfId(d.m_drag->id) : -1;
    const bool isDragging = (dragIdx >= 0);

    const qreal vpX = d.m_layout.viewportX;
    const qreal vpW = d.m_layout.viewportW;
    const qreal vpRight = vpX + vpW;

    // 视口外底边线
    drawBottomSegment(p, 0.0, vpX, bottomY, theme.bottomBorderColor);
    drawBottomSegment(p, vpRight, barW, bottomY, theme.bottomBorderColor);

    // 标签视口
    p.save();
    p.setClipRect(QRectF(vpX, 0.0, vpW, barH));

    // 非激活且非拖拽标签
    for (int i = 0; i < d.m_entries.size(); ++i) {
        if (i == curIdx || i == dragIdx)
            continue;

        const auto &e = d.m_entries[i];
        const QRectF r = d.entryScreenRect(i);
        if (r.right() + cfg.bottomCurveRadius < vpX || r.left() - cfg.bottomCurveRadius > vpRight)
            continue;

        const bool hovered = (e.item.id == d.m_hoveredId);
        const bool pressed = (d.m_pressedControl == ExTabBar::HitArea::Tab)
                             && (d.m_pressedTabId == e.item.id)
                             && hovered;
        const auto colors = ExTabColorUtil::resolveTabColors(theme, e.item.tabColor);

        QColor bg = Qt::transparent;
        if (pressed) {
            bg = colors.pressedBg;
        } else if (e.item.tabColor.isValid()) {
            bg = lerpColor(colors.inactiveBg, colors.hoverBg, e.hoverAlpha.current);
        } else if (e.hoverAlpha.current > 0.005) {
            bg = colors.hoverBg;
            bg.setAlphaF(bg.alphaF() * e.hoverAlpha.current);
        }

        if (bg.alpha() > 0) {
            p.fillPath(buildTopRoundedRectPath(r, cfg.topCornerRadius), bg);
        }

        drawTabContent(p, d, i, r, false, hovered, pressed, false);
        drawDivider(p, d, r, e.dividerAlpha.current);
    }

    // 激活标签与视口内底边线
    if (!isDragging && curIdx < 0) {
        drawBottomSegment(p, vpX, vpRight, bottomY, theme.bottomBorderColor);
    }
    if (curIdx >= 0 && curIdx != dragIdx) {
        const auto &e = d.m_entries[curIdx];
        const QRectF r = d.entryScreenRect(curIdx);
        const auto colors = ExTabColorUtil::resolveTabColors(theme, e.item.tabColor);

        qreal strokeLeftEnd = r.left();
        qreal strokeRightEnd = r.right();
        const QPainterPath strokePath = buildActiveTabStrokePath(
            r, cfg.topCornerRadius, cfg.bottomCurveRadius, strokeLeftEnd, strokeRightEnd);

        if (!isDragging) {
            drawBottomSegment(p, vpX, qMin(vpRight, strokeLeftEnd), bottomY, theme.bottomBorderColor);
            drawBottomSegment(p, qMax(vpX, strokeRightEnd), vpRight, bottomY, theme.bottomBorderColor);
        }

        p.fillPath(buildActiveTabFillPath(r, cfg.topCornerRadius, cfg.bottomCurveRadius), colors.activeBg);

        if (theme.bottomBorderColor.alpha() > 0) {
            p.save();
            p.setBrush(Qt::NoBrush);
            QPen pen(theme.bottomBorderColor, 1.0);
            pen.setJoinStyle(Qt::RoundJoin);
            pen.setCapStyle(Qt::FlatCap);
            p.setPen(pen);
            p.drawPath(strokePath);
            p.restore();
        }

        const bool hovered = (e.item.id == d.m_hoveredId);
        drawTabContent(p, d, curIdx, r, true, hovered, false, false);

        if (d.m_keyboardFocus && d.q_ptr->hasFocus()) {
            p.save();
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(theme.focusRing, 1.0));
            const QRectF ring = r.adjusted(2.5, 2.5, -2.5, -2.5);
            p.drawPath(buildTopRoundedRectPath(ring, qMax<qreal>(0.0, cfg.topCornerRadius - 2.0)));
            p.restore();
        }
    }

    // 拖拽中标签
    if (isDragging) {
        const auto &e = d.m_entries[dragIdx];
        // 已拖出至系统拖放时留在原槽位淡出占位
        const QRectF r = d.m_dragTornOutPreview
                             ? QRectF(d.m_layout.viewportX + e.x.current - d.m_scrollAnim.current,
                                      cfg.topPadding,
                                      e.w.current,
                                      cfg.tabHeight)
                             : d.entryScreenRect(dragIdx);
        const auto colors = ExTabColorUtil::resolveTabColors(theme, e.item.tabColor);

        p.save();
        if (d.m_dragTornOutPreview)
            p.setOpacity(0.35);

        // 预合成到栏底色，避免跨越其他标签时透出底层文字
        const QColor dragFill = (barBg.alpha() == 255)
                                    ? ExTabColorUtil::blendOver(colors.hoverBg, barBg)
                                    : colors.hoverBg;
        p.fillPath(buildTopRoundedRectPath(r, cfg.topCornerRadius), dragFill);

        drawTabContent(p, d, dragIdx, r, true, true, false, true);
        p.restore();
        drawBottomSegment(p, vpX, vpRight, bottomY, theme.bottomBorderColor);
    }

    // 外部拖入插入指示线
    if (d.m_externalDropIndicatorIndex >= 0) {
        qreal indicatorX = vpX + cfg.trackPadding;
        if (!d.m_entries.isEmpty()) {
            const int idx = qBound(0, d.m_externalDropIndicatorIndex, static_cast<int>(d.m_entries.size()));
            if (idx < d.m_entries.size())
                indicatorX = d.entryScreenRect(idx).left();
            else
                indicatorX = d.entryScreenRect(static_cast<int>(d.m_entries.size()) - 1).right();
        }
        indicatorX = qBound(vpX + 2.0, indicatorX, vpRight - 2.0);

        QColor accent;
        if (auto *app = QCoreApplication::instance()) {
            const QColor custom = app->property("_q_accent_color").value<QColor>();
            if (custom.isValid())
                accent = custom;
        }
        if (!accent.isValid()) {
            const bool darkBar = !ExTabColorUtil::isLightColor(theme.barBg);
            accent = darkBar ? QColor(0x60, 0xcd, 0xff) : QColor(0x00, 0x5f, 0xb8);
        }
        const qreal lineW = 2.5;
        const qreal lineTop = cfg.topPadding + 4.0;
        const qreal lineH = qMax<qreal>(12.0, cfg.tabHeight - 8.0);
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawRoundedRect(QRectF(indicatorX - lineW * 0.5, lineTop, lineW, lineH), 1.25, 1.25);
        p.restore();
    }

    p.restore();

    // 滚动按钮与新建按钮
    if (d.m_layout.isOverflowing) {
        drawSimpleToolButton(p, d, d.m_layout.scrollLeftRect(cfg),
                             kGlyphCaretLeft, kScrollGlyphPx,
                             ExTabBar::HitArea::ScrollLeft, d.scrollButtonDisabled(-1));
        drawSimpleToolButton(p, d, d.m_layout.scrollRightRect(cfg),
                             kGlyphCaretRight, kScrollGlyphPx,
                             ExTabBar::HitArea::ScrollRight, d.scrollButtonDisabled(1));
    }

    if (cfg.addButtonMode == ExTabBar::AddButtonMode::Split) {
        drawSplitAddButton(p, d);
    } else if (cfg.addButtonMode == ExTabBar::AddButtonMode::Single) {
        drawSimpleToolButton(p, d, d.currentAddButtonRect(),
                             kGlyphAdd, kAddGlyphPx,
                             ExTabBar::HitArea::AddButton, false);
    }
}

QPixmap renderDragPixmap(const ExTabItem &item,
                         const ExTabTheme &theme,
                         const QFont &titleFont,
                         const QSizeF &cardSize,
                         qreal cornerRadius,
                         qreal dpr,
                         const QPointF &grabOffset,
                         QPoint *outHotSpot)
{
    using namespace ExTabMetrics;
    constexpr int kShadowMargin = 8;

    const qreal safeDpr = qMax<qreal>(1.0, dpr);
    const QSizeF clampedSize(qBound<qreal>(110.0, cardSize.width(), 260.0),
                             qBound<qreal>(24.0, cardSize.height(), 64.0));
    const qreal radius = qBound<qreal>(4.0, cornerRadius, 12.0);
    const QSize logicalSize(qCeil(clampedSize.width()) + kShadowMargin * 2,
                            qCeil(clampedSize.height()) + kShadowMargin * 2);

    QPixmap pm(qMax(1, qRound(logicalSize.width() * safeDpr)),
               qMax(1, qRound(logicalSize.height() * safeDpr)));
    pm.setDevicePixelRatio(safeDpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    p.setOpacity(0.92);

    const QRectF cardRect(kShadowMargin, kShadowMargin, clampedSize.width(), clampedSize.height());

    // 阴影
    for (int i = 3; i >= 1; --i) {
        const QRectF shadowRect = cardRect.adjusted(-i * 0.8, i * 0.6, i * 0.8, i * 1.4);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 26 - i * 6));
        p.drawRoundedRect(shadowRect, radius + i * 0.6, radius + i * 0.6);
    }

    const auto colors = ExTabColorUtil::resolveTabColors(theme, item.tabColor);
    QColor fillColor = colors.activeBg;
    if (fillColor.alpha() < 220) {
        const QColor base = (theme.barBg.alpha() > 0) ? theme.barBg : QColor(0x20, 0x20, 0x20);
        fillColor = ExTabColorUtil::blendOver(fillColor, base);
    }

    const bool darkCard = !ExTabColorUtil::isLightColor(fillColor);
    const QColor borderColor = darkCard ? QColor(255, 255, 255, 42) : QColor(0, 0, 0, 36);

    p.setPen(QPen(borderColor, 1.0));
    p.setBrush(fillColor);
    p.drawRoundedRect(cardRect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

    // 图标与标题
    qreal contentLeft = cardRect.left() + kTabPadLeft;
    if (!item.icon.isNull()) {
        const qreal iconY = cardRect.top() + (cardRect.height() - kTabIconSize) * 0.5;
        const QRectF iconRect(contentLeft, iconY, kTabIconSize, kTabIconSize);
        drawCrispIcon(p, item.icon, iconRect, safeDpr, item.enabled);
        contentLeft = iconRect.right() + kTabIconGap;
    }

    const qreal titleW = (cardRect.right() - kTabPadRightNoClose) - contentLeft;
    if (titleW > 0.0 && !item.title.isEmpty()) {
        const QRectF textRect(contentLeft, cardRect.top(), titleW, cardRect.height());
        p.save();
        p.setClipRect(textRect, Qt::IntersectClip);
        p.setFont(titleFont);
        p.setPen(colors.activeFg);
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, item.title);
        p.restore();
    }

    if (outHotSpot) {
        const qreal ax = qBound<qreal>(12.0, grabOffset.x(), qMax<qreal>(12.0, clampedSize.width() - 12.0));
        const qreal ay = qBound<qreal>(6.0, grabOffset.y(), qMax<qreal>(6.0, clampedSize.height() - 6.0));
        *outHotSpot = QPoint(kShadowMargin + qRound(ax), kShadowMargin + qRound(ay));
    }
    return pm;
}

} // namespace ExTabPainter
