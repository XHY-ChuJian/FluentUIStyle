#pragma once

#include <extabview.h>

#include <QIcon>
#include <QMainWindow>
#include <QPointer>

class TerminalTitleBar;

enum class TerminalProfile {
    PowerShell,
    CommandPrompt,
    Ubuntu,
    GitBash
};

enum TerminalThemeOption {
    ThemeDark = 0,
    ThemeLegacyDark = 1,
    ThemeLegacyLight = 2,
    ThemeLegacySystem = 3,
    ThemeLight = 4,
    ThemeSystem = 5,
    ThemeWinUiSystem = 6
};

struct TerminalSharedContext {
    QIcon psIcon;
    QIcon cmdIcon;
    QIcon ubuntuIcon;
    QIcon gitIcon;
    QIcon settingsIcon;
    int sessionSeq = 0;
    int windowSeq = 0;
    int themeOption = ThemeDark;
};

class TerminalWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit TerminalWindow(TerminalSharedContext *ctx,
                            const TerminalWindow *templateWin = nullptr,
                            QWidget *parent = nullptr);
    ~TerminalWindow() override = default;

    ExTabView *tabView() const { return m_tabView; }
    ExTabBar *tabBar() const { return m_tabView->tabBar(); }

    void openProfileTab(TerminalProfile profile, int insertAt = -1);
    void openSettingsTab();
    void applyThemeOption(int option, bool syncGlobalScheme = true);

private:
    void setupConnections();
    QWidget *createSessionPage(TerminalProfile profile);
    QWidget *createSettingsPage();
    void bindPage(QWidget *page);
    void syncThemeToPages();
    void showProfileDropdown(const QPoint &globalAnchorPos);
    void showTabContextMenu(int index, const QPoint &globalPos);

    TerminalSharedContext *m_ctx = nullptr;
    ExTabView *m_tabView = nullptr;
    TerminalTitleBar *m_titleBar = nullptr;
    QWidget *m_shieldHeader = nullptr;
    QPointer<QWidget> m_settingsPage;
    int m_themeOption = ThemeDark;
};
