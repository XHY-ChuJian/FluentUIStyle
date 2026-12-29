#pragma once

#include "fluentui3styleproperties.h"

#include <QApplication>
#include <QColor>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPushButton>
#include <QStyle>
#include <QStyleOptionButton>
#include <QStyleOptionFocusRect>
#include <QVariant>

namespace ExButtonOverlay
{

constexpr qreal DefaultRoundingRadius = 4.0;
constexpr qreal BottomBarHeight = 3.0;

inline QPoint mousePos( const QMouseEvent* event )
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    return event->position().toPoint();
#else
    return event->pos();
#endif
}

inline QColor accentColor( const QPalette& palette, QPalette::ColorGroup group )
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 6, 0 )
    return palette.color( group, QPalette::Accent );
#else
    return palette.color( group, QPalette::Highlight );
#endif
}

inline bool usesDarkScheme( const QWidget* widget )
{
    const QVariant scheme = qApp ? qApp->property( "_q_colorscheme" ) : QVariant();
    if ( scheme.isValid() )
    {
        return scheme.toInt() == 1;
    }
    return widget->palette().color( QPalette::Window ).lightness() < 128;
}

inline bool usesAccentSurface( const QPushButton* button )
{
    return button->property( ButtonAccentStyleProperty ).toBool()
           || ( button->isCheckable() && button->isChecked() );
}

inline QColor semanticColor( const QWidget* widget, bool success )
{
    const bool dark = usesDarkScheme( widget );
    if ( success )
    {
        return dark ? QColor( 108, 203, 95 ) : QColor( 15, 123, 15 );
    }
    return dark ? QColor( 255, 153, 164 ) : QColor( 196, 43, 28 );
}

inline QColor foregroundColor( const QPushButton* button, const QStyleOptionButton& option )
{
    const bool enabled = option.state.testFlag( QStyle::State_Enabled );
    const bool dark = usesDarkScheme( button );
    if ( usesAccentSurface( button ) )
    {
        if ( !enabled )
        {
            return dark ? QColor( 255, 255, 255, 135 ) : QColor( 255, 255, 255, 190 );
        }
        return dark ? QColor( 0, 0, 0 ) : QColor( 255, 255, 255 );
    }
    return option.palette.color( enabled ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText );
}

inline QRectF bevelRect( const QWidget* widget )
{
    QRectF rect = QRectF( widget->rect() ).marginsRemoved( QMarginsF( 2.5, 2.5, 2.5, 2.5 ) );
    if ( rect.width() <= 0.0 || rect.height() <= 0.0 )
    {
        return QRectF( widget->rect() );
    }
    if ( widget->property( ButtonShapeProperty ).toString() == QLatin1String( ButtonShapeCircle ) )
    {
        const qreal diameter = qMin( rect.width(), rect.height() );
        const QPointF center = rect.center();
        return QRectF( center.x() - diameter * 0.5, center.y() - diameter * 0.5, diameter, diameter );
    }
    return rect;
}

inline QPainterPath bevelClipPath( const QWidget* widget, const QRectF& rect )
{
    qreal radius = DefaultRoundingRadius;
    if ( widget->property( NoRoundedCorners ).toBool() )
    {
        radius = 0.0;
    }
    else
    {
        const QString shape = widget->property( ButtonShapeProperty ).toString();
        if ( shape == QLatin1String( ButtonShapeCapsule ) )
        {
            radius = rect.height() * 0.5;
        }
        else if ( shape == QLatin1String( ButtonShapeCircle ) )
        {
            radius = qMin( rect.width(), rect.height() ) * 0.5;
        }
        else if ( qApp && qApp->property( "secondLevelRoundingRadius" ).isValid() )
        {
            radius = qMax<qreal>( 0.0, qApp->property( "secondLevelRoundingRadius" ).toReal() );
        }
        radius = qMin( radius, qMin( rect.width(), rect.height() ) * 0.5 );
    }

    QPainterPath path;
    if ( radius > 0.0 )
    {
        path.addRoundedRect( rect, radius, radius );
    }
    else
    {
        path.addRect( rect );
    }
    return path;
}

// 绘制按钮圆角裁剪内的 Fill 或 BottomBar 进度叠层（自动适配普通按钮、深色模式与 Accent 按钮）。
inline void paintProgressOverlay( QPainter* painter,
                                  const QPushButton* button,
                                  qreal ratio,
                                  bool bottomBar,
                                  const QColor& baseColor,
                                  bool showEdge )
{
    ratio = qBound( 0.0, ratio, 1.0 );
    if ( !bottomBar && ratio <= 0.001 )
    {
        return;
    }

    const bool dark = usesDarkScheme( button );
    const bool accentSurface = usesAccentSurface( button );
    const bool hasCustomBase = baseColor.isValid();

    QColor fill = baseColor;
    if ( !hasCustomBase )
    {
        const QColor themeAccent = accentColor( button->palette(), button->isEnabled() ? QPalette::Active : QPalette::Disabled );
        if ( accentSurface )
        {
            if ( bottomBar )
            {
                // Accent 按钮的底部进度条使用同色系明暗提亮/压深色，与主色保持色相统一。
                fill = dark ? themeAccent.darker( 185 ) : themeAccent.lighter( 165 );
            }
            else
            {
                fill = dark ? QColor( 0, 0, 0 ) : QColor( 255, 255, 255 );
                fill.setAlphaF( dark ? 0.24 : 0.28 );
            }
        }
        else
        {
            fill = themeAccent;
            if ( !bottomBar )
            {
                fill.setAlphaF( dark ? 0.27 : 0.21 );
            }
        }
    }
    else if ( !bottomBar )
    {
        fill.setAlphaF( accentSurface ? ( dark ? 0.30 : 0.32 ) : ( dark ? 0.27 : 0.21 ) );
    }

    const QRectF rect = bevelRect( button );
    painter->save();
    painter->setClipPath( bevelClipPath( button, rect ) );
    painter->setPen( Qt::NoPen );

    if ( !bottomBar )
    {
        const QRectF fillRect( rect.left(), rect.top(), rect.width() * ratio, rect.height() );
        painter->setBrush( fill );
        painter->drawRect( fillRect );

        if ( showEdge && ratio > 0.02 && ratio < 0.99 )
        {
            QColor edge = hasCustomBase ? baseColor
                                        : ( accentSurface
                                                ? ( dark ? QColor( 0, 0, 0 ) : QColor( 255, 255, 255 ) )
                                                : accentColor( button->palette(), QPalette::Active ) );
            edge.setAlphaF( accentSurface && !hasCustomBase ? ( dark ? 0.43 : 0.65 ) : 0.68 );
            painter->setPen( QPen( edge, 1.5 ) );
            painter->drawLine( QPointF( fillRect.right(), rect.top() ),
                               QPointF( fillRect.right(), rect.bottom() ) );
        }
    }
    else
    {
        const QRectF trackRect( rect.left(), rect.bottom() - BottomBarHeight, rect.width(), BottomBarHeight );
        const QColor trackColor = accentSurface
                                      ? QColor( 0, 0, 0, dark ? 38 : 48 )
                                      : ( dark ? QColor( 255, 255, 255, 32 ) : QColor( 0, 0, 0, 26 ) );
        painter->setBrush( trackColor );
        painter->drawRect( trackRect );

        if ( ratio > 0.001 )
        {
            painter->setBrush( fill );
            painter->drawRect( QRectF( trackRect.left(), trackRect.top(), trackRect.width() * ratio, trackRect.height() ) );
        }
    }

    painter->restore();
}

inline void paintFocusRect( QPainter* painter, const QPushButton* button, const QStyleOptionButton& option )
{
    if ( !( option.state & QStyle::State_HasFocus ) )
    {
        return;
    }
    QStyleOptionFocusRect focusOpt;
    focusOpt.QStyleOption::operator=( option );
    focusOpt.rect = button->style()->subElementRect( QStyle::SE_PushButtonFocusRect, &option, button );
    button->style()->drawPrimitive( QStyle::PE_FrameFocusRect, &focusOpt, painter, button );
}

// 单遍替换 %1 / %2 / %3，避免替换内容本身带 %N 引发二次替换。
inline QString formatPlaceholders( const QString& pattern,
                                   const QString& arg1,
                                   const QString& arg2 = QString(),
                                   const QString& arg3 = QString() )
{
    QString result;
    result.reserve( pattern.size() + arg1.size() + arg2.size() + arg3.size() );
    for ( int i = 0; i < pattern.size(); ++i )
    {
        if ( pattern.at( i ) == QLatin1Char( '%' ) && i + 1 < pattern.size() )
        {
            const QChar next = pattern.at( i + 1 );
            if ( next == QLatin1Char( '1' ) )
            {
                result.append( arg1 );
                ++i;
                continue;
            }
            if ( next == QLatin1Char( '2' ) )
            {
                result.append( arg2 );
                ++i;
                continue;
            }
            if ( next == QLatin1Char( '3' ) )
            {
                result.append( arg3 );
                ++i;
                continue;
            }
        }
        result.append( pattern.at( i ) );
    }
    return result;
}

} // namespace ExButtonOverlay
