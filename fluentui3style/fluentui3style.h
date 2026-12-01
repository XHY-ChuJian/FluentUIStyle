#ifndef FLUENTUI3STYLE_H
#define FLUENTUI3STYLE_H

#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QProxyStyle>
#include <QStyleOption>
#include <QSvgRenderer>
#include <QTabBar>

#include "fluentui3colors.h"
#include "fluentui3style_global.h"

enum class ControlType { Control, ControlAlt };

// FluentUI3 自定义 Primitive；option->rect 为阴影内侧的可见面板区域。
enum FluentUI3PrimitiveElement {
  PE_FluentFlyoutSurface = QStyle::PE_CustomBase + 1
};

class QCheckBox;

class FLUENTUI3STYLE_EXPORT FluentUI3Style : public QProxyStyle {
  Q_OBJECT

public:
  FluentUI3Style(QStyle *style = nullptr);
  ~FluentUI3Style();

public:
  void drawComplexControl(ComplexControl control,
                          const QStyleOptionComplex *option, QPainter *painter,
                          const QWidget *widget) const override;

  void drawPrimitive(PrimitiveElement element, const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override;

  void drawControl(ControlElement element, const QStyleOption *option,
                   QPainter *painter,
                   const QWidget *widget = nullptr) const override;

  QRect subElementRect(SubElement element, const QStyleOption *option,
                       const QWidget *widget = nullptr) const override;

  QRect subControlRect(ComplexControl control,
                       const QStyleOptionComplex *option, SubControl subControl,
                       const QWidget *widget) const override;

  int styleHint(StyleHint hint, const QStyleOption *opt = nullptr,
                const QWidget *widget = nullptr,
                QStyleHintReturn *returnData = nullptr) const override;

  QSize sizeFromContents(ContentsType type, const QStyleOption *option,
                         const QSize &size,
                         const QWidget *widget) const override;

  int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr,
                  const QWidget *widget = nullptr) const override;

  void polish(QWidget *widget) override;
  void polish(QPalette &pal) override;
  void polish(QApplication *app) override;

  void unpolish(QWidget *widget) override;
  void unpolish(QApplication *app) override;

  QIcon standardIcon(StandardPixmap sp, const QStyleOption *option,
                     const QWidget *widget) const override;
  QPalette standardPalette() const override;
  QIcon fluentIcon(const QChar &ch, const QColor &color = QColor()) const;

  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  void updateComboBoxAnimationEffect(QApplication *app);

  void drawCheckBox(const QStyleOption *option, QPainter *painter,
                    const QWidget *widget) const;
  void drawSwitchButton(const QStyleOption *option, QPainter *painter,
                        const QWidget *widget) const;
  void drawSpecialButton(QPainter *painter, const QStyleOption *option,
                         const QWidget *widget, bool &isReturn) const;

  void drawSplitter(const QStyleOption *option, QPainter *painter,
                    const QWidget *widget) const;

  void drawTabBarTabLabel(const QStyleOption *option, QPainter *painter,
                          const QWidget *widget) const;

  void drawTabBarTabShape(const QStyleOption *option, QPainter *painter,
                          const QWidget *widget) const;
  void drawCapsuleTab(const QStyleOptionTab *tab, QPainter *painter,
                      const QWidget *widget) const;
  void drawPivotGrowingTab(const QStyleOptionTab *tab, QPainter *painter,
                           const QWidget *widget) const;
  void drawPivotStretchingTab(const QStyleOptionTab *tab, QPainter *painter,
                              const QWidget *widget) const;
  void drawPivotSlidingTab(const QStyleOptionTab *tab, QPainter *painter,
                           const QWidget *widget) const;
  void drawPillTab(const QStyleOptionTab *tab, QPainter *painter,
                   const QWidget *widget) const;
  void drawSegmentedSlideTab(const QStyleOptionTab *tab, QPainter *painter,
                             const QWidget *widget) const;
  void drawSegmentedFadeTab(const QStyleOptionTab *tab, QPainter *painter,
                            const QWidget *widget) const;
  void drawSegmentedWinUI3Tab(const QStyleOptionTab *tab, QPainter *painter,
                              const QWidget *widget) const;
  void drawNavigationTab(const QStyleOptionTab *tab, QPainter *painter,
                         const QWidget *widget) const;

  void drawProgressRing(const QStyleOptionProgressBar *option,
                        QPainter *painter, const QWidget *widget,
                        bool drawTrack) const;

  void drawFluentDial(const QStyleOptionSlider *dial, QPainter *painter,
                      const QWidget *widget, int style) const;

  void drawListViewIndicator(const QStyleOptionViewItem *option,
                             QPainter *painter, const QWidget *widget) const;
  void drawNavigationViewIndicator(const QStyleOptionViewItem *option,
                                   QPainter *painter,
                                   const QWidget *widget) const;
  void drawTreeViewIndicator(const QStyleOptionViewItem *option,
                             QPainter *painter, const QWidget *widget) const;

  void drawControlBorder(QPainter *painter, const QRectF &rect, qreal radius,
                         const QStyleOption *option,
                         bool drawBottomStroke = true,
                         bool isAccentBorder = false) const;
  void drawLineEditFrame(QPainter *painter, const QRectF &rect,
                         const QStyleOption *option, bool isEditable = true,
                         qreal roundingRadius = 4) const;
  void drawInputUnderline(QPainter *painter, const QRectF &rect,
                          const QStyleOption *option,
                          qreal roundingRadius = 4) const;

  void drawPopupShadow(QPainter *painter, const QRectF &panelRect, int radius,
                       int extent) const;
  void drawEffectShadow(QPainter *painter, QRect widgetRect,
                        int shadowBorderWidth, int borderRadius) const;
  void drawSliderHandleShadow(QPainter *painter, const QPointF &center,
                              qreal outerRadius) const;

  QPen borderPenControlAlt(const QStyleOption *option) const;
  QColor calculateAccentColor(const QStyleOption *option) const;
  QBrush controlFillBrush(const QStyleOption *option,
                          ControlType controlType) const;
  QBrush inputFillBrush(const QStyleOption *option,
                        const QWidget *widget) const;
  QColor
  controlTextColor(const QStyleOption *option,
                   QPalette::ColorRole role = QPalette::ButtonText) const;
  QColor winUI3Color(WINUI3Color col) const;
  QColor accentColor(const QStyleOption *option) const;

  QChar buttonIconGlyph(const QWidget *widget) const;
  QSize buttonGlyphIconSize(const QStyleOption *option, const QWidget *widget,
                            const QSize &optionIconSize) const;
  QColor buttonForegroundColor(const QStyleOption *option,
                               const QWidget *widget) const;
  void drawGlyphIcon(QPainter *painter, const QRect &rect, const QChar &glyph,
                     const QSize &iconSize, const QColor &color) const;

private:
  struct SwitchDragState {
    enum Phase { Idle, Pressed, Dragging };

    QRectF thumbRect;
    qreal pressX = 0.0;
    qreal pressPosition = 0.0;
    qreal position = 0.0;
    Phase phase = Idle;
    QMetaObject::Connection destroyedConnection;
  };

  mutable QFont assetFont;
  mutable QHash<const QCheckBox *, SwitchDragState> switchDragStates;
  bool highContrastTheme;
  mutable int colorSchemeIndex = 0;
  bool comboBoxAnimationEffectSaved = false;
  bool oldComboBoxAnimationEffect = false;
};

#endif // FLUENTUI3STYLE_H
