#include "terminalwindow.h"
#include "terminaltitlebar.h"

#include <excombobox.h>
#include <exfonticon.h>

#ifdef HAS_FLUENTUI3_STYLE_LIB
#include "fluentui3style.h"
#endif

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QIconEngine>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

QAction *addMenuAction(QMenu *menu, const QIcon &icon, const QString &text,
                       QObject *ctx, std::function<void()> fn)
{
    QAction *act = icon.isNull() ? menu->addAction(text) : menu->addAction(icon, text);
    QObject::connect(act, &QAction::triggered, ctx, std::move(fn));
    return act;
}

void setWindowTopMost(QWidget *w, bool topMost)
{
    if (!w)
        return;
#ifdef Q_OS_WIN
    SetWindowPos(reinterpret_cast<HWND>(w->winId()),
                 topMost ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#else
    w->setWindowFlag(Qt::WindowStaysOnTopHint, topMost);
    w->show();
#endif
}

void applyGlobalFluentColorScheme(int scheme)
{
    qApp->setProperty("_q_colorscheme", scheme);
#ifdef Q_OS_WIN
    qApp->setStyle(QStringLiteral("FluentUI3"));
#elif defined(HAS_FLUENTUI3_STYLE_LIB)
    qApp->setStyle(new FluentUI3Style);
#endif
}

int colorSchemeForThemeOption(int option)
{
    switch (option) {
    case ThemeDark:
    case ThemeLegacyDark:
        return 1;
    case ThemeLight:
    case ThemeLegacyLight:
        return 0;
    default:
        return 2;
    }
}

void applyThemeOptionToView(ExTabView *view, int option)
{
    if (!view)
        return;
    switch (option) {
    case ThemeDark:
        view->setThemePreset(ExTabTheme::Preset::Dark);
        break;
    case ThemeLegacyDark:
        view->setThemePreset(ExTabTheme::Preset::LegacyDark);
        break;
    case ThemeLegacyLight:
        view->setThemePreset(ExTabTheme::Preset::LegacyLight);
        break;
    case ThemeLegacySystem:
        view->setThemePreset(ExTabTheme::Preset::LegacySystem);
        break;
    case ThemeLight:
        view->setThemePreset(ExTabTheme::Preset::Light);
        break;
    case ThemeSystem:
        view->setThemePreset(ExTabTheme::Preset::System);
        break;
    case ThemeWinUiSystem:
        view->setThemePreset(ExTabTheme::Preset::WinUiSystem);
        break;
    default:
        view->setThemePreset(ExTabTheme::Preset::Dark);
        break;
    }
}

QFont terminalMonoFont()
{
    const QStringList candidates = {
        QStringLiteral("Cascadia Mono"),
        QStringLiteral("Cascadia Code"),
        QStringLiteral("Consolas"),
        QStringLiteral("DejaVu Sans Mono")
    };
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    for (const QString &fam : candidates) {
        if (QFontDatabase::hasFamily(fam)) {
            QFont f(fam);
            f.setPixelSize(14);
            return f;
        }
    }
#else
    const QStringList families = QFontDatabase().families();
    for (const QString &fam : candidates) {
        if (families.contains(fam)) {
            QFont f(fam);
            f.setPixelSize(14);
            return f;
        }
    }
#endif
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPixelSize(14);
    return f;
}

class ShieldSlotWidget final : public QWidget {
public:
    explicit ShieldSlotWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setToolTip(tr("Administrator"));
        setFixedSize(34, 30);
    }

    void setIconColor(const QColor &color)
    {
        if (m_color == color)
            return;
        m_color = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.setFont(ExFontIcon::iconFont(16));
        p.setPen(m_color);
        p.drawText(rect().adjusted(4, 0, 0, 0), Qt::AlignCenter,
                   ExFontIcon::iconString(SegoeIcon::DefenderApp));
    }

private:
    QColor m_color{255, 255, 255, 165};
};

class ShellBadgeIconEngine final : public QIconEngine {
public:
    enum class Kind { PowerShell, Cmd, Ubuntu, GitBash, Settings };

    explicit ShellBadgeIconEngine(Kind kind)
        : m_kind(kind)
    {
    }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        if (!painter || rect.isEmpty())
            return;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::TextAntialiasing, true);

        const qreal s = qMin(rect.width(), rect.height()) / 16.0;
        const qreal ox = rect.left() + (rect.width() - 16.0 * s) * 0.5;
        const qreal oy = rect.top() + (rect.height() - 16.0 * s) * 0.5;
        painter->translate(ox, oy);
        painter->scale(s, s);

        if (mode == QIcon::Disabled)
            painter->setOpacity(0.42);

        if (m_kind == Kind::PowerShell) {
            QPainterPath shell;
            shell.moveTo(3.1, 2.0);
            shell.lineTo(13.8, 2.0);
            shell.quadTo(14.9, 2.0, 14.7, 3.1);
            shell.lineTo(13.5, 12.9);
            shell.quadTo(13.3, 14.0, 12.2, 14.0);
            shell.lineTo(2.2, 14.0);
            shell.quadTo(1.1, 14.0, 1.3, 12.9);
            shell.lineTo(2.5, 3.1);
            shell.quadTo(2.7, 2.0, 3.1, 2.0);
            shell.closeSubpath();

            QLinearGradient grad(2.0, 2.0, 14.0, 14.0);
            grad.setColorAt(0.0, QColor(0x3a, 0x62, 0x99));
            grad.setColorAt(1.0, QColor(0x1f, 0x3b, 0x66));
            painter->fillPath(shell, grad);
            painter->setPen(QPen(QColor(255, 255, 255, 38), 0.7));
            painter->drawPath(shell);

            painter->setPen(QPen(Qt::white, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawLine(QPointF(4.6, 5.1), QPointF(7.8, 7.8));
            painter->drawLine(QPointF(7.8, 7.8), QPointF(4.4, 10.6));
            painter->drawLine(QPointF(8.3, 10.8), QPointF(11.6, 10.8));
        } else if (m_kind == Kind::Cmd) {
            QPainterPath box;
            box.addRoundedRect(QRectF(1.0, 2.0, 14.0, 12.0), 2.0, 2.0);
            painter->fillPath(box, QColor(0x22, 0x22, 0x22));
            painter->fillRect(QRectF(1.0, 2.0, 14.0, 3.0), QColor(0xd8, 0xd8, 0xd8));
            painter->setPen(QPen(QColor(0x66, 0x66, 0x66), 0.8));
            painter->drawPath(box);

            painter->setPen(QPen(Qt::white, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawLine(QPointF(3.8, 7.2), QPointF(6.3, 9.2));
            painter->drawLine(QPointF(6.3, 9.2), QPointF(3.8, 11.2));
            painter->drawLine(QPointF(7.6, 11.2), QPointF(11.6, 11.2));
        } else if (m_kind == Kind::Ubuntu) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(0xe9, 0x54, 0x20));
            painter->drawEllipse(QRectF(1.0, 1.0, 14.0, 14.0));
            painter->setPen(QPen(Qt::white, 1.5));
            painter->setBrush(Qt::NoBrush);
            painter->drawEllipse(QRectF(4.3, 4.3, 7.4, 7.4));
            painter->setBrush(Qt::white);
            painter->setPen(Qt::NoPen);
            painter->drawEllipse(QPointF(11.5, 8.0), 1.35, 1.35);
            painter->drawEllipse(QPointF(6.2, 4.9), 1.35, 1.35);
            painter->drawEllipse(QPointF(6.2, 11.1), 1.35, 1.35);
        } else if (m_kind == Kind::GitBash) {
            QPainterPath diamond;
            diamond.moveTo(8.0, 1.2);
            diamond.lineTo(14.8, 8.0);
            diamond.lineTo(8.0, 14.8);
            diamond.lineTo(1.2, 8.0);
            diamond.closeSubpath();
            painter->fillPath(diamond, QColor(0xf0, 0x50, 0x33));
            painter->setPen(QPen(Qt::white, 1.3, Qt::SolidLine, Qt::RoundCap));
            painter->drawLine(QPointF(6.2, 4.8), QPointF(9.8, 8.4));
            painter->drawLine(QPointF(8.0, 6.6), QPointF(8.0, 11.2));
            painter->setPen(Qt::NoPen);
            painter->setBrush(Qt::white);
            painter->drawEllipse(QPointF(8.0, 11.2), 1.25, 1.25);
            painter->drawEllipse(QPointF(10.0, 8.6), 1.25, 1.25);
            painter->drawEllipse(QPointF(8.0, 6.4), 1.25, 1.25);
        } else {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(0x00, 0x78, 0xd4));
            painter->drawRoundedRect(QRectF(1.0, 1.0, 14.0, 14.0), 3.2, 3.2);
            painter->setFont(ExFontIcon::iconFont(10));
            painter->setPen(Qt::white);
            painter->drawText(QRectF(1.0, 1.0, 14.0, 14.0), Qt::AlignCenter,
                              ExFontIcon::iconString(SegoeIcon::Settings));
        }

        painter->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        const qreal dpr = (scale > 0.0) ? scale : 1.0;
        const QSize phys(qMax(1, qRound(size.width() * dpr)),
                         qMax(1, qRound(size.height() * dpr)));
        QPixmap pm(phys);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }
#endif

    QIconEngine *clone() const override
    {
        return new ShellBadgeIconEngine(m_kind);
    }

private:
    Kind m_kind;
};

// 交互式模拟终端会话页
class TerminalSessionWidget final : public QWidget {
    Q_OBJECT

public:
    TerminalSessionWidget(TerminalProfile profile, int sessionId, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_profile(profile)
        , m_sessionId(sessionId)
    {
        setAttribute(Qt::WA_OpaquePaintEvent, true);

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(14, 12, 14, 10);
        layout->setSpacing(6);

        m_output = new QPlainTextEdit(this);
        m_output->setReadOnly(true);
        m_output->setFrameShape(QFrame::NoFrame);
        m_output->setFont(terminalMonoFont());
        m_output->setUndoRedoEnabled(false);
        m_output->viewport()->setAutoFillBackground(false);
        m_output->setAutoFillBackground(false);
        layout->addWidget(m_output, 1);

        auto *inputRow = new QHBoxLayout;
        inputRow->setContentsMargins(0, 0, 0, 0);
        inputRow->setSpacing(6);

        m_promptLabel = new QLabel(promptText(), this);
        m_promptLabel->setFont(terminalMonoFont());

        m_input = new QLineEdit(this);
        m_input->setFont(terminalMonoFont());
        m_input->setFrame(false);
        m_input->setPlaceholderText(tr("输入 help / neofetch / ls / cls / exit ..."));
        m_input->setAttribute(Qt::WA_StyledBackground, false);
        m_input->setAutoFillBackground(false);

        inputRow->addWidget(m_promptLabel);
        inputRow->addWidget(m_input, 1);
        layout->addLayout(inputRow);

        connect(m_input, &QLineEdit::returnPressed, this, &TerminalSessionWidget::executeInput);
        printBanner();
    }

    TerminalProfile profile() const { return m_profile; }

    void setTheme(const ExTabTheme &theme)
    {
        m_bg = theme.tabActiveBg;
        m_fg = theme.textActive;

        QPalette p = m_output->palette();
        p.setColor(QPalette::Base, m_bg);
        p.setColor(QPalette::Text, m_fg);
        m_output->setPalette(p);

        QPalette ip = m_input->palette();
        ip.setColor(QPalette::Base, m_bg);
        ip.setColor(QPalette::Text, m_fg);
        ip.setColor(QPalette::PlaceholderText, QColor(m_fg.red(), m_fg.green(), m_fg.blue(), 110));
        m_input->setPalette(ip);

        QPalette pp = m_promptLabel->palette();
        const bool isDark = !ExTabColorUtil::isLightColor(m_bg);
        pp.setColor(QPalette::WindowText, isDark ? QColor(0x6c, 0xc6, 0x44) : QColor(0x10, 0x7c, 0x10));
        m_promptLabel->setPalette(pp);

        update();
    }

    void focusInput()
    {
        m_input->setFocus();
    }

Q_SIGNALS:
    void exitRequested();

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), m_bg);
    }

private:
    QString promptText() const
    {
        switch (m_profile) {
        case TerminalProfile::PowerShell:
            return QStringLiteral("PS C:\\Users\\Developer>");
        case TerminalProfile::CommandPrompt:
            return QStringLiteral("C:\\Users\\Developer>");
        case TerminalProfile::Ubuntu:
            return QStringLiteral("dev@ubuntu:~$");
        case TerminalProfile::GitBash:
            return QStringLiteral("dev@WIN11 MINGW64 ~/workspace (main)$");
        }
        return QStringLiteral(">");
    }

    void printBanner()
    {
        switch (m_profile) {
        case TerminalProfile::PowerShell:
            m_output->appendPlainText(QStringLiteral("PowerShell 7.5.5  (Session #%1)").arg(m_sessionId));
            m_output->appendPlainText(QStringLiteral("ExTabView + TerminalTitleBar 演示 — 支持拖拽排序、拖出独立成窗与跨窗合并。"));
            break;
        case TerminalProfile::CommandPrompt:
            m_output->appendPlainText(QStringLiteral("Microsoft Windows [Version 10.0.26100]  (Session #%1)").arg(m_sessionId));
            m_output->appendPlainText(QStringLiteral("(c) Microsoft Corporation. All rights reserved."));
            break;
        case TerminalProfile::Ubuntu:
            m_output->appendPlainText(QStringLiteral("Welcome to Ubuntu 24.04.2 LTS (WSL2)  (Session #%1)").arg(m_sessionId));
            m_output->appendPlainText(QStringLiteral(" * Type 'help' to see demo commands, or drag this tab out to a new window."));
            break;
        case TerminalProfile::GitBash:
            m_output->appendPlainText(QStringLiteral("Git Bash (mintty / MINGW64)  (Session #%1)").arg(m_sessionId));
            m_output->appendPlainText(QStringLiteral("On branch main — working tree clean."));
            break;
        }
        m_output->appendPlainText(QString());
    }

    void executeInput()
    {
        const QString cmd = m_input->text().trimmed();
        m_input->clear();
        m_output->appendPlainText(QStringLiteral("%1 %2").arg(promptText(), cmd));
        if (cmd.isEmpty())
            return;

        const QString lower = cmd.toLower();
        if (lower == QStringLiteral("help")) {
            m_output->appendPlainText(QStringLiteral("可用命令：help | neofetch | ls | dir | ver | date | cls | clear | exit"));
        } else if (lower == QStringLiteral("cls") || lower == QStringLiteral("clear")) {
            m_output->clear();
        } else if (lower == QStringLiteral("ver")) {
            m_output->appendPlainText(QStringLiteral("TerminalDemo (ExWidgets::ExTabView + TerminalTitleBar)"));
        } else if (lower == QStringLiteral("date")) {
            m_output->appendPlainText(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
        } else if (lower == QStringLiteral("ls") || lower == QStringLiteral("dir")) {
            m_output->appendPlainText(QStringLiteral("ExWidgets/   FluentUI3Style/   frameless/   Examples/   CMakeLists.txt"));
        } else if (lower == QStringLiteral("neofetch")) {
            m_output->appendPlainText(QStringLiteral("  Window11Style TerminalDemo"));
            m_output->appendPlainText(QStringLiteral("  --------------------------"));
            m_output->appendPlainText(QStringLiteral("  Chrome   : TerminalTitleBar (QWindowKit)"));
            m_output->appendPlainText(QStringLiteral("  TabView  : ExWidgets::ExTabView (takeTabBar + QDrag)"));
            m_output->appendPlainText(QStringLiteral("  Qt       : %1").arg(QLatin1String(qVersion())));
        } else if (lower == QStringLiteral("exit")) {
            Q_EMIT exitRequested();
        } else {
            m_output->appendPlainText(QStringLiteral("'%1' 不是内置演示命令，输入 'help' 查看支持列表。").arg(cmd));
        }
    }

    TerminalProfile m_profile;
    int m_sessionId = 0;
    QPlainTextEdit *m_output = nullptr;
    QLabel *m_promptLabel = nullptr;
    QLineEdit *m_input = nullptr;
    QColor m_bg{0x0c, 0x0c, 0x0c};
    QColor m_fg{Qt::white};
};

// 内置设置页：调整主题、模式与 ExTabView 几何参数
class TerminalSettingsPage final : public QFrame {
public:
    explicit TerminalSettingsPage(TerminalWindow *owner, QWidget *parent = nullptr)
        : QFrame(parent)
        , m_owner(owner)
    {
        setFrameShape(QFrame::NoFrame);
        setAutoFillBackground(true);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);

        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setAutoFillBackground(false);
        scroll->viewport()->setAutoFillBackground(false);
        scroll->viewport()->setAttribute(Qt::WA_StyledBackground, false);
        root->addWidget(scroll);

        auto *content = new QWidget(scroll);
        content->setAutoFillBackground(false);
        content->setAttribute(Qt::WA_StyledBackground, false);

        auto *lay = new QVBoxLayout(content);
        lay->setContentsMargins(28, 24, 28, 24);
        lay->setSpacing(16);

        auto *title = new QLabel(tr("外观与标签栏设置"), content);
        QFont tf = title->font();
        tf.setPointSize(16);
        tf.setBold(true);
        title->setFont(tf);
        lay->addWidget(title);

        auto *card = new QWidget(content);
        card->setProperty("isCard", true);
        card->setAttribute(Qt::WA_StyledBackground, true);
        auto *form = new QFormLayout(card);
        form->setContentsMargins(18, 16, 18, 16);
        form->setHorizontalSpacing(20);
        form->setVerticalSpacing(12);

        m_themeCombo = new ExComboBox(card);
        m_themeCombo->addItems({
            tr("深色"),
            tr("深色(旧版)"),
            tr("浅色(旧版)"),
            tr("使用 Windows 主题(旧版)"),
            tr("浅色"),
            tr("使用 Windows 主题"),
            tr("WinUI 3 (跟随系统)")
        });
        form->addRow(tr("应用程序主题"), m_themeCombo);

        auto *widthCombo = new ExComboBox(card);
        widthCombo->addItems({tr("Equal (等宽)"), tr("SizeToContent (自适应)"), tr("Compact (紧凑)")});
        widthCombo->setCurrentIndex(static_cast<int>(owner->tabView()->tabWidthMode()));
        form->addRow(tr("标签宽度模式"), widthCombo);

        auto *closeCombo = new ExComboBox(card);
        closeCombo->addItems({tr("Auto (常驻显示)"), tr("OnPointerOver (悬停显示)")});
        closeCombo->setCurrentIndex(static_cast<int>(owner->tabView()->closeButtonOverlayMode()));
        form->addRow(tr("关闭按钮策略"), closeCombo);

        auto *shieldCheck = new QCheckBox(tr("显示前置提权盾牌槽位 (TabStripHeader)"), card);
        shieldCheck->setChecked(owner->tabView()->tabStripHeader() && !owner->tabView()->tabStripHeader()->isHidden());
        form->addRow(QString(), shieldCheck);

        auto *tearOutCheck = new QCheckBox(tr("允许拖出独立成窗与跨窗合并"), card);
        tearOutCheck->setChecked(owner->tabView()->canTearOutTabs());
        form->addRow(QString(), tearOutCheck);

        auto makeSpin = [card](int lo, int hi, int val) {
            auto *sp = new QSpinBox(card);
            sp->setRange(lo, hi);
            sp->setValue(val);
            sp->setSuffix(QStringLiteral(" px"));
            sp->setMinimumWidth(110);
            return sp;
        };
        auto *minWSpin = makeSpin(48, 400, qRound(owner->tabView()->tabMinWidth()));
        auto *maxWSpin = makeSpin(80, 500, qRound(owner->tabView()->tabMaxWidth()));
        auto *trackPadSpin = makeSpin(0, 24, qRound(owner->tabView()->trackPadding()));
        form->addRow(tr("标签最小宽度"), minWSpin);
        form->addRow(tr("标签最大宽度"), maxWSpin);
        form->addRow(tr("轨道首尾留白"), trackPadSpin);

        lay->addWidget(card);
        lay->addStretch(1);
        scroll->setWidget(content);

        connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int option) {
                    if (m_owner)
                        m_owner->applyThemeOption(option, true);
                });
        connect(widthCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int idx) {
                    if (m_owner)
                        m_owner->tabView()->setTabWidthMode(static_cast<ExTabBar::TabWidthMode>(idx));
                });
        connect(closeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int idx) {
                    if (m_owner)
                        m_owner->tabView()->setCloseButtonOverlayMode(static_cast<ExTabBar::CloseButtonOverlayMode>(idx));
                });
        connect(shieldCheck, &QCheckBox::toggled, this, [this](bool on) {
            if (m_owner) {
                if (QWidget *h = m_owner->tabView()->tabStripHeader())
                    h->setVisible(on);
            }
        });
        connect(tearOutCheck, &QCheckBox::toggled, this, [this](bool on) {
            if (m_owner)
                m_owner->tabView()->setCanTearOutTabs(on);
        });
        connect(minWSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, maxWSpin](int v) {
            if (v > maxWSpin->value())
                maxWSpin->setValue(v);
            if (m_owner)
                m_owner->tabView()->setTabMinWidth(v);
        });
        connect(maxWSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, minWSpin](int v) {
            if (v < minWSpin->value())
                minWSpin->setValue(v);
            if (m_owner)
                m_owner->tabView()->setTabMaxWidth(v);
        });
        connect(trackPadSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [this](int v) {
                    if (m_owner)
                        m_owner->tabView()->setTrackPadding(v);
                });
    }

    void setOwner(TerminalWindow *owner)
    {
        m_owner = owner;
    }

    void syncThemeIndex(int option)
    {
        const QSignalBlocker blocker(m_themeCombo);
        m_themeCombo->setCurrentIndex(option);
    }

private:
    QPointer<TerminalWindow> m_owner;
    ExComboBox *m_themeCombo = nullptr;
};

QIcon makeShellIcon(ShellBadgeIconEngine::Kind kind)
{
    return QIcon(new ShellBadgeIconEngine(kind));
}

} // namespace

TerminalWindow::TerminalWindow(TerminalSharedContext *ctx,
                               const TerminalWindow *templateWin,
                               QWidget *parent)
    : QMainWindow(parent)
    , m_ctx(ctx)
{
    setAttribute(Qt::WA_DeleteOnClose, true);
#ifdef TERMINALDEMO_ENABLE_FRAMELESS
    setAttribute(Qt::WA_DontCreateNativeAncestors);
#endif

    if (m_ctx->psIcon.isNull()) {
        m_ctx->psIcon = makeShellIcon(ShellBadgeIconEngine::Kind::PowerShell);
        m_ctx->cmdIcon = makeShellIcon(ShellBadgeIconEngine::Kind::Cmd);
        m_ctx->ubuntuIcon = makeShellIcon(ShellBadgeIconEngine::Kind::Ubuntu);
        m_ctx->gitIcon = makeShellIcon(ShellBadgeIconEngine::Kind::GitBash);
        m_ctx->settingsIcon = makeShellIcon(ShellBadgeIconEngine::Kind::Settings);
    }

    const int winNo = ++m_ctx->windowSeq;
    setWindowTitle(winNo == 1 ? tr("Windows Terminal Demo")
                              : tr("Windows Terminal Demo #%1").arg(winNo));
    setWindowIcon(m_ctx->psIcon);
    resize(1020, 620);
    setMinimumSize(580, 360);

    m_tabView = new ExTabView(this);
    m_tabView->setCanTearOutTabs(true);
    m_tabView->setAddButtonMode(ExTabBar::AddButtonMode::Split);
    setCentralWidget(m_tabView);

    m_shieldHeader = new ShieldSlotWidget();
    m_tabView->setTabStripHeader(m_shieldHeader);

    if (templateWin) {
        const ExTabView *src = templateWin->tabView();
        m_themeOption = templateWin->m_themeOption;
        m_tabView->setTabWidthMode(src->tabWidthMode());
        m_tabView->setCloseButtonOverlayMode(src->closeButtonOverlayMode());
        m_tabView->setAddButtonMode(src->addButtonMode());
        m_tabView->setTabMinWidth(src->tabMinWidth());
        m_tabView->setTabMaxWidth(src->tabMaxWidth());
        m_tabView->setTrackPadding(src->trackPadding());
        m_tabView->setCanTearOutTabs(src->canTearOutTabs());
        m_shieldHeader->setVisible(!templateWin->m_shieldHeader->isHidden());
    } else {
        m_themeOption = m_ctx->themeOption;
    }

#ifdef TERMINALDEMO_ENABLE_FRAMELESS
    // 把 ExTabView 内部的 ExTabBar 移交给专用无边框标题栏，保留 ExTabView 自动页面管理与跨窗迁移
    m_titleBar = new TerminalTitleBar(this, m_tabView->takeTabBar());
    connect(m_titleBar->themeButton(), &QToolButton::clicked, this, [this]() {
        const bool isDark = !ExTabColorUtil::isLightColor(m_tabView->tabBar()->effectiveBarBg());
        applyThemeOption(isDark ? ThemeLight : ThemeDark, true);
    });
    connect(m_titleBar->pinButton(), &QToolButton::toggled, this, [this](bool pinned) {
        setWindowTopMost(this, pinned);
    });
#endif

    setupConnections();
    applyThemeOptionToView(m_tabView, m_themeOption);
    syncThemeToPages();
}

void TerminalWindow::setupConnections()
{
    connect(m_tabView, &ExTabView::tabCloseRequested, m_tabView, &ExTabView::removeTab);
    connect(m_tabView, &ExTabView::lastTabClosed, this, &QWidget::close);

    connect(m_tabView, &ExTabView::currentChanged, this, [this](int) {
        if (auto *session = dynamic_cast<TerminalSessionWidget *>(m_tabView->currentWidget()))
            session->focusInput();
    });

    connect(m_tabView, &ExTabView::newTabRequested, this, [this]() {
        openProfileTab(TerminalProfile::PowerShell);
    });

    connect(m_tabView, &ExTabView::dropdownRequested, this, &TerminalWindow::showProfileDropdown);
    connect(m_tabView, &ExTabView::tabContextMenuRequested, this, &TerminalWindow::showTabContextMenu);

    connect(m_tabView, &ExTabView::themeChanged, this, [this](const ExTabTheme &) {
        syncThemeToPages();
    });

    connect(m_tabView, &ExTabView::tearOutWindowRequested, this,
            [this](ExTabViewTearOutWindowRequest *req) {
                auto *newWin = new TerminalWindow(m_ctx, this);
                req->targetTabView = newWin->tabView();
            });

    connect(m_tabView, &ExTabView::tabTornOut, this,
            [this](QWidget *page, ExTabView *targetView, int) {
                if (page == m_settingsPage)
                    m_settingsPage.clear();
                if (auto *targetWin = targetView ? qobject_cast<TerminalWindow *>(targetView->window()) : nullptr)
                    targetWin->bindPage(page);
            });

    connect(m_tabView, &ExTabView::externalTabDropped, this,
            [this](QWidget *page, ExTabView *sourceView, int) {
                if (auto *srcWin = sourceView ? qobject_cast<TerminalWindow *>(sourceView->window()) : nullptr) {
                    if (srcWin->m_settingsPage == page)
                        srcWin->m_settingsPage.clear();
                }
                bindPage(page);
            });
}

void TerminalWindow::openProfileTab(TerminalProfile profile, int insertAt)
{
    ExTabItem item;
    switch (profile) {
    case TerminalProfile::PowerShell:
        item.title = QStringLiteral("Administrator: PowerShell");
        item.icon = m_ctx->psIcon;
        break;
    case TerminalProfile::CommandPrompt:
        item.title = QStringLiteral("Command Prompt");
        item.icon = m_ctx->cmdIcon;
        break;
    case TerminalProfile::Ubuntu:
        item.title = QStringLiteral("Ubuntu");
        item.icon = m_ctx->ubuntuIcon;
        break;
    case TerminalProfile::GitBash:
        item.title = QStringLiteral("Git Bash");
        item.icon = m_ctx->gitIcon;
        break;
    }

    QWidget *page = createSessionPage(profile);
    const int idx = (insertAt < 0) ? m_tabView->count() : insertAt;
    m_tabView->insertTab(idx, page, item);
}

void TerminalWindow::openSettingsTab()
{
    if (m_settingsPage) {
        const int idx = m_tabView->indexOf(m_settingsPage);
        if (idx >= 0) {
            m_tabView->setCurrentIndex(idx);
            return;
        }
    }

    QWidget *page = createSettingsPage();
    m_settingsPage = page;

    ExTabItem item;
    item.title = tr("设置");
    item.icon = m_ctx->settingsIcon;
    m_tabView->addTab(page, item);
}

void TerminalWindow::applyThemeOption(int option, bool syncGlobalScheme)
{
    m_themeOption = option;
    m_ctx->themeOption = option;
    if (syncGlobalScheme)
        applyGlobalFluentColorScheme(colorSchemeForThemeOption(option));
    applyThemeOptionToView(m_tabView, option);
    syncThemeToPages();

    if (auto *settings = dynamic_cast<TerminalSettingsPage *>(m_settingsPage.data()))
        settings->syncThemeIndex(option);
}

QWidget *TerminalWindow::createSessionPage(TerminalProfile profile)
{
    auto *page = new TerminalSessionWidget(profile, ++m_ctx->sessionSeq);
    bindPage(page);
    return page;
}

QWidget *TerminalWindow::createSettingsPage()
{
    auto *page = new TerminalSettingsPage(this);
    page->syncThemeIndex(m_themeOption);
    return page;
}

void TerminalWindow::bindPage(QWidget *page)
{
    if (!page)
        return;
    if (auto *session = dynamic_cast<TerminalSessionWidget *>(page)) {
        disconnect(session, &TerminalSessionWidget::exitRequested, nullptr, nullptr);
        connect(session, &TerminalSessionWidget::exitRequested, this, [this, session]() {
            const int idx = m_tabView->indexOf(session);
            if (idx >= 0)
                m_tabView->removeTab(idx);
        });
        session->setTheme(m_tabView->theme());
    } else if (auto *settings = dynamic_cast<TerminalSettingsPage *>(page)) {
        settings->setOwner(this);
        settings->syncThemeIndex(m_themeOption);
        m_settingsPage = page;
    }
}

void TerminalWindow::syncThemeToPages()
{
    const ExTabTheme &t = m_tabView->theme();
    const bool isDark = !ExTabColorUtil::isLightColor(m_tabView->tabBar()->effectiveBarBg());

    if (auto *shield = dynamic_cast<ShieldSlotWidget *>(m_shieldHeader))
        shield->setIconColor(isDark ? QColor(255, 255, 255, 165) : QColor(0, 0, 0, 155));

    if (m_titleBar)
        m_titleBar->syncAppearance();

    for (int i = 0; i < m_tabView->count(); ++i) {
        if (auto *session = dynamic_cast<TerminalSessionWidget *>(m_tabView->widget(i)))
            session->setTheme(t);
    }
}

void TerminalWindow::showProfileDropdown(const QPoint &globalAnchorPos)
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    m_tabView->setDropdownHighlighted(true);
    connect(menu, &QMenu::aboutToHide, m_tabView, [tv = m_tabView]() {
        tv->setDropdownHighlighted(false);
    });

    addMenuAction(menu, m_ctx->psIcon, QStringLiteral("PowerShell"), this, [this]() {
        openProfileTab(TerminalProfile::PowerShell);
    });
    addMenuAction(menu, m_ctx->cmdIcon, QStringLiteral("Command Prompt"), this, [this]() {
        openProfileTab(TerminalProfile::CommandPrompt);
    });
    addMenuAction(menu, m_ctx->ubuntuIcon, QStringLiteral("Ubuntu"), this, [this]() {
        openProfileTab(TerminalProfile::Ubuntu);
    });
    addMenuAction(menu, m_ctx->gitIcon, QStringLiteral("Git Bash"), this, [this]() {
        openProfileTab(TerminalProfile::GitBash);
    });
    menu->addSeparator();
    addMenuAction(menu, m_ctx->settingsIcon, tr("设置"), this, [this]() {
        openSettingsTab();
    });
    menu->popup(globalAnchorPos);
}

void TerminalWindow::showTabContextMenu(int index, const QPoint &globalPos)
{
    if (index < 0 || index >= m_tabView->count())
        return;

    QWidget *anchorPage = m_tabView->widget(index);
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    if (auto *session = dynamic_cast<TerminalSessionWidget *>(anchorPage)) {
        const TerminalProfile profile = session->profile();
        addMenuAction(menu, QIcon(), tr("复制标签页"), this, [this, anchorPage, profile]() {
            const int cur = m_tabView->indexOf(anchorPage);
            if (cur >= 0)
                openProfileTab(profile, cur + 1);
        });
    }

    QAction *actMoveNew = addMenuAction(menu, QIcon(), tr("移至新窗口"), this, [this, anchorPage]() {
        const int cur = m_tabView->indexOf(anchorPage);
        if (cur < 0 || m_tabView->count() <= 1)
            return;
        ExTabItem item;
        QWidget *page = m_tabView->takeTab(cur, &item);
        if (!page)
            return;
        if (page == m_settingsPage)
            m_settingsPage.clear();
        auto *newWin = new TerminalWindow(m_ctx, this);
        newWin->resize(isMaximized() ? normalGeometry().size() : size());
        newWin->move(pos() + QPoint(36, 36));
        newWin->tabView()->addTab(page, item);
        newWin->bindPage(page);
        newWin->show();
    });
    actMoveNew->setEnabled(m_tabView->count() > 1);

    auto *colorMenu = menu->addMenu(tr("标签颜色"));
    const QList<QPair<QString, QColor>> palette = {
        {tr("默认（清除）"), QColor()},
        {tr("海洋蓝"), QColor(0x00, 0x67, 0xc0)},
        {tr("翡翠绿"), QColor(0x10, 0x7c, 0x10)},
        {tr("珊瑚红"), QColor(0xc4, 0x2b, 0x1c)},
        {tr("琥珀黄"), QColor(0xe3, 0xa2, 0x1a)},
        {tr("紫罗兰"), QColor(0x6b, 0x3f, 0xa0)}
    };
    for (const auto &entry : palette) {
        addMenuAction(colorMenu, QIcon(), entry.first, this, [this, anchorPage, c = entry.second]() {
            const int cur = m_tabView->indexOf(anchorPage);
            if (cur >= 0)
                m_tabView->setTabColor(cur, c);
        });
    }

    const bool closable = m_tabView->isTabClosable(index);
    addMenuAction(menu, QIcon(), closable ? tr("锁定（禁止关闭）") : tr("解锁（允许关闭）"), this,
                  [this, anchorPage, closable]() {
                      const int cur = m_tabView->indexOf(anchorPage);
                      if (cur >= 0)
                          m_tabView->setTabClosable(cur, !closable);
                  });

    menu->addSeparator();
    QAction *actClose = addMenuAction(menu, QIcon(), tr("关闭"), this, [this, anchorPage]() {
        const int cur = m_tabView->indexOf(anchorPage);
        if (cur >= 0 && m_tabView->isTabClosable(cur))
            m_tabView->removeTab(cur);
    });
    actClose->setEnabled(m_tabView->tabsClosable() && closable);

    QAction *actOthers = addMenuAction(menu, QIcon(), tr("关闭其他标签页"), this, [this, anchorPage]() {
        for (int i = m_tabView->count() - 1; i >= 0; --i) {
            if (m_tabView->widget(i) != anchorPage && m_tabView->isTabClosable(i))
                m_tabView->removeTab(i);
        }
    });
    actOthers->setEnabled(m_tabView->tabsClosable() && m_tabView->count() > 1);

    QAction *actRight = addMenuAction(menu, QIcon(), tr("关闭右侧标签页"), this, [this, anchorPage]() {
        const int cur = m_tabView->indexOf(anchorPage);
        if (cur < 0)
            return;
        for (int i = m_tabView->count() - 1; i > cur; --i) {
            if (m_tabView->isTabClosable(i))
                m_tabView->removeTab(i);
        }
    });
    actRight->setEnabled(m_tabView->tabsClosable() && index < m_tabView->count() - 1);

    menu->popup(globalPos);
}

#include "terminalwindow.moc"
