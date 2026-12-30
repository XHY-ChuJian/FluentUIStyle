#include "extabtheme.h"

#include <cmath>

namespace {

qreal linearizeChannel(qreal c)
{
    return (c <= 0.03928) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

qreal relativeLuminance(const QColor &c)
{
    const qreal r = linearizeChannel(c.redF());
    const qreal g = linearizeChannel(c.greenF());
    const qreal b = linearizeChannel(c.blueF());
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

} // namespace

ExTabTheme ExTabTheme::terminalDark()
{
    ExTabTheme t;
    t.barBg                 = QColor(0x2e, 0x2e, 0x2e);
    t.barUnfocusedBg        = QColor(0x33, 0x33, 0x33);
    t.tabActiveBg           = QColor(0x0c, 0x0c, 0x0c);
    t.tabHoverBg            = QColor(0x0c, 0x0c, 0x0c, 153);
    t.tabPressedBg          = QColor(0x0c, 0x0c, 0x0c, 204);

    t.textColor             = QColor(255, 255, 255, 235);
    t.textHover             = QColor(255, 255, 255);
    t.textActive            = QColor(255, 255, 255);
    t.textPressed           = QColor(255, 255, 255, 197);
    t.textDisabled          = QColor(255, 255, 255, 93);

    t.dividerColor          = QColor(255, 255, 255, 22);
    t.bottomBorderColor     = QColor(0, 0, 0, 34);
    t.splitDividerColor     = QColor(255, 255, 255, 20);

    t.btnHoverBg            = QColor(255, 255, 255, 15);
    t.btnPressedBg          = QColor(255, 255, 255, 10);
    t.btnForeground         = QColor(255, 255, 255);
    t.btnForegroundHover    = QColor(255, 255, 255);
    t.btnForegroundPressed  = QColor(255, 255, 255, 197);
    t.btnForegroundDisabled = QColor(255, 255, 255, 76);

    t.focusRing             = QColor(255, 255, 255, 140);
    return t;
}

ExTabTheme ExTabTheme::terminalLight()
{
    ExTabTheme t;
    t.barBg                 = QColor(0xf3, 0xf3, 0xf3);
    t.barUnfocusedBg        = QColor(0xff, 0xff, 0xff);
    t.tabActiveBg           = QColor(0xff, 0xff, 0xff);
    t.tabHoverBg            = QColor(0, 0, 0, 10);
    t.tabPressedBg          = QColor(0xff, 0xff, 0xff, 178);

    t.textColor             = QColor(0, 0, 0, 175);
    t.textHover             = QColor(0, 0, 0, 215);
    t.textActive            = QColor(0, 0, 0, 228);
    t.textPressed           = QColor(0, 0, 0, 158);
    t.textDisabled          = QColor(0, 0, 0, 92);

    t.dividerColor          = QColor(0, 0, 0, 15);
    t.bottomBorderColor     = QColor(0, 0, 0, 15);
    t.splitDividerColor     = QColor(0, 0, 0, 15);

    t.btnHoverBg            = QColor(0, 0, 0, 10);
    t.btnPressedBg          = QColor(0, 0, 0, 6);
    t.btnForeground         = QColor(0, 0, 0, 228);
    t.btnForegroundHover    = QColor(0, 0, 0, 228);
    t.btnForegroundPressed  = QColor(0, 0, 0, 158);
    t.btnForegroundDisabled = QColor(0, 0, 0, 76);

    t.focusRing             = QColor(0, 0, 0, 160);
    return t;
}

ExTabTheme ExTabTheme::terminalLegacyDark()
{
    ExTabTheme t = terminalDark();
    t.barBg             = QColor(0x2e, 0x2e, 0x2e);
    t.barUnfocusedBg    = QColor();
    t.tabActiveBg       = QColor(0x28, 0x28, 0x28);
    t.tabHoverBg        = QColor(255, 255, 255, 15);
    t.tabPressedBg      = QColor(255, 255, 255, 22);
    t.textColor         = QColor(255, 255, 255, 197);
    t.textHover         = QColor(255, 255, 255, 225);
    t.bottomBorderColor = QColor(0, 0, 0, 56);
    return t;
}

ExTabTheme ExTabTheme::terminalLegacyLight()
{
    ExTabTheme t = terminalLight();
    t.barBg             = QColor(0xe8, 0xe8, 0xe8);
    t.barUnfocusedBg    = QColor();
    t.tabActiveBg       = QColor(0xf9, 0xf9, 0xf9);
    t.tabHoverBg        = QColor(0, 0, 0, 15);
    t.tabPressedBg      = QColor(0xff, 0xff, 0xff, 178);
    t.textColor         = QColor(0, 0, 0, 158);
    t.textHover         = QColor(0, 0, 0, 200);
    t.dividerColor      = QColor(0, 0, 0, 22);
    t.bottomBorderColor = QColor(0, 0, 0, 22);
    t.splitDividerColor = QColor(0, 0, 0, 22);
    return t;
}

ExTabTheme ExTabTheme::winuiDark()
{
    ExTabTheme t = terminalDark();
    t.barBg          = QColor(0x20, 0x20, 0x20);
    t.barUnfocusedBg = QColor();
    t.tabActiveBg    = QColor(0x28, 0x28, 0x28);
    t.tabHoverBg     = QColor(255, 255, 255, 11);
    t.tabPressedBg   = QColor(255, 255, 255, 16);
    t.textColor      = QColor(255, 255, 255, 197);
    t.bottomBorderColor = QColor(0, 0, 0, 48);
    return t;
}

ExTabTheme ExTabTheme::winuiLight()
{
    ExTabTheme t = terminalLight();
    t.barBg          = QColor(0xf3, 0xf3, 0xf3);
    t.barUnfocusedBg = QColor();
    t.tabActiveBg    = QColor(0xf9, 0xf9, 0xf9);
    t.tabHoverBg     = QColor(0, 0, 0, 10);
    t.tabPressedBg   = QColor(255, 255, 255, 178);
    t.textColor      = QColor(0, 0, 0, 158);
    return t;
}

bool ExTabTheme::operator==(const ExTabTheme &other) const
{
    return barBg == other.barBg
        && barUnfocusedBg == other.barUnfocusedBg
        && tabActiveBg == other.tabActiveBg
        && tabHoverBg == other.tabHoverBg
        && tabPressedBg == other.tabPressedBg
        && textColor == other.textColor
        && textHover == other.textHover
        && textActive == other.textActive
        && textPressed == other.textPressed
        && textDisabled == other.textDisabled
        && dividerColor == other.dividerColor
        && bottomBorderColor == other.bottomBorderColor
        && splitDividerColor == other.splitDividerColor
        && btnHoverBg == other.btnHoverBg
        && btnPressedBg == other.btnPressedBg
        && btnForeground == other.btnForeground
        && btnForegroundHover == other.btnForegroundHover
        && btnForegroundPressed == other.btnForegroundPressed
        && btnForegroundDisabled == other.btnForegroundDisabled
        && focusRing == other.focusRing;
}

namespace ExTabColorUtil {

bool isLightColor(const QColor &color)
{
    return relativeLuminance(color) > 0.179;
}

QColor blendOver(const QColor &fg, const QColor &bg)
{
    const qreal a = fg.alphaF();
    const qreal inv = 1.0 - a;
    const qreal r = fg.redF() * a + bg.redF() * inv;
    const qreal g = fg.greenF() * a + bg.greenF() * inv;
    const qreal b = fg.blueF() * a + bg.blueF() * inv;
    return QColor::fromRgbF(qBound<qreal>(0.0, r, 1.0),
                            qBound<qreal>(0.0, g, 1.0),
                            qBound<qreal>(0.0, b, 1.0),
                            1.0);
}

ResolvedTabColors resolveTabColors(const ExTabTheme &theme, const QColor &tabColor)
{
    ResolvedTabColors out;
    if (!tabColor.isValid()) {
        out.activeBg   = theme.tabActiveBg;
        out.hoverBg    = theme.tabHoverBg;
        out.inactiveBg = Qt::transparent;
        out.pressedBg  = theme.tabPressedBg;
        out.activeFg   = theme.textActive;
        out.hoverFg    = theme.textHover;
        out.inactiveFg = theme.textColor;
        out.pressedFg  = theme.textPressed;
        return out;
    }

    // 自定义标签色：激活 100%，按下 80%，悬停 60%，未激活 30%
    QColor solid = tabColor;
    solid.setAlpha(255);

    QColor hover = solid;
    hover.setAlphaF(0.60);

    QColor inactive = solid;
    inactive.setAlphaF(0.30);

    QColor pressed = solid;
    pressed.setAlphaF(0.80);

    out.activeBg   = solid;
    out.hoverBg    = hover;
    out.inactiveBg = inactive;
    out.pressedBg  = pressed;

    const bool solidLight = isLightColor(solid);
    const QColor darkFg(0, 0, 0, 228);
    const QColor darkFgSecondary(0, 0, 0, 165);
    const QColor lightFg(255, 255, 255, 255);
    const QColor lightFgSecondary(255, 255, 255, 197);

    out.activeFg  = solidLight ? darkFg : lightFg;
    out.pressedFg = solidLight ? darkFgSecondary : lightFgSecondary;

    // 基于叠加后的实际底色计算前景色对比度
    const QColor effectiveBase = (theme.barBg.alpha() > 0) ? theme.barBg : theme.tabActiveBg;
    const QColor effHover = blendOver(hover, effectiveBase);
    const QColor effInactive = blendOver(inactive, effectiveBase);

    out.hoverFg    = isLightColor(effHover) ? darkFg : lightFg;
    out.inactiveFg = isLightColor(effInactive) ? darkFg : lightFg;
    return out;
}

} // namespace ExTabColorUtil
