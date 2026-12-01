#pragma once

#include <QScopedPointer>
#include <QWidget>

#include "exfonticon.h"
#include "exwidgets_global.h"
#include "exwidgetsmacros.h"

class QStackedWidget;
class QToolButton;
class QTreeWidgetItem;
class QString;
class ExNavTreeWidget;
class ExWinUINavigationViewPrivate;

/**
 * WinUI3-style navigation pane: optional pane toggle button + main menu (stretch) + horizontal rule + footer items.
 * Owns two ExNavTreeWidget instances, wires peers for cross-pane indicator animation,
 * and mirrors compact/expanded mode on both.
 */
class EXWIDGETS_EXPORT ExWinUINavigationView : public QWidget
{
    Q_OBJECT

public:
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY(bool,
                                        navigationExpanded,
                                        navigationExpanded,
                                        setNavigationExpanded,
                                        navigationExpandedChanged)
    EXWIDGETS_DECLARE_PROPERTY_D_NOTIFY(bool,
                                        paneToggleButtonVisible,
                                        isPaneToggleButtonVisible,
                                        setPaneToggleButtonVisible,
                                        paneToggleButtonVisibleChanged)

    explicit ExWinUINavigationView(QWidget *parent = nullptr);
    ~ExWinUINavigationView() override;

    ExNavTreeWidget *mainNavView() const;
    ExNavTreeWidget *footerNavView() const;
    [[nodiscard]] QToolButton *paneToggleButton() const;

    void setStackedWidget(QStackedWidget *stack);
    QStackedWidget *stackedWidget() const;
    bool setSelectedPageIndex(int pageIndex);
    int selectedPageIndex() const;

    void setNavigationExpanded(bool expanded, bool animated);
    void toggleNavigationExpanded(bool animated = true);
    QTreeWidgetItem *addNavigationItem(const QString &text, int pageIndex, const QString &iconCode = QString());
    QTreeWidgetItem *addNavigationItem(const QString &text, int pageIndex, SegoeIcon::Type icon);
    QTreeWidgetItem *addMainNavigationItem(const QString &text, int pageIndex, const QString &iconCode = QString());
    QTreeWidgetItem *addMainNavigationItem(const QString &text, int pageIndex, SegoeIcon::Type icon);
    QTreeWidgetItem *addFooterNavigationItem(const QString &text, int pageIndex, const QString &iconCode = QString());
    QTreeWidgetItem *addFooterNavigationItem(const QString &text, int pageIndex, SegoeIcon::Type icon);
    void setCurrentMainItem(QTreeWidgetItem *item);
    void clearFooterSelection();

signals:
    void pageIndexChanged(int pageIndex);

private:
    void handleCrossViewSelection(ExNavTreeWidget *activatedNav, ExNavTreeWidget *peerNav, QTreeWidgetItem *current);

    Q_DECLARE_PRIVATE(ExWinUINavigationView)
    QScopedPointer<ExWinUINavigationViewPrivate> d_ptr;
};
