#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFont>
#include <QVariant>

#if defined( Q_OS_WIN )
#    include <windows.h>
#endif

#ifdef HAS_FLUENTUI3_STYLE_LIB
#    include "fluentui3style.h"
#endif

#include "demowindow.h"

int main( int argc, char* argv[] )
{
#if ( QT_VERSION < QT_VERSION_CHECK( 6, 0, 0 ) )
    QGuiApplication::setAttribute( Qt::AA_EnableHighDpiScaling );
    QGuiApplication::setAttribute( Qt::AA_UseHighDpiPixmaps );
#    if QT_VERSION >= QT_VERSION_CHECK( 5, 14, 0 )
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy( Qt::HighDpiScaleFactorRoundingPolicy::PassThrough );
#    endif
#endif

    QApplication app( argc, argv );

    const QString appDir = QCoreApplication::applicationDirPath();
#if defined( Q_OS_WIN )
    SetDllDirectoryW( reinterpret_cast<LPCWSTR>( QDir::toNativeSeparators( appDir ).utf16() ) );
#endif
    QApplication::addLibraryPath( appDir + QStringLiteral( "/plugins" ) );
    QApplication::addLibraryPath( appDir + QStringLiteral( "/styles" ) );

    bool dark  = false;
    bool vista = false;
    QColor accentColor;
    for ( int i = 1; i < argc; ++i )
    {
        const QString arg = QString::fromLocal8Bit( argv[ i ] );
        if ( arg == QStringLiteral( "--dark" ) )
        {
            dark = true;
        }
        else if ( arg == QStringLiteral( "--vista" ) )
        {
            vista = true;
        }
        else if ( arg == QStringLiteral( "--accent" ) && i + 1 < argc )
        {
            const QColor parsed( QString::fromLocal8Bit( argv[ ++i ] ) );
            if ( parsed.isValid() )
            {
                accentColor = parsed;
            }
        }
        else if ( arg.startsWith( QStringLiteral( "--accent=" ) ) )
        {
            const QColor parsed( arg.mid( QStringLiteral( "--accent=" ).length() ) );
            if ( parsed.isValid() )
            {
                accentColor = parsed;
            }
        }
    }

    app.setProperty( "secondLevelRoundingRadius", 3 );
    app.setProperty( "_q_scrollHint_center", false );
    app.setProperty( "_q_themestyle", 0 );
    // 0 = light, 1 = dark. Set before setStyle, or the style follows the system theme.
    app.setProperty( "_q_colorscheme", dark ? 1 : 0 );
    // 在 setStyle 之前预设全局强调色（如有命令行指定）
    if ( accentColor.isValid() )
    {
        app.setProperty( "_q_accent_color", QVariant( accentColor ) );
    }

    const QString styleLine = vista ? QStringLiteral( "app.setStyle(\"windowsvista\");" )
                                     : QStringLiteral( "app.setStyle(\"FluentUI3\");" );
    if ( vista )
    {
        app.setStyle( QStringLiteral( "windowsvista" ) );
    }
    else
    {
#ifdef Q_OS_WIN
        app.setStyle( QStringLiteral( "FluentUI3" ) );
#elif defined( HAS_FLUENTUI3_STYLE_LIB )
        app.setStyle( new FluentUI3Style );
#endif
    }

    QFont font = app.font();
    font.setPixelSize( 13 );
    font.setFamily( QStringLiteral( "微软雅黑" ) );
    font.setHintingPreference( QFont::PreferNoHinting );
    app.setFont( font );

    DemoWindow window( styleLine );
    window.show();
    return app.exec();
}
