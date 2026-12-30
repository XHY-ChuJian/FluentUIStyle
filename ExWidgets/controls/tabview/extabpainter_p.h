#pragma once

#include "extabtheme.h"

#include <QFont>
#include <QPoint>
#include <QPointF>
#include <QPixmap>
#include <QSizeF>

class QPainter;
class ExTabBarPrivate;

namespace ExTabPainter {

void paintTabBar(QPainter &painter, const ExTabBarPrivate &d);

// 渲染系统 QDrag 使用的半透明标签卡片
QPixmap renderDragPixmap(const ExTabItem &item,
                         const ExTabTheme &theme,
                         const QFont &titleFont,
                         const QSizeF &cardSize,
                         qreal cornerRadius,
                         qreal dpr,
                         const QPointF &grabOffset,
                         QPoint *outHotSpot = nullptr);

} // namespace ExTabPainter
