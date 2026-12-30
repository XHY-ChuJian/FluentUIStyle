#pragma once

#include "exwidgets_global.h"

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QString>
#include <QVariant>

struct EXWIDGETS_EXPORT ExTabItem {
    int id = 0;               // 内部唯一标识
    QString title;
    QIcon icon;
    QString toolTip;          // 为空时回退显示 title
    QVariant userData;
    QColor tabColor;          // 无效色时使用主题色
    bool closable = true;
    bool enabled = true;
};

struct EXWIDGETS_EXPORT ExTabTheme {
    Q_GADGET

public:
    enum class Preset {
        Dark,
        Light,
        System,
        LegacyDark,
        LegacyLight,
        LegacySystem,
        WinUiDark,
        WinUiLight,
        WinUiSystem
    };
    Q_ENUM(Preset)

    QColor barBg;                  // 支持透明
    QColor barUnfocusedBg;         // 失焦栏底色，无效色时沿用 barBg
    QColor tabActiveBg;
    QColor tabHoverBg;
    QColor tabPressedBg;

    QColor textColor;
    QColor textHover;
    QColor textActive;
    QColor textPressed;
    QColor textDisabled;

    QColor dividerColor;
    QColor bottomBorderColor;
    QColor splitDividerColor;

    QColor btnHoverBg;
    QColor btnPressedBg;
    QColor btnForeground;
    QColor btnForegroundHover;
    QColor btnForegroundPressed;
    QColor btnForegroundDisabled;

    QColor focusRing;

    static ExTabTheme terminalDark();
    static ExTabTheme terminalLight();
    static ExTabTheme terminalLegacyDark();
    static ExTabTheme terminalLegacyLight();
    static ExTabTheme winuiDark();
    static ExTabTheme winuiLight();

    bool operator==(const ExTabTheme &other) const;
    bool operator!=(const ExTabTheme &other) const { return !(*this == other); }
};

namespace ExTabColorUtil {

EXWIDGETS_EXPORT bool isLightColor(const QColor &color);
EXWIDGETS_EXPORT QColor blendOver(const QColor &fg, const QColor &bg);

struct EXWIDGETS_EXPORT ResolvedTabColors {
    QColor activeBg;
    QColor hoverBg;
    QColor inactiveBg;
    QColor pressedBg;
    QColor activeFg;
    QColor hoverFg;
    QColor inactiveFg;
    QColor pressedFg;
};

EXWIDGETS_EXPORT ResolvedTabColors resolveTabColors(const ExTabTheme &theme, const QColor &tabColor);

} // namespace ExTabColorUtil
