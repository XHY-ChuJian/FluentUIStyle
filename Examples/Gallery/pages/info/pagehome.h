#pragma once

#include <QColor>
#include <QFrame>
#include <QList>
#include <QString>
#include <QUrl>

class QEvent;
class QHideEvent;
class QPaintEvent;
class QResizeEvent;
class QScrollArea;
class QShowEvent;
class SystemResourceProvider;
struct SystemResourceSnapshot;

/**
 * @brief FluentUI3 Gallery 专属融合首页
 *
 * - 顶部：全气势 3D 丝绸波浪 Hero 区（大标题 + 2 张官方图标快捷大卡 + 1 张「一行接入」代码大卡）
 * - 中部：双栏实时互动 Bento 区（左：外观快切与原生控件联动预览；右：本机实时系统遥测波形）
 * - 底部：1 排 4 张官方 3D 彩色图标精选模块卡片（全原生 isCard）
 */
class PageHome : public QFrame
{
    Q_OBJECT

public:
    /// 底部精选模块卡片项
    struct FeaturedCardItem
    {
        QString title;
        QString description;
        QString iconPath;
        int pageIndex{ -1 };
    };

    /// 首页目标页与外链配置
    struct PageLinks
    {
        QUrl githubUrl;
        QUrl guideUrl;
        int changelogPageIndex{ -1 };
        int settingsPageIndex{ -1 };
        int systemResourcesPageIndex{ -1 };
    };

    explicit PageHome( QWidget* parent = nullptr );
    ~PageHome() override;

    /// 配置首页快捷跳转页与外链
    void setPageLinks( const PageLinks& links );

    /// 设置底部精选模块卡片（推荐 4 张）
    void setFeaturedCards( const QList<FeaturedCardItem>& items );

    /// 主动同步外观状态到实时快切台
    void syncAppearanceState( bool dark, int bgMode, const QColor& accentColor );

signals:
    /// 请求主窗口跳转到指定页面
    void navigateRequested( int pageIndex );

    /// 用户在首页切换浅/暗主题
    void themeChangeRequested( bool dark );

    /// 用户在首页切换窗口背景材质（0=标准, 1=图片壁纸, 2=DWM）
    void backgroundModeChangeRequested( int mode );

    /// 用户在首页切换主题强调色（无效 QColor 表示恢复默认）
    void accentColorChangeRequested( const QColor& color );

protected:
    void changeEvent( QEvent* event ) override;
    void showEvent( QShowEvent* event ) override;
    void hideEvent( QHideEvent* event ) override;
    void paintEvent( QPaintEvent* event ) override;
    void resizeEvent( QResizeEvent* event ) override;

private:
    void syncAppearanceFromApp();
    void refreshThemeStyles();
    void onTelemetrySnapshot( const SystemResourceSnapshot& snapshot );

    PageLinks m_links;

    QScrollArea* m_scrollArea{ nullptr };
    QWidget* m_borderOverlay{ nullptr };
    QWidget* m_contentWidget{ nullptr };
    QWidget* m_heroBanner{ nullptr };
    QWidget* m_appearancePreviewCard{ nullptr };
    QWidget* m_telemetryCard{ nullptr };
    QWidget* m_featuredSection{ nullptr };
    QWidget* m_featuredGrid{ nullptr };

    SystemResourceProvider* m_telemetryProvider{ nullptr };
};
