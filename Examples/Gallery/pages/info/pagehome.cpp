#include "pagehome.h"

#include "fluentui3styleproperties.h"
#include "systemresourceprovider.h"

#include <exfonticon.h>
#include <qnamespace.h>

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDesktopServices>
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
#    include <QEnterEvent>
#endif
#include <QEvent>
#include <QFont>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QShowEvent>
#include <QSlider>
#include <QStringList>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleOption>
#include <QStyleOptionFrame>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVector>
#include <QtMath>
#include <functional>
#include <memory>

namespace
{
/// 判断当前是否处于暗色主题
bool isDarkTheme( const QPalette& pal )
{
    if ( qApp )
    {
        const QVariant scheme = qApp->property( "_q_colorscheme" );
        if ( scheme.isValid() )
        {
            return scheme.toInt() == 1;
        }
    }
    return pal.color( QPalette::Window ).lightness() < 128;
}

/// 读取当前主题强调色（兼容 Qt 5 与 Qt 6.6+）
QColor resolveAccentColor( const QPalette& pal )
{
    if ( qApp )
    {
        const QVariant custom = qApp->property( "_q_accent_color" );
        if ( custom.isValid() && custom.canConvert<QColor>() )
        {
            const QColor c = custom.value<QColor>();
            if ( c.isValid() )
            {
                return c;
            }
        }
    }
#if QT_VERSION >= QT_VERSION_CHECK( 6, 6, 0 )
    const QColor accent = pal.color( QPalette::Active, QPalette::Accent );
#else
    const QColor accent = pal.color( QPalette::Active, QPalette::Highlight );
#endif
    return accent.isValid() ? accent : QColor( QStringLiteral( "#0078D4" ) );
}

/// 刷新容器内所有次级标签的颜色为当前主题的 QPalette::Mid
void refreshMutedLabels( QWidget* root )
{
    if ( !root )
    {
        return;
    }
    const QColor muted = root->palette().color( QPalette::Mid );
    const auto labels  = root->findChildren<QLabel*>( QStringLiteral( "homeMutedText" ) );
    for ( QLabel* label : labels )
    {
        QPalette p = label->palette();
        p.setColor( QPalette::WindowText, muted );
        label->setPalette( p );
    }
}

/// 原生 isCard 静态卡片容器：复用 FluentUI3Style 的 PE_Widget 统一绘制底色、圆角与描边
class FluentCardContainer : public QWidget
{
public:
    explicit FluentCardContainer( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setProperty( "isCard", true );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Preferred );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        QStyleOption opt;
        opt.initFrom( this );
        style()->drawPrimitive( QStyle::PE_Widget, &opt, &painter, this );
    }
};

/// 可点击原生 isCard 卡片容器：悬停与按压叠一层极淡交互反馈
class ClickableFluentCard : public FluentCardContainer
{
public:
    explicit ClickableFluentCard( QWidget* parent = nullptr )
        : FluentCardContainer( parent )
    {
        setAttribute( Qt::WA_Hover, true );
        setCursor( Qt::PointingHandCursor );
        setFocusPolicy( Qt::TabFocus );
    }

    std::function<void()> onClicked;

protected:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    void enterEvent( QEnterEvent* event ) override
#else
    void enterEvent( QEvent* event ) override
#endif
    {
        m_hovered = true;
        update();
        FluentCardContainer::enterEvent( event );
    }

    void leaveEvent( QEvent* event ) override
    {
        m_hovered = false;
        m_pressed = false;
        update();
        FluentCardContainer::leaveEvent( event );
    }

    void mousePressEvent( QMouseEvent* event ) override
    {
        if ( event && event->button() == Qt::LeftButton )
        {
            m_pressed = true;
            update();
            event->accept();
            return;
        }
        FluentCardContainer::mousePressEvent( event );
    }

    void mouseReleaseEvent( QMouseEvent* event ) override
    {
        if ( event && event->button() == Qt::LeftButton )
        {
            const bool trigger = m_pressed && rect().contains( event->pos() );
            m_pressed          = false;
            update();
            if ( trigger && onClicked )
            {
                onClicked();
            }
            event->accept();
            return;
        }
        FluentCardContainer::mouseReleaseEvent( event );
    }

    void keyPressEvent( QKeyEvent* event ) override
    {
        if ( event && ( event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space ) )
        {
            if ( onClicked )
            {
                onClicked();
            }
            event->accept();
            return;
        }
        FluentCardContainer::keyPressEvent( event );
    }

    void paintEvent( QPaintEvent* event ) override
    {
        FluentCardContainer::paintEvent( event );
        if ( !m_hovered && !m_pressed )
        {
            return;
        }

        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );
        const bool dark   = isDarkTheme( palette() );
        const QRectF r    = QRectF( rect() ).adjusted( 0.5, 0.5, -0.5, -0.5 );
        const QColor fill = m_pressed ? ( dark ? QColor( 255, 255, 255, 14 ) : QColor( 0, 0, 0, 10 ) )
                                      : ( dark ? QColor( 255, 255, 255, 8 ) : QColor( 0, 0, 0, 5 ) );
        const QColor stroke = dark ? QColor( 255, 255, 255, 36 ) : QColor( 0, 0, 0, 28 );
        painter.setPen( QPen( stroke, 1.0 ) );
        painter.setBrush( fill );
        painter.drawRoundedRect( r, 4.0, 4.0 );
    }

private:
    bool m_hovered{ false };
    bool m_pressed{ false };
};

/// 高清官方 3D PNG 图标控件（支持暗色主题可选反色）
class HomeImageIcon final : public QWidget
{
public:
    HomeImageIcon( const QString& iconPath, int boxSize, bool invertInDark = false, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_invertInDark( invertInDark )
    {
        setFixedSize( boxSize, boxSize );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_TransparentForMouseEvents, true );

        m_lightPixmap = QPixmap( iconPath );
        if ( m_invertInDark && !m_lightPixmap.isNull() )
        {
            QImage darkImg = m_lightPixmap.toImage().convertToFormat( QImage::Format_ARGB32 );
            darkImg.invertPixels( QImage::InvertRgb );
            m_darkPixmap = QPixmap::fromImage( darkImg );
        }
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        const bool dark    = isDarkTheme( palette() );
        const QPixmap& pix = ( dark && m_invertInDark && !m_darkPixmap.isNull() ) ? m_darkPixmap : m_lightPixmap;
        if ( pix.isNull() )
        {
            return;
        }

        QPainter painter( this );
        painter.setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );
        const QSizeF targetSize = QSizeF( pix.size() ).scaled( QSizeF( size() ), Qt::KeepAspectRatio );
        const QRectF targetRect( ( width() - targetSize.width() ) / 2.0,
                                 ( height() - targetSize.height() ) / 2.0,
                                 targetSize.width(),
                                 targetSize.height() );
        painter.drawPixmap( targetRect, pix, QRectF( pix.rect() ) );
    }

private:
    QPixmap m_lightPixmap;
    QPixmap m_darkPixmap;
    bool m_invertInDark{ false };
};

/// 卡片右上角精致强调色圆点
class AccentStatusDot final : public QWidget
{
public:
    explicit AccentStatusDot( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setFixedSize( 8, 8 );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_TransparentForMouseEvents, true );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );
        painter.setPen( Qt::NoPen );
        painter.setBrush( resolveAccentColor( palette() ) );
        painter.drawEllipse( QRectF( rect() ).adjusted( 0.5, 0.5, -0.5, -0.5 ) );
    }
};

/// 实时状态呼吸绿点
class LiveStatusDot final : public QWidget
{
public:
    explicit LiveStatusDot( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setFixedSize( 8, 8 );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );
        painter.setPen( Qt::NoPen );
        painter.setBrush( QColor( QStringLiteral( "#16C60C" ) ) );
        painter.drawEllipse( QRectF( rect() ).adjusted( 1.0, 1.0, -1.0, -1.0 ) );
    }
};

/// 精致透明文字跳转按钮（例如 "完整设置 ›"）
class SubtleLinkButton final : public QToolButton
{
public:
    explicit SubtleLinkButton( const QString& text, QWidget* parent = nullptr )
        : QToolButton( parent )
    {
        setText( text );
        setAutoRaise( true );
        setCursor( Qt::PointingHandCursor );
        setToolButtonStyle( Qt::ToolButtonTextOnly );
        QFont f = font();
        f.setPixelSize( 12 );
        setFont( f );
    }
};

/// 自适应浅/暗主题的极细 1px 水平分割线
class SubtleDivider final : public QWidget
{
public:
    explicit SubtleDivider( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setFixedHeight( 1 );
        setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        const bool dark = isDarkTheme( palette() );
        painter.fillRect( rect(), dark ? QColor( 255, 255, 255, 18 ) : QColor( 0, 0, 0, 16 ) );
    }
};

/// 抗锯齿圆形强调色圆点按钮（零 QSS，双环选中态）
class AccentDotButton final : public QWidget
{
public:
    AccentDotButton( const QColor& displayColor, const QColor& applyColor, const QString& tooltip, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_displayColor( displayColor )
        , m_applyColor( applyColor )
    {
        setFixedSize( 24, 24 );
        setCursor( Qt::PointingHandCursor );
        setToolTip( tooltip );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_Hover, true );
    }

    QColor applyColor() const { return m_applyColor; }

    void setSelected( bool selected )
    {
        if ( m_selected != selected )
        {
            m_selected = selected;
            update();
        }
    }

    std::function<void( const QColor& )> onClicked;

protected:
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    void enterEvent( QEnterEvent* event ) override
#else
    void enterEvent( QEvent* event ) override
#endif
    {
        m_hovered = true;
        update();
        QWidget::enterEvent( event );
    }

    void leaveEvent( QEvent* event ) override
    {
        m_hovered = false;
        update();
        QWidget::leaveEvent( event );
    }

    void mouseReleaseEvent( QMouseEvent* event ) override
    {
        if ( event && event->button() == Qt::LeftButton && rect().contains( event->pos() ) )
        {
            if ( onClicked )
            {
                onClicked( m_applyColor );
            }
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent( event );
    }

    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );

        const QRectF bounds = QRectF( rect() ).adjusted( 1.5, 1.5, -1.5, -1.5 );
        if ( m_selected )
        {
            painter.setBrush( Qt::NoBrush );
            painter.setPen( QPen( m_displayColor, 1.8 ) );
            painter.drawEllipse( bounds );
        }
        else if ( m_hovered )
        {
            const bool dark = isDarkTheme( palette() );
            painter.setBrush( Qt::NoBrush );
            painter.setPen( QPen( dark ? QColor( 255, 255, 255, 95 ) : QColor( 0, 0, 0, 55 ), 1.2 ) );
            painter.drawEllipse( bounds );
        }

        const qreal inset = m_selected ? 4.8 : ( m_hovered ? 3.2 : 3.8 );
        painter.setPen( Qt::NoPen );
        painter.setBrush( m_displayColor );
        painter.drawEllipse( QRectF( rect() ).adjusted( inset, inset, -inset, -inset ) );
    }

private:
    QColor m_displayColor;
    QColor m_applyColor;
    bool m_selected{ false };
    bool m_hovered{ false };
};

/// 优选现代编程等宽字体（告别 Windows 默认 FixedFont 宋体/Courier New）
QFont resolveCodeFont( int pixelSize = 13 )
{
    static const QStringList preferredFamilies = {
        QStringLiteral( "Cascadia Code" ),
        QStringLiteral( "Cascadia Mono" ),
        QStringLiteral( "JetBrains Mono" ),
        QStringLiteral( "Fira Code" ),
        QStringLiteral( "Consolas" ),
        QStringLiteral( "SF Mono" ),
        QStringLiteral( "Menlo" ),
    };

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
    const QStringList installed = QFontDatabase::families();
#else
    const QStringList installed = QFontDatabase().families();
#endif

    QFont font = QFontDatabase::systemFont( QFontDatabase::FixedFont );
    for ( const QString& family : preferredFamilies )
    {
        if ( installed.contains( family, Qt::CaseInsensitive ) )
        {
            font = QFont( family );
            break;
        }
    }
    font.setPixelSize( pixelSize );
    font.setStyleHint( QFont::Monospace );
    font.setStyleStrategy( QFont::PreferAntialias );
    font.setHintingPreference( QFont::PreferNoHinting );
    return font;
}

/// 落在 Hero 横幅上的第 3 张大卡：聚焦「一行接入 · QStyle」（原生只读 QLineEdit + 插件/源码/Python 切换）
class HeroQuickCodeCard final : public ClickableFluentCard
{
public:
    explicit HeroQuickCodeCard( QWidget* parent = nullptr )
        : ClickableFluentCard( parent )
    {
        setFixedSize( 364, 206 );

        auto* lay = new QVBoxLayout( this );
        lay->setContentsMargins( 18, 18, 16, 14 );
        lay->setSpacing( 0 );

        // 顶部图标与前两张卡完全对齐（46x46），右侧对齐复制按钮
        auto* topRow = new QHBoxLayout();
        topRow->setContentsMargins( 0, 0, 0, 0 );
        topRow->setSpacing( 0 );
        topRow->addWidget( new HomeImageIcon( QStringLiteral( ":/images/home/hero_code.png" ), 46, false, this ), 0, Qt::AlignLeft );
        topRow->addStretch( 1 );

        m_copyBtn = new QToolButton( this );
        m_copyBtn->setAutoRaise( true );
        m_copyBtn->setCursor( Qt::PointingHandCursor );
        m_copyBtn->setToolButtonStyle( Qt::ToolButtonTextBesideIcon );
        m_copyBtn->setIconSize( QSize( 12, 12 ) );
        topRow->addWidget( m_copyBtn, 0, Qt::AlignTop | Qt::AlignRight );
        lay->addLayout( topRow );

        lay->addSpacing( 14 );

        auto* titleRow = new QHBoxLayout();
        titleRow->setContentsMargins( 0, 0, 0, 0 );
        titleRow->setSpacing( 8 );

        auto* titleLabel = new QLabel( tr( "一行接入 · QStyle" ), this );
        QFont tf         = titleLabel->font();
        tf.setPixelSize( 14 );
        tf.setBold( true );
        titleLabel->setFont( tf );
        titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        titleRow->addWidget( titleLabel );
        titleRow->addStretch( 1 );

        m_modeTab = new QTabBar( this );
        m_modeTab->setAttribute(Qt::WA_StyledBackground, true);
        m_modeTab->setProperty( TabBarStyleProperty, Segmented_WinUI3 );
        m_modeTab->setExpanding( false );
        QFont tabFont = m_modeTab->font();
        tabFont.setPixelSize( 11 );
        m_modeTab->setFont( tabFont );
        m_modeTab->addTab( tr( "插件" ) );
        m_modeTab->addTab( tr( "源码" ) );
        m_modeTab->addTab( QStringLiteral( "Python" ) );
        titleRow->addWidget( m_modeTab );
        lay->addLayout( titleRow );

        lay->addSpacing( 10 );

        m_codeEdit = new QLineEdit( this );
        m_codeEdit->setReadOnly( true );
        m_codeEdit->setFont( resolveCodeFont( 13 ) );
        m_codeEdit->setText( codeForMode( 0 ) );
        m_codeEdit->setCursorPosition( 0 );
        lay->addWidget( m_codeEdit );

        lay->addStretch( 1 );

        auto* footer = new QHBoxLayout();
        footer->setContentsMargins( 0, 0, 0, 0 );
        footer->setSpacing( 6 );

        auto* specLabel = new QLabel( tr( "1 行生效 · 0 QSS · Qt 5.14 ~ 6.10" ), this );
        specLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
        QFont sf = specLabel->font();
        sf.setPixelSize( 11 );
        specLabel->setFont( sf );
        specLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        footer->addWidget( specLabel );
        footer->addStretch( 1 );

        m_changelogBtn = new SubtleLinkButton( tr( "更新日志 ›" ), this );
        footer->addWidget( m_changelogBtn );
        lay->addLayout( footer );

        m_resetTimer = new QTimer( this );
        m_resetTimer->setSingleShot( true );
        connect( m_resetTimer,
                 &QTimer::timeout,
                 this,
                 [ this ]()
                 {
                     m_copied = false;
                     refreshCopyButton();
                 } );

        connect( m_modeTab,
                 &QTabBar::currentChanged,
                 this,
                 [ this ]( int index )
                 {
                     m_codeEdit->setText( codeForMode( index ) );
                     m_codeEdit->setCursorPosition( 0 );
                     m_copied = false;
                     refreshCopyButton();
                 } );

        auto triggerCopy = [ this ]()
        {
            if ( QClipboard* cb = QApplication::clipboard() )
            {
                cb->setText( m_codeEdit->text() );
            }
            m_copied = true;
            refreshCopyButton();
            m_resetTimer->start( 1600 );
        };

        connect( m_copyBtn, &QToolButton::clicked, this, triggerCopy );
        onClicked = triggerCopy;

        refreshTheme();
    }

    SubtleLinkButton* changelogButton() const { return m_changelogBtn; }

    void refreshTheme()
    {
        refreshCopyButton();
        update();
    }

private:
    static QString codeForMode( int index )
    {
        switch ( index )
        {
        case 1:
            return QStringLiteral( "qApp->setStyle( new FluentUI3Style );" );
        case 2:
            return QStringLiteral( "app.setStyle( \"FluentUI3\" )" );
        case 0:
        default:
            return QStringLiteral( "qApp->setStyle( \"FluentUI3\" );" );
        }
    }

    void refreshCopyButton()
    {
        if ( m_copied )
        {
            m_copyBtn->setText( tr( "已复制" ) );
            m_copyBtn->setIcon( ExFontIcon::instance()->getIcon( SegoeIcon::CheckMark, 12, resolveAccentColor( palette() ) ) );
        }
        else
        {
            m_copyBtn->setText( tr( "复制" ) );
            m_copyBtn->setIcon( ExFontIcon::instance()->getIcon( SegoeIcon::Copy, 12, palette().color( QPalette::WindowText ) ) );
        }
    }

    QToolButton* m_copyBtn{ nullptr };
    QTabBar* m_modeTab{ nullptr };
    QLineEdit* m_codeEdit{ nullptr };
    SubtleLinkButton* m_changelogBtn{ nullptr };
    QTimer* m_resetTimer{ nullptr };
    bool m_copied{ false };
};

/// 实时平滑面积波形图（单条 CPU 实时走势曲线 + 柔和渐变填充 + 尾端亮点）
class MinimalSparkline final : public QWidget
{
public:
    explicit MinimalSparkline( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setMinimumHeight( 96 );
        setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Expanding );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
    }

    void pushValue( qreal percent )
    {
        const qreal clamped = qBound<qreal>( 0.0, percent, 100.0 );
        m_values.push_back( clamped );
        if ( m_values.size() > kMaxSamples )
        {
            m_values.pop_front();
        }
        update();
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );

        const QRectF r    = QRectF( rect() ).adjusted( 2.0, 8.0, -6.0, -4.0 );
        const bool dark   = isDarkTheme( palette() );
        const QColor grid = dark ? QColor( 255, 255, 255, 16 ) : QColor( 0, 0, 0, 14 );

        // 三条极淡水平参考线（0% / 50% / 100%）
        painter.setPen( QPen( grid, 1.0 ) );
        painter.drawLine( QPointF( r.left(), r.top() ), QPointF( r.right(), r.top() ) );
        painter.drawLine( QPointF( r.left(), r.center().y() ), QPointF( r.right(), r.center().y() ) );
        painter.drawLine( QPointF( r.left(), r.bottom() ), QPointF( r.right(), r.bottom() ) );

        if ( m_values.isEmpty() )
        {
            return;
        }

        const QColor accent = resolveAccentColor( palette() );
        const int count     = m_values.size();
        const int slotCount = qMax( count - 1, kMaxSamples - 1 );
        const qreal stepX   = r.width() / static_cast<qreal>( slotCount );
        const qreal startX  = r.right() - stepX * ( count - 1 );

        auto pointAt = [ & ]( int i ) -> QPointF
        {
            const qreal x = startX + stepX * i;
            const qreal y = r.bottom() - ( m_values.at( i ) / 100.0 ) * r.height();
            return QPointF( x, y );
        };

        QPainterPath linePath;
        const QPointF first = pointAt( 0 );
        linePath.moveTo( first );
        if ( count == 1 )
        {
            linePath.lineTo( QPointF( first.x() + 0.5, first.y() ) );
        }
        else
        {
            for ( int i = 1; i < count; ++i )
            {
                const QPointF prev = pointAt( i - 1 );
                const QPointF curr = pointAt( i );
                const qreal midX   = ( prev.x() + curr.x() ) * 0.5;
                linePath.cubicTo( QPointF( midX, prev.y() ), QPointF( midX, curr.y() ), curr );
            }
        }

        // 柔和垂直渐变面积填充
        if ( count >= 2 )
        {
            QPainterPath fillPath = linePath;
            const QPointF last    = pointAt( count - 1 );
            fillPath.lineTo( QPointF( last.x(), r.bottom() ) );
            fillPath.lineTo( QPointF( first.x(), r.bottom() ) );
            fillPath.closeSubpath();

            QColor topFill = accent;
            topFill.setAlpha( dark ? 76 : 58 );
            QColor botFill = accent;
            botFill.setAlpha( 0 );
            QLinearGradient grad( QPointF( 0.0, r.top() ), QPointF( 0.0, r.bottom() ) );
            grad.setColorAt( 0.0, topFill );
            grad.setColorAt( 1.0, botFill );

            painter.setPen( Qt::NoPen );
            painter.setBrush( grad );
            painter.drawPath( fillPath );
        }

        // 抗锯齿平滑曲线
        painter.setBrush( Qt::NoBrush );
        painter.setPen( QPen( accent, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
        painter.drawPath( linePath );

        // 末尾最新采样发光圆点
        const QPointF tip = pointAt( count - 1 );
        QColor halo       = accent;
        halo.setAlpha( dark ? 86 : 64 );
        painter.setPen( Qt::NoPen );
        painter.setBrush( halo );
        painter.drawEllipse( tip, 6.0, 6.0 );
        painter.setBrush( accent );
        painter.drawEllipse( tip, 3.0, 3.0 );
    }

private:
    static constexpr int kMaxSamples = 36;
    QVector<qreal> m_values;
};

/// 顶部满血 3D 丝绸波浪 Hero 区：大标题 + 副标题 + 2 张官方图标快捷大卡 + 1 张宽幅「一行接入」代码卡
class HomeHeroBanner final : public QWidget
{
public:
    explicit HomeHeroBanner( QWidget* parent = nullptr )
        : QWidget( parent )
        , m_lightPixmap( QStringLiteral( ":/images/home_banner_light.jpg" ) )
        , m_darkPixmap( QStringLiteral( ":/images/home_banner_dark.jpg" ) )
    {
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );

        auto* root = new QVBoxLayout( this );
        root->setContentsMargins( 28, 26, 28, 22 );
        root->setSpacing( 0 );

        auto* titleRow = new QHBoxLayout();
        titleRow->setContentsMargins( 0, 0, 0, 0 );
        titleRow->setSpacing( 12 );

        auto* titleLabel = new QLabel( QStringLiteral( "FluentUI3 Gallery" ), this );
        QFont titleFont  = titleLabel->font();
        titleFont.setPixelSize( 32 );
        titleFont.setBold( true );
        titleLabel->setFont( titleFont );
        titleRow->addWidget( titleLabel );

        auto* versionLabel =
            new QLabel( QStringLiteral( "Qt %1 · Pure QStyle" ).arg( QStringLiteral( QT_VERSION_STR ) ), this );
        versionLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
        QFont verFont = versionLabel->font();
        verFont.setPixelSize( 12 );
        versionLabel->setFont( verFont );
        titleRow->addWidget( versionLabel, 0, Qt::AlignBottom );
        titleRow->addStretch( 1 );
        root->addLayout( titleRow );

        root->addSpacing( 6 );

        auto* subLabel = new QLabel( tr( "零 QSS 纯 C++ WinUI 3 样式引擎，一行代码赋予原生 Qt 现代质感" ), this );
        subLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
        QFont subFont = subLabel->font();
        subFont.setPixelSize( 13 );
        subLabel->setFont( subFont );
        root->addWidget( subLabel );

        root->addSpacing( 18 );

        auto* cardRow = new QHBoxLayout();
        cardRow->setContentsMargins( 0, 0, 0, 0 );
        cardRow->setSpacing( 14 );

        m_githubCard = createHeroIconCard( QStringLiteral( "FluentUI3 GitHub" ),
                                           tr( "浏览 FluentUI3Style 与 ExWidgets 完整源码、Issue 与贡献指南。" ),
                                           QStringLiteral( ":/images/home/hero_github.png" ),
                                           true );
        m_guideCard  = createHeroIconCard( tr( "使用指南" ),
                                           tr( "了解 CMake 集成、样式插件加载与动态属性配置方式。" ),
                                           QStringLiteral( ":/images/home/hero_winui.png" ),
                                           false );
        m_codeCard   = new HeroQuickCodeCard( this );

        cardRow->addWidget( m_githubCard, 0, Qt::AlignTop );
        cardRow->addWidget( m_guideCard, 0, Qt::AlignTop );
        cardRow->addWidget( m_codeCard, 0, Qt::AlignTop );
        cardRow->addStretch( 1 );
        root->addLayout( cardRow );
    }

    ClickableFluentCard* githubCard() const { return m_githubCard; }
    ClickableFluentCard* guideCard() const { return m_guideCard; }
    HeroQuickCodeCard* codeCard() const { return m_codeCard; }

    void invalidateCache()
    {
        m_cachedBanner = QPixmap();
        if ( m_codeCard )
        {
            m_codeCard->refreshTheme();
        }
        refreshMutedLabels( this );
        for ( QWidget* card : { static_cast<QWidget*>( m_githubCard ),
                                static_cast<QWidget*>( m_guideCard ),
                                static_cast<QWidget*>( m_codeCard ) } )
        {
            if ( card )
            {
                card->update();
                const auto children = card->findChildren<QWidget*>();
                for ( QWidget* child : children )
                {
                    child->update();
                }
            }
        }
        update();
    }

protected:
    void resizeEvent( QResizeEvent* event ) override
    {
        QWidget::resizeEvent( event );
        m_cachedBanner = QPixmap();
    }

    void paintEvent( QPaintEvent* ) override
    {
        const int w = width();
        const int h = height();
        if ( w <= 0 || h <= 0 )
        {
            return;
        }

        const bool dark = isDarkTheme( palette() );
        const qreal dpr = devicePixelRatioF();
        if ( m_cachedBanner.isNull() || m_cachedSize != QSize( w, h ) || m_cachedDark != dark || !qFuzzyCompare( m_cachedDpr, dpr ) )
        {
            rebuildBannerCache( w, h, dark, dpr );
        }

        QPainter painter( this );
        painter.drawPixmap( 0, 0, m_cachedBanner );
    }

private:
    ClickableFluentCard* createHeroIconCard( const QString& title,
                                             const QString& desc,
                                             const QString& iconPath,
                                             bool invertInDark )
    {
        auto* card = new ClickableFluentCard( this );
        card->setFixedSize( 198, 206 );

        auto* lay = new QVBoxLayout( card );
        lay->setContentsMargins( 18, 18, 16, 14 );
        lay->setSpacing( 0 );

        lay->addWidget( new HomeImageIcon( iconPath, 46, invertInDark, card ), 0, Qt::AlignLeft );
        lay->addSpacing( 14 );

        auto* titleLabel = new QLabel( title, card );
        QFont tf         = titleLabel->font();
        tf.setPixelSize( 14 );
        tf.setBold( true );
        titleLabel->setFont( tf );
        titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        lay->addWidget( titleLabel );
        lay->addSpacing( 6 );

        auto* descLabel = new QLabel( desc, card );
        descLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
        descLabel->setWordWrap( true );
        QFont df = descLabel->font();
        df.setPixelSize( 12 );
        descLabel->setFont( df );
        descLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        lay->addWidget( descLabel );

        lay->addStretch( 1 );

        auto* cornerIcon = new QLabel( ExFontIcon::iconString( SegoeIcon::OpenInNewWindow ), card );
        cornerIcon->setObjectName( QStringLiteral( "homeMutedText" ) );
        cornerIcon->setFont( ExFontIcon::iconFont( 12 ) );
        cornerIcon->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        lay->addWidget( cornerIcon, 0, Qt::AlignRight | Qt::AlignBottom );

        return card;
    }

    void rebuildBannerCache( int w, int h, bool dark, qreal dpr )
    {
        m_cachedSize = QSize( w, h );
        m_cachedDark = dark;
        m_cachedDpr  = dpr;

        QPixmap out( qCeil( w * dpr ), qCeil( h * dpr ) );
        out.setDevicePixelRatio( dpr );
        out.fill( Qt::transparent );

        QPainter p( &out );
        p.setRenderHints( QPainter::Antialiasing | QPainter::SmoothPixmapTransform );

        const QRectF r( 0.0, 0.0, w, h );
        qreal topRadius = 4.0;
        if ( qApp )
        {
            const QVariant rProp = qApp->property( "secondLevelRoundingRadius" );
            if ( rProp.isValid() )
            {
                topRadius = qMax<qreal>( 0.0, rProp.toReal() );
            }
        }

        // 顶部两角与外层 PE_Frame 完全同源圆弧裁剪
        QPainterPath clipPath;
        clipPath.addRoundedRect( QRectF( r.left(), r.top(), r.width(), r.height() + topRadius ), topRadius, topRadius );
        p.setClipPath( clipPath );

        // 靠右等比铺满第一版 3D 丝绸波浪，左侧留清透空间给标题与 3 张大卡
        const QPixmap& src = dark ? m_darkPixmap : m_lightPixmap;
        if ( !src.isNull() )
        {
            const QSizeF scaledSize = QSizeF( src.size() ).scaled( r.size(), Qt::KeepAspectRatioByExpanding );
            const QRectF targetRect( r.right() - scaledSize.width(),
                                     r.center().y() - scaledSize.height() / 2.0,
                                     scaledSize.width(),
                                     scaledSize.height() );
            p.drawPixmap( targetRect, src, QRectF( src.rect() ) );
        }

        // 底部柔和 Alpha 羽化
        p.setClipping( false );
        p.setCompositionMode( QPainter::CompositionMode_DestinationIn );
        QLinearGradient fadeMask( r.topLeft(), r.bottomLeft() );
        fadeMask.setColorAt( 0.00, QColor( 0, 0, 0, 255 ) );
        fadeMask.setColorAt( 0.80, QColor( 0, 0, 0, 255 ) );
        fadeMask.setColorAt( 1.00, QColor( 0, 0, 0, 0 ) );
        p.fillRect( r, fadeMask );
        p.end();

        m_cachedBanner = out;
    }

    QPixmap m_lightPixmap;
    QPixmap m_darkPixmap;
    QPixmap m_cachedBanner;
    QSize m_cachedSize;
    bool m_cachedDark{ false };
    qreal m_cachedDpr{ 1.0 };

    ClickableFluentCard* m_githubCard{ nullptr };
    ClickableFluentCard* m_guideCard{ nullptr };
    HeroQuickCodeCard* m_codeCard{ nullptr };
};

/// 局部原生预览容器：启用 FluentUI3 时完全透明融入卡片，注释对比退回原生样式时呈现经典浅灰画布确保文字清晰
class LivePreviewStage final : public QWidget
{
public:
    explicit LivePreviewStage( QWidget* parent = nullptr )
        : QWidget( parent )
    {
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
    }

    void setNativeBackdrop( bool active )
    {
        if ( m_nativeBackdrop != active )
        {
            m_nativeBackdrop = active;
            update();
        }
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        if ( !m_nativeBackdrop )
        {
            return;
        }
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );
        painter.setPen( Qt::NoPen );
        painter.setBrush( QColor( 240, 240, 240 ) );
        painter.drawRoundedRect( QRectF( rect() ), 4.0, 4.0 );
    }

private:
    bool m_nativeBackdrop{ false };
};

/// 中部左栏：实时外观快切 + 可「注释/启用」一行 QStyle 的原生控件魔法对比卡
class AppearanceLiveCard final : public ClickableFluentCard
{
public:
    explicit AppearanceLiveCard( QWidget* parent = nullptr )
        : ClickableFluentCard( parent )
    {
        setCursor( Qt::ArrowCursor );
        setMinimumHeight( 216 );

        auto* lay = new QVBoxLayout( this );
        lay->setContentsMargins( 18, 16, 18, 14 );
        lay->setSpacing( 10 );

        // 标题行：官方 3D 图标 + 标题 + 右上角跳转
        auto* header = new QHBoxLayout();
        header->setContentsMargins( 0, 0, 0, 0 );
        header->setSpacing( 10 );
        header->addWidget( new HomeImageIcon( QStringLiteral( ":/images/home/icon_palette.png" ), 28, false, this ), 0, Qt::AlignVCenter );

        auto* titleLabel = new QLabel( tr( "实时外观与一行 QStyle 对比" ), this );
        QFont tf         = titleLabel->font();
        tf.setPixelSize( 14 );
        tf.setBold( true );
        titleLabel->setFont( tf );
        titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        header->addWidget( titleLabel );
        header->addStretch( 1 );
        m_settingsBtn = new SubtleLinkButton( tr( "完整设置 ›" ), this );
        header->addWidget( m_settingsBtn );
        lay->addLayout( header );

        // 上半区：主题 / 材质分段切换 + 强调色圆点
        auto* controlsRow = new QHBoxLayout();
        controlsRow->setContentsMargins( 0, 0, 0, 0 );
        controlsRow->setSpacing( 10 );

        m_themeTab = new QTabBar( this );
        m_themeTab->setProperty( TabBarStyleProperty, Segmented_WinUI3 );
        m_themeTab->setExpanding( false );
        m_themeTab->addTab( tr( "浅色" ) );
        m_themeTab->addTab( tr( "暗色" ) );
        controlsRow->addWidget( m_themeTab );

        m_bgTab = new QTabBar( this );
        m_bgTab->setProperty( TabBarStyleProperty, Segmented_WinUI3 );
        m_bgTab->setExpanding( false );
        m_bgTab->addTab( tr( "标准" ) );
        m_bgTab->addTab( tr( "壁纸" ) );
        m_bgTab->addTab( QStringLiteral( "DWM" ) );
        controlsRow->addWidget( m_bgTab );

        controlsRow->addSpacing( 4 );

        struct AccentPreset
        {
            QColor displayColor;
            QColor applyColor;
            QString name;
        };
        const QList<AccentPreset> presets = {
            { QColor( QStringLiteral( "#0078D4" ) ), QColor(), tr( "默认蓝" ) },
            { QColor( QStringLiteral( "#00B7C3" ) ), QColor( QStringLiteral( "#00B7C3" ) ), tr( "湖青" ) },
            { QColor( QStringLiteral( "#107C10" ) ), QColor( QStringLiteral( "#107C10" ) ), tr( "森绿" ) },
            { QColor( QStringLiteral( "#881798" ) ), QColor( QStringLiteral( "#881798" ) ), tr( "紫罗兰" ) },
            { QColor( QStringLiteral( "#E3008C" ) ), QColor( QStringLiteral( "#E3008C" ) ), tr( "品红" ) },
            { QColor( QStringLiteral( "#FF8C00" ) ), QColor( QStringLiteral( "#FF8C00" ) ), tr( "琥珀橙" ) },
        };
        for ( const AccentPreset& preset : presets )
        {
            auto* dot      = new AccentDotButton( preset.displayColor, preset.applyColor, preset.name, this );
            dot->onClicked = [ this ]( const QColor& color )
            {
                if ( onAccentSelected )
                {
                    onAccentSelected( color );
                }
            };
            m_dots.push_back( dot );
            controlsRow->addWidget( dot );
        }
        controlsRow->addStretch( 1 );
        lay->addLayout( controlsRow );

        lay->addWidget( new SubtleDivider( this ) );

        // 魔法代码开关条：原生只读 QLineEdit + 右侧对比按钮，实时「注释 / 启用」此行 QStyle 观察下方控件变化
        auto* magicRow = new QHBoxLayout();
        magicRow->setContentsMargins( 0, 0, 0, 0 );
        magicRow->setSpacing( 10 );

        m_magicCodeEdit = new QLineEdit( QStringLiteral( "qApp->setStyle( \"FluentUI3\" );" ), this );
        m_magicCodeEdit->setReadOnly( true );
        m_magicCodeEdit->setFont( resolveCodeFont( 12 ) );
        m_magicCodeEdit->setToolTip( tr( "点击右侧按钮注释或启用此行代码，实时对比原生 Qt 与 FluentUI3 效果" ) );
        magicRow->addWidget( m_magicCodeEdit, 1 );

        m_magicToggleBtn = new QPushButton( tr( "注释对比" ), this );
        m_magicToggleBtn->setCursor( Qt::PointingHandCursor );
        m_magicToggleBtn->setMinimumWidth( 96 );
        magicRow->addWidget( m_magicToggleBtn );
        lay->addLayout( magicRow );

        // 下半区：局部原生预览舞台（仅这 3 个标准 QWidget 受上方魔法行控制，主窗口始终保持 FluentUI3）
        m_previewStage = new LivePreviewStage( this );
        auto* previewRow = new QHBoxLayout( m_previewStage );
        previewRow->setContentsMargins( 10, 8, 10, 8 );
        previewRow->setSpacing( 16 );

        m_previewBtn = new QPushButton( tr( "强调按钮" ), m_previewStage );
        m_previewBtn->setProperty( ButtonAccentStyleProperty, true );
        m_previewBtn->setCursor( Qt::PointingHandCursor );
        m_previewBtn->setMinimumWidth( 88 );
        previewRow->addWidget( m_previewBtn );

        m_previewSwitch = new QCheckBox( tr( "开关" ), m_previewStage );
        m_previewSwitch->setProperty( SwitchStyleProperty, true );
        m_previewSwitch->setChecked( true );
        previewRow->addWidget( m_previewSwitch );

        m_previewSlider = new QSlider( Qt::Horizontal, m_previewStage );
        m_previewSlider->setRange( 0, 100 );
        m_previewSlider->setValue( 68 );
        m_previewSlider->setProperty( SliderValueTipProperty, true );
        m_previewSlider->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );
        previewRow->addWidget( m_previewSlider, 1 );

        m_previewValLabel = new QLabel( QStringLiteral( "68%" ), m_previewStage );
        m_previewValLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
        m_previewValLabel->setFixedWidth( 34 );
        m_previewValLabel->setAlignment( Qt::AlignRight | Qt::AlignVCenter );
        QFont vf = m_previewValLabel->font();
        vf.setPixelSize( 12 );
        m_previewValLabel->setFont( vf );
        previewRow->addWidget( m_previewValLabel );

        lay->addWidget( m_previewStage );

        connect( m_previewSlider,
                 &QSlider::valueChanged,
                 m_previewValLabel,
                 [ this ]( int v ) { m_previewValLabel->setText( QStringLiteral( "%1%" ).arg( v ) ); } );
        connect( m_previewSwitch,
                 &QCheckBox::toggled,
                 this,
                 [ this ]( bool enabled )
                 {
                     m_previewBtn->setEnabled( enabled );
                     m_previewSlider->setEnabled( enabled );
                 } );
        connect( m_previewBtn,
                 &QPushButton::clicked,
                 m_previewSlider,
                 [ this ]()
                 {
                     const int next = m_previewSlider->value() >= 90 ? 25 : qMin( 100, m_previewSlider->value() + 15 );
                     m_previewSlider->setValue( next );
                 } );

        connect( m_magicToggleBtn,
                 &QPushButton::clicked,
                 this,
                 [ this ]() { setPreviewFluentEnabled( !m_previewFluentEnabled ); } );

        connect( m_themeTab,
                 &QTabBar::currentChanged,
                 this,
                 [ this ]( int index )
                 {
                     if ( !m_syncing && onThemeSelected )
                     {
                         onThemeSelected( index == 1 );
                     }
                 } );
        connect( m_bgTab,
                 &QTabBar::currentChanged,
                 this,
                 [ this ]( int index )
                 {
                     if ( !m_syncing && onBgModeSelected )
                     {
                         onBgModeSelected( index );
                     }
                 } );
    }

    ~AppearanceLiveCard() override
    {
        // 先解除子控件对 m_fallbackStyle 的引用再析构，杜绝悬空指针
        for ( QWidget* w : previewWidgets() )
        {
            if ( w )
            {
                w->setStyle( nullptr );
            }
        }
    }

    SubtleLinkButton* settingsButton() const { return m_settingsBtn; }

    void refreshTheme()
    {
        refreshMagicCodeEditStyle();
        if ( !m_previewFluentEnabled && m_fallbackStyle )
        {
            // 全局主题刷新后保持局部原生对比区的经典黑字可读性
            const QPalette nativePal = m_fallbackStyle->standardPalette();
            for ( QWidget* w : previewWidgets() )
            {
                if ( w )
                {
                    w->setPalette( nativePal );
                }
            }
        }
    }

    void syncState( bool dark, int bgMode, const QColor& accentColor )
    {
        m_syncing = true;
        m_themeTab->setCurrentIndex( dark ? 1 : 0 );
        m_bgTab->setCurrentIndex( qBound( 0, bgMode, m_bgTab->count() - 1 ) );

        bool matched = false;
        for ( AccentDotButton* dot : m_dots )
        {
            const bool isMatch = ( !accentColor.isValid() && !dot->applyColor().isValid() )
                                 || ( accentColor.isValid() && dot->applyColor().isValid()
                                      && accentColor.name( QColor::HexRgb ).compare( dot->applyColor().name( QColor::HexRgb ),
                                                                                     Qt::CaseInsensitive )
                                             == 0 );
            dot->setSelected( isMatch );
            matched = matched || isMatch;
        }
        if ( !matched && !m_dots.isEmpty() && !accentColor.isValid() )
        {
            m_dots.first()->setSelected( true );
        }
        m_syncing = false;
    }

    std::function<void( bool )> onThemeSelected;
    std::function<void( int )> onBgModeSelected;
    std::function<void( const QColor& )> onAccentSelected;

private:
    QVector<QWidget*> previewWidgets() const { return { m_previewBtn, m_previewSwitch, m_previewSlider, m_previewValLabel }; }

    void refreshMagicCodeEditStyle()
    {
        QFont f = resolveCodeFont( 12 );
        f.setItalic( !m_previewFluentEnabled );
        m_magicCodeEdit->setFont( f );

        if ( m_previewFluentEnabled )
        {
            m_magicCodeEdit->setText( QStringLiteral( "qApp->setStyle( \"FluentUI3\" );" ) );
            m_magicCodeEdit->setPalette( QPalette() );
        }
        else
        {
            m_magicCodeEdit->setText( QStringLiteral( "// qApp->setStyle( \"FluentUI3\" );" ) );
            QPalette pal = palette();
            pal.setColor( QPalette::Text, isDarkTheme( pal ) ? QColor( QStringLiteral( "#6A9955" ) ) : QColor( QStringLiteral( "#008000" ) ) );
            m_magicCodeEdit->setPalette( pal );
        }
        m_magicCodeEdit->setCursorPosition( 0 );
    }

    void setPreviewFluentEnabled( bool enabled )
    {
        if ( m_previewFluentEnabled == enabled )
        {
            return;
        }
        m_previewFluentEnabled = enabled;
        refreshMagicCodeEditStyle();

        if ( !enabled && !m_fallbackStyle )
        {
            QStyle* created = QStyleFactory::create( QStringLiteral( "windowsvista" ) );
            if ( !created )
            {
                created = QStyleFactory::create( QStringLiteral( "windows" ) );
            }
            if ( !created )
            {
                created = QStyleFactory::create( QStringLiteral( "fusion" ) );
            }
            m_fallbackStyle.reset( created );
        }

        if ( enabled || !m_fallbackStyle )
        {
            m_previewStage->setNativeBackdrop( false );
            for ( QWidget* w : previewWidgets() )
            {
                if ( w )
                {
                    w->setStyle( nullptr );
                    w->setPalette( QPalette() );
                    if ( QStyle* s = w->style() )
                    {
                        s->unpolish( w );
                        s->polish( w );
                    }
                    w->update();
                }
            }
            refreshMutedLabels( m_previewStage );
            m_magicToggleBtn->setText( tr( "注释对比" ) );
            m_magicToggleBtn->setProperty( ButtonAccentStyleProperty, false );
        }
        else
        {
            m_previewStage->setNativeBackdrop( true );
            const QPalette nativePal = m_fallbackStyle->standardPalette();
            for ( QWidget* w : previewWidgets() )
            {
                if ( w )
                {
                    w->setStyle( m_fallbackStyle.get() );
                    w->setPalette( nativePal );
                    w->update();
                }
            }
            m_magicToggleBtn->setText( tr( "启用 FluentUI3" ) );
            m_magicToggleBtn->setProperty( ButtonAccentStyleProperty, true );
        }

        // 刷新按钮 accent 动态属性外观
        m_magicToggleBtn->style()->unpolish( m_magicToggleBtn );
        m_magicToggleBtn->style()->polish( m_magicToggleBtn );
        m_magicToggleBtn->update();
    }

    SubtleLinkButton* m_settingsBtn{ nullptr };
    QTabBar* m_themeTab{ nullptr };
    QTabBar* m_bgTab{ nullptr };
    QVector<AccentDotButton*> m_dots;
    bool m_syncing{ false };

    QLineEdit* m_magicCodeEdit{ nullptr };
    QPushButton* m_magicToggleBtn{ nullptr };
    LivePreviewStage* m_previewStage{ nullptr };
    QPushButton* m_previewBtn{ nullptr };
    QCheckBox* m_previewSwitch{ nullptr };
    QSlider* m_previewSlider{ nullptr };
    QLabel* m_previewValLabel{ nullptr };
    std::unique_ptr<QStyle> m_fallbackStyle;
    bool m_previewFluentEnabled{ true };
};

/// 中部右栏：本机实时系统遥测卡（同款 ClickableFluentCard + 官方 3D 图表图标 + 平滑面积折线图）
class TelemetryLiveCard final : public ClickableFluentCard
{
public:
    explicit TelemetryLiveCard( QWidget* parent = nullptr )
        : ClickableFluentCard( parent )
    {
        setCursor( Qt::ArrowCursor );
        setMinimumHeight( 216 );

        auto* lay = new QVBoxLayout( this );
        lay->setContentsMargins( 18, 16, 18, 14 );
        lay->setSpacing( 8 );

        auto* header = new QHBoxLayout();
        header->setContentsMargins( 0, 0, 0, 0 );
        header->setSpacing( 10 );
        header->addWidget( new HomeImageIcon( QStringLiteral( ":/images/home/icon_chart.png" ), 28, false, this ), 0, Qt::AlignVCenter );

        auto* titleLabel = new QLabel( tr( "本机实时遥测" ), this );
        QFont tf         = titleLabel->font();
        tf.setPixelSize( 14 );
        tf.setBold( true );
        titleLabel->setFont( tf );
        titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        header->addWidget( titleLabel );
        header->addStretch( 1 );

        m_monitorBtn = new SubtleLinkButton( tr( "系统监视 ›" ), this );
        header->addWidget( m_monitorBtn );
        lay->addLayout( header );

        auto* metricsRow = new QHBoxLayout();
        metricsRow->setContentsMargins( 0, 0, 0, 0 );
        metricsRow->setSpacing( 14 );

        m_cpuLabel = new QLabel( QStringLiteral( "CPU  --" ), this );
        QFont cf   = m_cpuLabel->font();
        cf.setPixelSize( 16 );
        cf.setBold( true );
        m_cpuLabel->setFont( cf );
        m_cpuLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        metricsRow->addWidget( m_cpuLabel );

        m_memLabel = new QLabel( tr( "内存  --" ), this );
        m_memLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
        QFont mf = m_memLabel->font();
        mf.setPixelSize( 13 );
        m_memLabel->setFont( mf );
        m_memLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        metricsRow->addWidget( m_memLabel );

        metricsRow->addStretch( 1 );

        auto* liveDot = new LiveStatusDot( this );
        liveDot->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        metricsRow->addWidget( liveDot, 0, Qt::AlignVCenter );

        auto* liveTag = new QLabel( QStringLiteral( "Live · 1s" ), this );
        liveTag->setObjectName( QStringLiteral( "homeMutedText" ) );
        QFont lf = liveTag->font();
        lf.setPixelSize( 11 );
        liveTag->setFont( lf );
        liveTag->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        metricsRow->addWidget( liveTag );
        lay->addLayout( metricsRow );

        m_sparkline = new MinimalSparkline( this );
        m_sparkline->setAttribute( Qt::WA_TransparentForMouseEvents, true );
        lay->addWidget( m_sparkline, 1 );
    }

    SubtleLinkButton* monitorButton() const { return m_monitorBtn; }

    void updateSnapshot( const SystemResourceSnapshot& snapshot )
    {
        if ( !snapshot.available )
        {
            return;
        }
        if ( snapshot.cpuUsage >= 0.0 )
        {
            m_cpuLabel->setText( QStringLiteral( "CPU  %1%" ).arg( qRound( snapshot.cpuUsage ) ) );
            m_sparkline->pushValue( snapshot.cpuUsage );
        }
        if ( snapshot.totalMemoryBytes > 0 )
        {
            m_memLabel->setText( tr( "内存  %1%" ).arg( qRound( snapshot.memoryUsage ) ) );
        }
    }

private:
    SubtleLinkButton* m_monitorBtn{ nullptr };
    QLabel* m_cpuLabel{ nullptr };
    QLabel* m_memLabel{ nullptr };
    MinimalSparkline* m_sparkline{ nullptr };
};

/// 响应式双栏实时互动容器（宽屏 54:46，窄屏自动叠为单列）
class LiveShowcaseRow final : public QWidget
{
public:
    LiveShowcaseRow( QWidget* leftCard, QWidget* rightCard, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_left( leftCard )
        , m_right( rightCard )
    {
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );

        m_root = new QVBoxLayout( this );
        m_root->setContentsMargins( 0, 0, 0, 0 );
        m_root->setSpacing( 12 );

        m_hRow = new QHBoxLayout();
        m_hRow->setContentsMargins( 0, 0, 0, 0 );
        m_hRow->setSpacing( 12 );
        m_root->addLayout( m_hRow );

        applyMode( false );
    }

protected:
    void resizeEvent( QResizeEvent* event ) override
    {
        QWidget::resizeEvent( event );
        applyMode( event->size().width() < 820 );
    }

private:
    void applyMode( bool stacked )
    {
        if ( m_initialized && m_stacked == stacked )
        {
            return;
        }
        m_initialized = true;
        m_stacked     = stacked;

        m_hRow->removeWidget( m_left );
        m_hRow->removeWidget( m_right );
        m_root->removeWidget( m_left );
        m_root->removeWidget( m_right );

        if ( stacked )
        {
            m_root->addWidget( m_left );
            m_root->addWidget( m_right );
        }
        else
        {
            m_hRow->addWidget( m_left, 56 );
            m_hRow->addWidget( m_right, 44 );
        }
    }

    QVBoxLayout* m_root{ nullptr };
    QHBoxLayout* m_hRow{ nullptr };
    QWidget* m_left{ nullptr };
    QWidget* m_right{ nullptr };
    bool m_initialized{ false };
    bool m_stacked{ false };
};

/// 响应式 1~4 列等宽精选模块网格
class FeaturedCardGrid final : public QWidget
{
public:
    FeaturedCardGrid( int minCardWidth, int maxColumns, int spacing, QWidget* parent = nullptr )
        : QWidget( parent )
        , m_minCardWidth( minCardWidth )
        , m_maxColumns( maxColumns )
        , m_spacing( spacing )
    {
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );

        m_grid = new QGridLayout( this );
        m_grid->setContentsMargins( 0, 0, 0, 0 );
        m_grid->setHorizontalSpacing( spacing );
        m_grid->setVerticalSpacing( spacing );
    }

    void setCards( const QVector<QWidget*>& cards )
    {
        for ( QWidget* oldCard : m_cards )
        {
            m_grid->removeWidget( oldCard );
            oldCard->deleteLater();
        }
        m_cards       = cards;
        m_currentCols = 0;
        relayout( width() );
    }

protected:
    void resizeEvent( QResizeEvent* event ) override
    {
        QWidget::resizeEvent( event );
        relayout( event->size().width() );
    }

private:
    void relayout( int availableWidth )
    {
        if ( m_cards.isEmpty() )
        {
            return;
        }
        const int effectiveWidth = availableWidth > 0 ? availableWidth : 960;
        const int targetCols =
            qBound( 1, ( effectiveWidth + m_spacing ) / qMax( 1, m_minCardWidth + m_spacing ), m_maxColumns );
        if ( targetCols == m_currentCols )
        {
            return;
        }

        for ( QWidget* card : m_cards )
        {
            m_grid->removeWidget( card );
        }
        for ( int c = 0; c < m_maxColumns; ++c )
        {
            m_grid->setColumnStretch( c, 0 );
        }

        m_currentCols = targetCols;
        for ( int c = 0; c < targetCols; ++c )
        {
            m_grid->setColumnStretch( c, 1 );
        }
        for ( int i = 0; i < m_cards.size(); ++i )
        {
            m_grid->addWidget( m_cards.at( i ), i / targetCols, i % targetCols );
        }
        updateGeometry();
    }

    QGridLayout* m_grid{ nullptr };
    QVector<QWidget*> m_cards;
    int m_minCardWidth{ 230 };
    int m_maxColumns{ 4 };
    int m_spacing{ 12 };
    int m_currentCols{ 0 };
};

/// 创建底部精选模块官方 3D 图标卡
ClickableFluentCard* createFeaturedCard( const PageHome::FeaturedCardItem& item, QWidget* parent )
{
    auto* card = new ClickableFluentCard( parent );
    card->setFixedHeight( 92 );
    card->setSizePolicy( QSizePolicy::Expanding, QSizePolicy::Fixed );

    auto* row = new QHBoxLayout( card );
    row->setContentsMargins( 16, 14, 14, 14 );
    row->setSpacing( 14 );

    row->addWidget( new HomeImageIcon( item.iconPath, 44, false, card ), 0, Qt::AlignVCenter );

    auto* textCol = new QVBoxLayout();
    textCol->setContentsMargins( 0, 0, 0, 0 );
    textCol->setSpacing( 4 );

    auto* headerRow = new QHBoxLayout();
    headerRow->setContentsMargins( 0, 0, 0, 0 );
    headerRow->setSpacing( 6 );

    auto* titleLabel = new QLabel( item.title, card );
    QFont tf         = titleLabel->font();
    tf.setPixelSize( 14 );
    tf.setBold( true );
    titleLabel->setFont( tf );
    titleLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );
    headerRow->addWidget( titleLabel, 1 );
    headerRow->addWidget( new AccentStatusDot( card ), 0, Qt::AlignTop | Qt::AlignRight );

    auto* descLabel = new QLabel( item.description, card );
    descLabel->setObjectName( QStringLiteral( "homeMutedText" ) );
    descLabel->setWordWrap( true );
    QFont df = descLabel->font();
    df.setPixelSize( 12 );
    descLabel->setFont( df );
    descLabel->setAttribute( Qt::WA_TransparentForMouseEvents, true );

    textCol->addLayout( headerRow );
    textCol->addWidget( descLabel, 1 );
    row->addLayout( textCol, 1 );

    return card;
}

/// 顶层透明穿透的 1px 圆角边框覆盖层：复用当前 QStyle 的 PE_Frame 原生描边，确保四角圆角始终完整
class HomeFrameBorderOverlay final : public QFrame
{
public:
    explicit HomeFrameBorderOverlay( QWidget* parent = nullptr )
        : QFrame( parent )
    {
        setFrameShape( QFrame::StyledPanel );
        setAutoFillBackground( false );
        setAttribute( Qt::WA_StyledBackground, false );
        setAttribute( Qt::WA_TransparentForMouseEvents, true );
        setFocusPolicy( Qt::NoFocus );
    }

protected:
    void paintEvent( QPaintEvent* ) override
    {
        QPainter painter( this );
        painter.setRenderHint( QPainter::Antialiasing, true );

        QStyleOptionFrame opt;
        initStyleOption( &opt );
        opt.palette.setBrush( QPalette::Base, Qt::NoBrush );
        style()->drawPrimitive( QStyle::PE_Frame, &opt, &painter, this );
    }
};
}  // namespace

PageHome::PageHome( QWidget* parent )
    : QFrame( parent )
{
    setFrameShape( QFrame::NoFrame );
    setAutoFillBackground( false );
    setAttribute( Qt::WA_StyledBackground, false );

    auto* rootLayout = new QVBoxLayout( this );
    rootLayout->setContentsMargins( 0, 0, 0, 0 );
    rootLayout->setSpacing( 0 );

    m_scrollArea = new QScrollArea( this );
    m_scrollArea->setWidgetResizable( true );
    m_scrollArea->setFrameShape( QFrame::NoFrame );
    m_scrollArea->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    m_scrollArea->setAutoFillBackground( false );
    m_scrollArea->viewport()->setAutoFillBackground( false );
    m_scrollArea->viewport()->setAttribute( Qt::WA_StyledBackground, false );
    rootLayout->addWidget( m_scrollArea );

    m_contentWidget = new QWidget( m_scrollArea );
    m_contentWidget->setAutoFillBackground( false );
    m_contentWidget->setAttribute( Qt::WA_StyledBackground, false );
    m_scrollArea->setWidget( m_contentWidget );

    auto* contentLayout = new QVBoxLayout( m_contentWidget );
    contentLayout->setContentsMargins( 0, 0, 0, 28 );
    contentLayout->setSpacing( 0 );

    // 1. 顶部满血 3D 丝绸波浪 Hero 区（标题 + 2 图标卡 + 1 宽幅代码卡）
    auto* heroBanner = new HomeHeroBanner( m_contentWidget );
    m_heroBanner     = heroBanner;
    contentLayout->addWidget( m_heroBanner );

    // 2. 下方主体区域（实时体验双栏 + 底部 2 排精选模块）
    auto* bodyContainer = new QWidget( m_contentWidget );
    bodyContainer->setAutoFillBackground( false );
    bodyContainer->setAttribute( Qt::WA_StyledBackground, false );
    auto* bodyLayout = new QVBoxLayout( bodyContainer );
    bodyLayout->setContentsMargins( 28, 16, 28, 0 );
    bodyLayout->setSpacing( 22 );

    QFont sectionFont = font();
    sectionFont.setPixelSize( 17 );
    sectionFont.setBold( true );

    // 分组 1：实时体验（双栏 Bento）
    auto* liveSection = new QWidget( bodyContainer );
    liveSection->setAutoFillBackground( false );
    liveSection->setAttribute( Qt::WA_StyledBackground, false );
    auto* liveLayout = new QVBoxLayout( liveSection );
    liveLayout->setContentsMargins( 0, 0, 0, 0 );
    liveLayout->setSpacing( 12 );

    auto* liveTitle = new QLabel( tr( "实时体验" ), liveSection );
    liveTitle->setFont( sectionFont );
    liveLayout->addWidget( liveTitle );

    auto* appearanceCard     = new AppearanceLiveCard( liveSection );
    auto* telemetryCard      = new TelemetryLiveCard( liveSection );
    m_appearancePreviewCard  = appearanceCard;
    m_telemetryCard          = telemetryCard;
    liveLayout->addWidget( new LiveShowcaseRow( appearanceCard, telemetryCard, liveSection ) );
    bodyLayout->addWidget( liveSection );

    // 分组 2：精选模块（2 排 6 张官方 3D 图标卡）
    m_featuredSection = new QWidget( bodyContainer );
    m_featuredSection->setAutoFillBackground( false );
    m_featuredSection->setAttribute( Qt::WA_StyledBackground, false );
    auto* featuredLayout = new QVBoxLayout( m_featuredSection );
    featuredLayout->setContentsMargins( 0, 0, 0, 0 );
    featuredLayout->setSpacing( 12 );

    auto* featuredTitle = new QLabel( tr( "精选模块" ), m_featuredSection );
    featuredTitle->setFont( sectionFont );
    featuredLayout->addWidget( featuredTitle );

    m_featuredGrid = new FeaturedCardGrid( 260, 3, 12, m_featuredSection );
    featuredLayout->addWidget( m_featuredGrid );
    bodyLayout->addWidget( m_featuredSection );

    bodyLayout->addStretch( 1 );
    contentLayout->addWidget( bodyContainer, 1 );

    // 顶层 1px 原生圆角边框层
    m_borderOverlay = new HomeFrameBorderOverlay( this );
    m_borderOverlay->setGeometry( rect() );
    m_borderOverlay->raise();

    // 绑定 Hero 卡片交互
    heroBanner->githubCard()->onClicked = [ this ]()
    {
        if ( m_links.githubUrl.isValid() && !m_links.githubUrl.isEmpty() )
        {
            QDesktopServices::openUrl( m_links.githubUrl );
        }
    };
    heroBanner->guideCard()->onClicked = [ this ]()
    {
        if ( m_links.guideUrl.isValid() && !m_links.guideUrl.isEmpty() )
        {
            QDesktopServices::openUrl( m_links.guideUrl );
        }
    };
    connect( heroBanner->codeCard()->changelogButton(),
             &QToolButton::clicked,
             this,
             [ this ]()
             {
                 if ( m_links.changelogPageIndex >= 0 )
                 {
                     emit navigateRequested( m_links.changelogPageIndex );
                 }
             } );

    // 绑定中部双栏卡片右上角按钮跳转与外观双向同步信号（点击卡片空白区域不误触跳转）
    connect( appearanceCard->settingsButton(),
             &QToolButton::clicked,
             this,
             [ this ]()
             {
                 if ( m_links.settingsPageIndex >= 0 )
                 {
                     emit navigateRequested( m_links.settingsPageIndex );
                 }
             } );
    connect( telemetryCard->monitorButton(),
             &QToolButton::clicked,
             this,
             [ this ]()
             {
                 if ( m_links.systemResourcesPageIndex >= 0 )
                 {
                     emit navigateRequested( m_links.systemResourcesPageIndex );
                 }
             } );

    appearanceCard->onThemeSelected  = [ this ]( bool dark ) { emit themeChangeRequested( dark ); };
    appearanceCard->onBgModeSelected = [ this ]( int mode ) { emit backgroundModeChangeRequested( mode ); };
    appearanceCard->onAccentSelected = [ this ]( const QColor& color ) { emit accentColorChangeRequested( color ); };

    // 本机实时系统遥测采集器（仅首页可见时运行）
    m_telemetryProvider = new SystemResourceProvider( this );
    connect( m_telemetryProvider, &SystemResourceProvider::snapshotReady, this, &PageHome::onTelemetrySnapshot );

    refreshThemeStyles();
}

PageHome::~PageHome()
{
    if ( m_telemetryProvider )
    {
        m_telemetryProvider->stop();
    }
}

void PageHome::setPageLinks( const PageLinks& links )
{
    m_links = links;
    if ( auto* hero = static_cast<HomeHeroBanner*>( m_heroBanner ) )
    {
        hero->codeCard()->changelogButton()->setVisible( m_links.changelogPageIndex >= 0 );
    }
    if ( auto* card = static_cast<AppearanceLiveCard*>( m_appearancePreviewCard ) )
    {
        card->settingsButton()->setVisible( m_links.settingsPageIndex >= 0 );
    }
    if ( auto* card = static_cast<TelemetryLiveCard*>( m_telemetryCard ) )
    {
        card->monitorButton()->setVisible( m_links.systemResourcesPageIndex >= 0 );
    }
}

void PageHome::setFeaturedCards( const QList<FeaturedCardItem>& items )
{
    m_featuredSection->setVisible( !items.isEmpty() );
    if ( auto* grid = static_cast<FeaturedCardGrid*>( m_featuredGrid ) )
    {
        QVector<QWidget*> cards;
        cards.reserve( items.size() );
        for ( const FeaturedCardItem& item : items )
        {
            ClickableFluentCard* card = createFeaturedCard( item, grid );
            card->onClicked           = [ this, pageIndex = item.pageIndex ]()
            {
                if ( pageIndex >= 0 )
                {
                    emit navigateRequested( pageIndex );
                }
            };
            cards.push_back( card );
        }
        grid->setCards( cards );
    }
    refreshThemeStyles();
}

void PageHome::syncAppearanceState( bool dark, int bgMode, const QColor& accentColor )
{
    if ( auto* card = static_cast<AppearanceLiveCard*>( m_appearancePreviewCard ) )
    {
        card->syncState( dark, bgMode, accentColor );
    }
}

void PageHome::changeEvent( QEvent* event )
{
    QFrame::changeEvent( event );
    if ( !event )
    {
        return;
    }

    if ( event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange
         || event->type() == QEvent::StyleChange )
    {
        refreshThemeStyles();
    }
}

void PageHome::showEvent( QShowEvent* event )
{
    QFrame::showEvent( event );
    syncAppearanceFromApp();
    if ( m_telemetryProvider && !m_telemetryProvider->isRunning() )
    {
        m_telemetryProvider->start( 1000 );
    }
}

void PageHome::hideEvent( QHideEvent* event )
{
    QFrame::hideEvent( event );
    if ( m_telemetryProvider && m_telemetryProvider->isRunning() )
    {
        m_telemetryProvider->stop();
    }
}

void PageHome::paintEvent( QPaintEvent* )
{
    QPainter painter( this );
    painter.setRenderHint( QPainter::Antialiasing, true );

    QStyleOptionFrame opt;
    initStyleOption( &opt );
    opt.frameShape = QFrame::NoFrame;
    style()->drawPrimitive( QStyle::PE_Frame, &opt, &painter, this );
}

void PageHome::resizeEvent( QResizeEvent* event )
{
    QFrame::resizeEvent( event );
    if ( m_borderOverlay )
    {
        m_borderOverlay->setGeometry( rect() );
        m_borderOverlay->raise();
    }
}

void PageHome::syncAppearanceFromApp()
{
    const bool dark  = isDarkTheme( palette() );
    const int bgMode = qApp ? qApp->property( "_q_widget_mode" ).toInt() : 0;
    QColor accent;
    if ( qApp )
    {
        const QVariant v = qApp->property( "_q_accent_color" );
        if ( v.isValid() && v.canConvert<QColor>() )
        {
            accent = v.value<QColor>();
        }
    }
    syncAppearanceState( dark, bgMode, accent );
}

void PageHome::refreshThemeStyles()
{
    if ( auto* banner = static_cast<HomeHeroBanner*>( m_heroBanner ) )
    {
        banner->invalidateCache();
    }
    syncAppearanceFromApp();
    refreshMutedLabels( m_contentWidget );
    if ( auto* appearance = static_cast<AppearanceLiveCard*>( m_appearancePreviewCard ) )
    {
        appearance->refreshTheme();
    }
    if ( m_borderOverlay )
    {
        m_borderOverlay->update();
    }
    update();
}

void PageHome::onTelemetrySnapshot( const SystemResourceSnapshot& snapshot )
{
    if ( auto* telemetry = static_cast<TelemetryLiveCard*>( m_telemetryCard ) )
    {
        telemetry->updateSnapshot( snapshot );
    }
}
