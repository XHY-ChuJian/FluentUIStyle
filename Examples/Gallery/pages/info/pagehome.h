#pragma once

#include <QFrame>
#include <QList>
#include <QString>
#include <QUrl>

class QEvent;
class QPaintEvent;
class QResizeEvent;
class QScrollArea;

/**
 * @brief WinUI 3 FluentUI Gallery 风格首页
 *
 * 顶部为全宽 3D 丝绸波浪 Hero 横幅（标题 + 3 张 isCard 大卡片落在横幅之上），
 * 下方为「最近新增」与「最近更新」两排精简关键卡片网格（全部基于原生 isCard QWidget）。
 */
class PageHome : public QFrame
{
    Q_OBJECT

public:
    /// Hero 横幅上的快捷大卡片（支持外链或站内页面跳转）
    struct HeroLinkItem
    {
        QString title;
        QString description;
        QString iconPath;
        int pageIndex{ -1 };
        QUrl externalUrl;
        bool invertIconInDark{ false };
    };

    /// 下方关键控件卡片项
    struct SampleCardItem
    {
        QString title;
        QString description;
        QString iconPath;
        int pageIndex{ -1 };
    };

    explicit PageHome( QWidget* parent = nullptr );
    ~PageHome() override = default;

    /// 设置 Hero 横幅上的快捷大卡片（推荐 3 张）
    void setHeroLinks( const QList<HeroLinkItem>& items );

    /// 设置「最近新增」与「最近更新」两排关键卡片
    void setSampleSections( const QList<SampleCardItem>& recentlyAdded, const QList<SampleCardItem>& recentlyUpdated );

signals:
    /// 点击任意站内卡片时发出，由主窗口同步左侧导航与页面切换
    void navigateRequested( int pageIndex );

protected:
    void changeEvent( QEvent* event ) override;
    void paintEvent( QPaintEvent* event ) override;
    void resizeEvent( QResizeEvent* event ) override;

private:
    void refreshThemeStyles();

    QScrollArea* m_scrollArea{ nullptr };
    QWidget* m_borderOverlay{ nullptr };
    QWidget* m_contentWidget{ nullptr };
    QWidget* m_heroBanner{ nullptr };
    QWidget* m_addedSection{ nullptr };
    QWidget* m_addedGrid{ nullptr };
    QWidget* m_updatedSection{ nullptr };
    QWidget* m_updatedGrid{ nullptr };
};
