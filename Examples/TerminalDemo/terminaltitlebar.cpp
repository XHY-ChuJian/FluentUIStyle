#include "terminaltitlebar.h"

#include <exfonticon.h>
#include <extabbar.h>

#ifdef TERMINALDEMO_ENABLE_FRAMELESS
#include <QWKWidgets/widgetwindowagent.h>
#endif

#include <QEvent>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWindow>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

constexpr QChar kGlyphMinimize(0xE921);
constexpr QChar kGlyphMaximize(0xE922);
constexpr QChar kGlyphRestore(0xE923);
constexpr QChar kGlyphClose(0xE8BB);
constexpr QChar kGlyphThemeLight(0xE706);
constexpr QChar kGlyphThemeDark(0xE708);
constexpr QChar kGlyphPin(0xE718);
constexpr QChar kGlyphPinned(0xE77A);

QToolButton *createCaptionButton(QWidget *parent,
                                 const QString &objectName,
                                 QChar glyph,
                                 int width,
                                 int height,
                                 int pixelSize)
{
    auto *btn = new QToolButton(parent);
    btn->setObjectName(objectName);
    btn->setAutoRaise(true);
    btn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    btn->setFont(ExFontIcon::iconFont(pixelSize));
    btn->setText(QString(glyph));
    btn->setFixedSize(width, height);
    return btn;
}

void startNativeWindowMove(QWidget *win)
{
    if (!win)
        return;
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    if (QWindow *wh = win->windowHandle()) {
        if (wh->startSystemMove())
            return;
    }
#endif
#ifdef Q_OS_WIN
    ReleaseCapture();
    SendMessageW(reinterpret_cast<HWND>(win->winId()), WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);
#endif
}

} // namespace

TerminalTitleBar::TerminalTitleBar(QMainWindow *window, ExTabBar *tabBar, QWidget *parent)
    : QWidget(parent ? parent : static_cast<QWidget *>(window))
    , m_window(window)
    , m_tabBar(tabBar)
{
    setObjectName(QStringLiteral("terminal-title-bar"));
    const int barH = m_tabBar ? qRound(m_tabBar->barHeight()) : 40;
    setFixedHeight(barH);

    m_themeButton = createCaptionButton(this, QStringLiteral("win_caption_theme"),
                                        kGlyphThemeDark, 40, barH, 16);
    m_pinButton = createCaptionButton(this, QStringLiteral("win_caption_pin"),
                                      kGlyphPin, 40, barH, 16);
    m_pinButton->setCheckable(true);

    m_minButton = createCaptionButton(this, QStringLiteral("win_caption_minimize"),
                                      kGlyphMinimize, 46, barH, 11);
    m_maxButton = createCaptionButton(this, QStringLiteral("win_caption_maximize"),
                                      kGlyphMaximize, 46, barH, 11);
    m_maxButton->setCheckable(true);
    m_closeButton = createCaptionButton(this, QStringLiteral("win_caption_close"),
                                        kGlyphClose, 46, barH, 11);

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    if (m_tabBar) {
        m_tabBar->setParent(this);
        lay->addWidget(m_tabBar, 1);
        m_tabBar->show();
        m_tabBar->installEventFilter(this);
    }
    lay->addWidget(m_themeButton);
    lay->addWidget(m_pinButton);
    lay->addWidget(m_minButton);
    lay->addWidget(m_maxButton);
    lay->addWidget(m_closeButton);

    connect(m_minButton, &QToolButton::clicked, m_window, &QWidget::showMinimized);
    connect(m_maxButton, &QToolButton::clicked, m_window, [this]() {
        if (m_window->isMaximized())
            m_window->showNormal();
        else
            m_window->showMaximized();
    });
    connect(m_closeButton, &QToolButton::clicked, m_window, &QWidget::close);
    connect(m_pinButton, &QToolButton::toggled, this, [this]() { updatePinButton(); });

    if (m_tabBar) {
        connect(m_tabBar, &ExTabBar::captionDoubleClicked, m_window, [this]() {
            if (m_window->isMaximized())
                m_window->showNormal();
            else
                m_window->showMaximized();
        });
        connect(m_tabBar, &ExTabBar::themeChanged, this, [this](const ExTabTheme &) {
            syncAppearance();
        });
    }

    m_window->installEventFilter(this);
    m_window->setMenuWidget(this);

    setupWindowAgent();
    updateMaxButton();
    updatePinButton();
    syncAppearance();
}

TerminalTitleBar::~TerminalTitleBar()
{
    if (m_window)
        m_window->removeEventFilter(this);
}

void TerminalTitleBar::setupWindowAgent()
{
#ifdef TERMINALDEMO_ENABLE_FRAMELESS
    m_windowAgent = new QWK::WidgetWindowAgent(m_window);
    m_windowAgent->setup(m_window);
    m_windowAgent->setTitleBar(this);
#ifndef Q_OS_MAC
    if (m_tabBar)
        m_windowAgent->setHitTestVisible(m_tabBar, true);
    m_windowAgent->setHitTestVisible(m_themeButton, true);
    m_windowAgent->setHitTestVisible(m_pinButton, true);
    m_windowAgent->setSystemButton(QWK::WindowAgentBase::Minimize, m_minButton);
    m_windowAgent->setSystemButton(QWK::WindowAgentBase::Maximize, m_maxButton);
    m_windowAgent->setSystemButton(QWK::WindowAgentBase::Close, m_closeButton);
#endif
#endif
}

void TerminalTitleBar::syncAppearance()
{
    if (!m_tabBar)
        return;
    const bool isDark = !ExTabColorUtil::isLightColor(m_tabBar->effectiveBarBg());
    updateThemeButton(isDark);
    update();
}

void TerminalTitleBar::syncHeight()
{
    if (!m_tabBar)
        return;
    const int h = qRound(m_tabBar->barHeight());
    if (height() == h)
        return;
    setFixedHeight(h);
    m_themeButton->setFixedHeight(h);
    m_pinButton->setFixedHeight(h);
    m_minButton->setFixedHeight(h);
    m_maxButton->setFixedHeight(h);
    m_closeButton->setFixedHeight(h);
}

void TerminalTitleBar::updateMaxButton()
{
    const bool maximized = m_window && m_window->isMaximized();
    m_maxButton->setChecked(maximized);
    m_maxButton->setText(QString(maximized ? kGlyphRestore : kGlyphMaximize));
}

void TerminalTitleBar::updateThemeButton(bool dark)
{
    m_themeButton->setText(QString(dark ? kGlyphThemeLight : kGlyphThemeDark));
    m_themeButton->setToolTip(dark ? tr("切换到浅色主题") : tr("切换到深色主题"));
}

void TerminalTitleBar::updatePinButton()
{
    const bool pinned = m_pinButton->isChecked();
    m_pinButton->setText(QString(pinned ? kGlyphPinned : kGlyphPin));
    m_pinButton->setToolTip(pinned ? tr("取消置顶") : tr("置顶窗口"));
}

void TerminalTitleBar::paintEvent(QPaintEvent *)
{
    if (!m_tabBar)
        return;

    QPainter p(this);
    const QColor bg = m_tabBar->effectiveBarBg();
    if (bg.alpha() > 0)
        p.fillRect(rect(), bg);

    const QColor border = m_tabBar->theme().bottomBorderColor;
    if (border.alpha() > 0)
        p.fillRect(QRect(0, height() - 1, width(), 1), border);
}

bool TerminalTitleBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_window) {
        switch (event->type()) {
        case QEvent::WindowStateChange:
            updateMaxButton();
            break;
        case QEvent::ActivationChange:
            syncAppearance();
            break;
        default:
            break;
        }
    } else if (watched == m_tabBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(event);
            if (me->button() == Qt::LeftButton) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                const QPoint pos = me->position().toPoint();
#else
                const QPoint pos = me->pos();
#endif
                if (m_tabBar->hitTest(pos) == ExTabBar::HitArea::Caption) {
                    startNativeWindowMove(m_window);
                    return true;
                }
            }
        } else if (event->type() == QEvent::Resize) {
            syncHeight();
        }
    }
    return QWidget::eventFilter(watched, event);
}
