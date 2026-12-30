#include "terminalwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFont>
#include <QGuiApplication>

#ifdef HAS_FLUENTUI3_STYLE_LIB
#include "fluentui3style.h"
#endif

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QGuiApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QGuiApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
#endif

    QApplication app(argc, argv);

    const QString appDir = QCoreApplication::applicationDirPath();
    QApplication::addLibraryPath(appDir + QStringLiteral("/plugins"));
    QApplication::addLibraryPath(appDir + QStringLiteral("/../plugins"));
    QApplication::addLibraryPath(appDir + QStringLiteral("/styles"));

    app.setApplicationName(QStringLiteral("TerminalDemo"));
    app.setOrganizationName(QStringLiteral("Window11Style"));

    QFont font;
#if QT_VERSION >= QT_VERSION_CHECK(5, 13, 0)
    font.setFamilies({QStringLiteral("Segoe UI Variable Text"),
                      QStringLiteral("Segoe UI"),
                      QStringLiteral("Microsoft YaHei UI")});
#else
    font.setFamily(QStringLiteral("Segoe UI"));
#endif
    font.setPixelSize(12);
    font.setHintingPreference(QFont::PreferNoHinting);
    app.setFont(font);

    app.setProperty("secondLevelRoundingRadius", 3);
    app.setProperty("_q_scrollHint_center", false);
    app.setProperty("_q_themestyle", 0);
    app.setProperty("_q_colorscheme", 1);

#ifdef Q_OS_WIN
    app.setStyle(QStringLiteral("FluentUI3"));
#elif defined(HAS_FLUENTUI3_STYLE_LIB)
    app.setStyle(new FluentUI3Style);
#endif

    TerminalSharedContext ctx;
    auto *window = new TerminalWindow(&ctx);
    window->openProfileTab(TerminalProfile::PowerShell);
    window->openProfileTab(TerminalProfile::CommandPrompt);
    window->openProfileTab(TerminalProfile::Ubuntu);
    window->tabBar()->setCurrentIndex(0);
    window->show();

    return app.exec();
}
