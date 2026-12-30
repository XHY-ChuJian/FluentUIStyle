#pragma once

#include "extabview.h"

#include <QPointer>
#include <QVector>

class QStackedWidget;

class ExTabViewPrivate {
public:
    explicit ExTabViewPrivate(ExTabView *q);
    ~ExTabViewPrivate();

    static ExTabViewPrivate *get(ExTabView *view) { return view ? view->d_func() : nullptr; }

    void init();
    int insertTabPage(int index, QWidget *page, const ExTabItem &item);
    void removeTabAt(int index);
    QWidget *takeTabForTransfer(int index, ExTabItem *outItem);
    int insertTabFromTransfer(int index, QWidget *page, const ExTabItem &item);
    bool transferTabToView(int sourceIndex, ExTabView *targetView, int targetIndex);
    void clearAll();
    void detachPage(int index, bool deletePage);
    void reorderStackedWidget(int from, int to);
    void syncCurrentPage();
    void applyThemeToContent();
    void onPageDestroyed(QObject *obj);

    ExTabView *q_ptr = nullptr;
    QPointer<ExTabBar> bar;
    QWidget *contentSurface = nullptr;
    QStackedWidget *stack = nullptr;
    QVector<QWidget *> pages;
    bool autoDelete = true;
    bool detaching = false; // 主动摘除页面期间忽略 destroyed 信号
};
