#pragma once

#include <QObject>
#include <QPointer>
#include <QVector>

class QProgressBar;
class QSlider;
class QTableWidget;
class QTimer;

/// 「表格控件」页中内嵌高频基础控件示例表格的初始化与联动控制器
class PageTableWidgets : public QObject
{
    Q_OBJECT

public:
    explicit PageTableWidgets(QTableWidget *table, QObject *parent = nullptr);

    void initialize();
    void ensureInitialized();

    bool isProgressAnimationRunning() const;
    void startProgressAnimation();
    void stopProgressAnimation(bool restoreStartValues = true);
    void toggleProgressAnimation();

Q_SIGNALS:
    void progressAnimationRunningChanged(bool running);

private:
    struct ProgressRowBinding
    {
        QPointer<QProgressBar> progressBar;
        QPointer<QSlider> slider;
        int startValue{0};
        bool active{false};
    };

    void stepProgressAnimation();

    QTableWidget *m_table{nullptr};
    bool m_initialized{false};
    QVector<ProgressRowBinding> m_progressRows;
    QTimer *m_progressTimer{nullptr};
    int m_animStep{0};
};
