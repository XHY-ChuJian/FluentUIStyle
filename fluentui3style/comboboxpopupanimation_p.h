#pragma once

#include <QObject>
#include <QPointer>
#include <QRect>

class QAbstractItemView;
class QComboBox;
class QLayout;
class QVariantAnimation;
class QWidget;

inline constexpr const char* ComboBoxPopupShadowPositionedProperty =
    "_q_fluent_combo_popup_shadow_positioned";
inline constexpr const char* ComboBoxPopupAnimRectProperty =
    "_q_fluent_combo_popup_anim_rect";

// FluentUI3Style 的 ComboBox popup 动画与阴影定位控制器。
class ComboBoxPopupAnimator final : public QObject
{
public:
    explicit ComboBoxPopupAnimator( QComboBox* comboBox, QObject* parent = nullptr );
    ~ComboBoxPopupAnimator() override;

    void attachPopup( QWidget* popup );
    void stop();
    bool isAnimating() const;

    static QComboBox* comboBoxForPopup( const QWidget* popup );
    static void positionPopupForShadow( QWidget* popup );

protected:
    bool eventFilter( QObject* watched, QEvent* event ) override;

private:
    void setAppFilterEnabled( bool enabled );
    void startAnimation();
    void applyAnimationProgress( qreal progress );
    void stopAnimation();
    void restorePopup();
    void updateViewClip( int contentTop, int contentHeight );

    QPointer<QComboBox> m_comboBox;
    QPointer<QAbstractItemView> m_view;
    QPointer<QWidget> m_popup;
    QPointer<QVariantAnimation> m_animation;
    QPointer<QLayout> m_popupLayout;
    QRect m_finalGeometry;
    QPoint m_finalViewPosition;
    int m_startViewY                  = 0;
    int m_localStartTop               = 0;
    int m_localStartBottom            = 0;
    int m_viewBottomMargin            = 0;
    int m_viewLayoutIndex             = -1;
    bool m_viewDetached               = false;
    bool m_opensAbove                 = false;
    bool m_centeredOpening            = false;
    bool m_popupShown                 = false;
    bool m_applicationFilterInstalled = false;
};
