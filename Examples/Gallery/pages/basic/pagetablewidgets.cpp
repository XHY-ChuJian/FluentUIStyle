#include "pagetablewidgets.h"

#include "fluentui3styleproperties.h"

#include <exfonticon.h>
#include <exrangeslider.h>

#include <QAbstractItemView>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QPoint>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSlider>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QToolButton>
#include <QWidget>

namespace {

/// 用透明容器包装单元格控件，留出适度边距并透出表格行选中/悬停与隔行底色
QWidget *wrapCellWidget(QWidget *content,
                        QWidget *parent,
                        bool centered,
                        int hMargin = 6,
                        int vMargin = 4)
{
    auto *container = new QWidget(parent);
    container->setAutoFillBackground(false);
    container->setAttribute(Qt::WA_StyledBackground, false);

    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(hMargin, vMargin, hMargin, vMargin);
    layout->setSpacing(0);
    if (centered)
    {
        layout->addWidget(content, 0, Qt::AlignCenter);
    }
    else
    {
        layout->addWidget(content, 1, Qt::AlignVCenter);
    }
    return container;
}

/// 填充只读占位 Item，确保行选中高亮生效且双击不会弹出默认编辑器遮挡内嵌控件
void setReadOnlyPlaceholderItem(QTableWidget *table, int row, int col)
{
    auto *item = new QTableWidgetItem();
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    table->setItem(row, col, item);
}

} // namespace

PageTableWidgets::PageTableWidgets(QTableWidget *table, QObject *parent)
    : QObject(parent)
    , m_table(table)
{
}

void PageTableWidgets::ensureInitialized()
{
    if (m_initialized)
    {
        return;
    }
    initialize();
}

void PageTableWidgets::initialize()
{
    if (m_initialized || !m_table)
    {
        return;
    }
    m_initialized = true;

    QTableWidget *table = m_table;
    stopProgressAnimation(false);
    m_progressRows.clear();
    table->setUpdatesEnabled(false);
    table->clear();

    constexpr int kColumnCount = 9;
    constexpr int kRowCount    = 20;
    table->setColumnCount(kColumnCount);
    table->setRowCount(kRowCount);

    QStringList headers;
    headers << tr("选择") << tr("任务名称") << tr("类型") << tr("数量")
            << tr("进度") << tr("调节") << tr("范围") << tr("启用") << tr("操作");
    table->setHorizontalHeaderLabels(headers);

    if (QTableWidgetItem *col0Header = table->horizontalHeaderItem(0))
    {
        col0Header->setTextAlignment(Qt::AlignCenter);
    }
    if (QTableWidgetItem *col7Header = table->horizontalHeaderItem(7))
    {
        col7Header->setTextAlignment(Qt::AlignCenter);
    }

    QHeaderView *hHeader = table->horizontalHeader();
    hHeader->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    hHeader->setFixedHeight(32);
    hHeader->setMinimumSectionSize(48);
    {
        QFont headerFont = hHeader->font();
        headerFont.setPixelSize(12);
        hHeader->setFont(headerFont);
    }

    hHeader->setSectionResizeMode(0, QHeaderView::Fixed);
    table->setColumnWidth(0, 52);
    hHeader->setSectionResizeMode(1, QHeaderView::Stretch);
    hHeader->setSectionResizeMode(2, QHeaderView::Fixed);
    table->setColumnWidth(2, 122);
    hHeader->setSectionResizeMode(3, QHeaderView::Fixed);
    table->setColumnWidth(3, 100);
    hHeader->setSectionResizeMode(4, QHeaderView::Fixed);
    table->setColumnWidth(4, 120);
    hHeader->setSectionResizeMode(5, QHeaderView::Fixed);
    table->setColumnWidth(5, 120);
    hHeader->setSectionResizeMode(6, QHeaderView::Fixed);
    table->setColumnWidth(6, 132);
    hHeader->setSectionResizeMode(7, QHeaderView::Fixed);
    table->setColumnWidth(7, 64);
    hHeader->setSectionResizeMode(8, QHeaderView::Fixed);
    table->setColumnWidth(8, 136);
    table->setColumnHidden(6, true);

    QHeaderView *vHeader = table->verticalHeader();
    vHeader->setMinimumSectionSize(44);
    vHeader->setDefaultSectionSize(44);
    vHeader->setVisible(false);

    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    // table->setAlternatingRowColors(true);
    table->setShowGrid(true);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);

    const QStringList taskTemplates = {
        tr("资源索引同步"),
        tr("日志归档清理"),
        tr("缓存预热构建"),
        tr("渲染采样校验"),
        tr("依赖安全扫描"),
        tr("图标纹理压缩"),
        tr("配置热更同步"),
        tr("快照一致性检查")
    };
    const QStringList typeOptions = {
        tr("常规任务"),
        tr("后台服务"),
        tr("定时调度"),
        tr("紧急修复")
    };

    for (int row = 0; row < kRowCount; ++row)
    {
        for (int col = 0; col < kColumnCount; ++col)
        {
            setReadOnlyPlaceholderItem(table, row, col);
        }

        const bool rowEnabled = (row % 8 != 7);
        const int initValue   = (row * 19 + 25) % 101;

        // 0: 勾选框（透明居中）
        auto *checkBox = new QCheckBox(table);
        checkBox->setChecked(row % 3 == 0 || row % 5 == 0);
        checkBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        table->setCellWidget(row, 0, wrapCellWidget(checkBox, table, true, 4, 4));

        // 1: 文本输入框（覆盖普通文本输入与清除按钮）
        auto *lineEdit = new QLineEdit(table);
        const QString &baseTitle = taskTemplates.at(row % taskTemplates.size());
        lineEdit->setText(QStringLiteral("%1 #%2").arg(baseTitle).arg(row + 1, 2, 10, QLatin1Char('0')));
        lineEdit->setPlaceholderText(tr("输入任务名称"));
        lineEdit->setClearButtonEnabled(true);
        table->setCellWidget(row, 1, wrapCellWidget(lineEdit, table, false, 6, 5));

        // 2: 下拉框（偶/奇数行分别演示普通与可编辑 QComboBox）
        auto *comboBox = new QComboBox(table);
        comboBox->addItems(typeOptions);
        comboBox->setEditable(row % 2 == 1);
        comboBox->setCurrentIndex(row % typeOptions.size());
        table->setCellWidget(row, 2, wrapCellWidget(comboBox, table, false, 6, 5));

        // 3: 数值微调框
        auto *spinBox = new QSpinBox(table);
        spinBox->setRange(0, 999);
        spinBox->setValue((row * 23 + 10) % 1000);
        table->setCellWidget(row, 3, wrapCellWidget(spinBox, table, false, 6, 5));

        // 4: 进度条
        auto *progressBar = new QProgressBar(table);
        progressBar->setRange(0, 100);
        progressBar->setValue(initValue);
        progressBar->setTextVisible(true);
        table->setCellWidget(row, 4, wrapCellWidget(progressBar, table, false, 8, 10));

        // 5: 滑块（带悬停数值提示，与同行进度条双向绑定）
        auto *slider = new QSlider(Qt::Horizontal, table);
        slider->setRange(0, 100);
        slider->setValue(initValue);
        slider->setProperty(SliderValueTipProperty, true);
        table->setCellWidget(row, 5, wrapCellWidget(slider, table, false, 8, 4));

        connect(slider, &QSlider::valueChanged, progressBar, &QProgressBar::setValue);

        // 6: 双滑块范围选择控件（ExRangeSlider，带拖动数值提示）
        auto *rangeSlider = new ExRangeSlider(Qt::Horizontal, table);
        rangeSlider->setRange(0, 100);
        const int lowerVal = (row * 11 + 10) % 55;
        const int upperVal = qMin(100, lowerVal + 25 + (row % 4) * 8);
        rangeSlider->setValues(lowerVal, upperVal);
        rangeSlider->setTickPosition(false);
        rangeSlider->setTracking(true);
        rangeSlider->setProperty(SliderValueTipProperty, true);
        table->setCellWidget(row, 6, wrapCellWidget(rangeSlider, table, false, 8, 4));

        // 7: WinUI 3 开关（控制整行其余控件的启用/禁用状态）
        auto *enableSwitch = new QCheckBox(table);
        enableSwitch->setProperty(SwitchStyleProperty, true);
        enableSwitch->setChecked(rowEnabled);
        enableSwitch->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        table->setCellWidget(row, 7, wrapCellWidget(enableSwitch, table, true, 4, 4));

        // 8: 操作按钮组（轮换展示普通 / Accent / Checkable QPushButton + IconGlyph QToolButton）
        auto *actionContainer = new QWidget(table);
        actionContainer->setAutoFillBackground(false);
        actionContainer->setAttribute(Qt::WA_StyledBackground, false);
        auto *actionLayout = new QHBoxLayout(actionContainer);
        actionLayout->setContentsMargins(6, 5, 6, 5);
        actionLayout->setSpacing(6);

        auto *actionBtn = new QPushButton(actionContainer);
        const int btnKind = row % 3;
        if (btnKind == 0)
        {
            actionBtn->setText(tr("执行"));
            connect(actionBtn, &QPushButton::clicked, slider, [slider]() {
                const int next = slider->value() >= 100 ? 0 : qMin(100, slider->value() + 15);
                slider->setValue(next);
            });
        }
        else if (btnKind == 1)
        {
            actionBtn->setText(tr("应用"));
            actionBtn->setProperty(ButtonAccentStyleProperty, true);
            connect(actionBtn, &QPushButton::clicked, slider, [slider]() {
                slider->setValue(100);
            });
        }
        else
        {
            actionBtn->setText(tr("固定"));
            actionBtn->setCheckable(true);
            actionBtn->setChecked(row % 6 == 2);
        }

        auto *moreBtn = new QToolButton(actionContainer);
        moreBtn->setAutoRaise(true);
        moreBtn->setFixedSize(28, 28);
        moreBtn->setIconSize(QSize(14, 14));
        moreBtn->setProperty(IconGlyphProperty, ExFontIcon::iconChar(SegoeIcon::More));
        moreBtn->setToolTip(tr("更多操作"));
        connect(moreBtn, &QToolButton::clicked, moreBtn, [moreBtn, slider, checkBox]() {
            QMenu menu(moreBtn);
            QAction *resetAct = menu.addAction(tr("重置进度 (0%)"));
            QAction *fullAct  = menu.addAction(tr("拉满进度 (100%)"));
            menu.addSeparator();
            QAction *toggleCheckAct = menu.addAction(checkBox->isChecked() ? tr("取消选择") : tr("勾选此行"));
            QAction *chosen         = menu.exec(moreBtn->mapToGlobal(QPoint(0, moreBtn->height())));
            if (chosen == resetAct)
            {
                slider->setValue(0);
            }
            else if (chosen == fullAct)
            {
                slider->setValue(100);
            }
            else if (chosen == toggleCheckAct)
            {
                checkBox->toggle();
            }
        });

        actionLayout->addWidget(actionBtn, 1);
        actionLayout->addWidget(moreBtn, 0);
        table->setCellWidget(row, 8, actionContainer);

        auto applyRowEnabled = [checkBox, lineEdit, comboBox, spinBox, progressBar, slider, rangeSlider, actionBtn, moreBtn](bool on) {
            checkBox->setEnabled(on);
            lineEdit->setEnabled(on);
            comboBox->setEnabled(on);
            spinBox->setEnabled(on);
            progressBar->setEnabled(on);
            slider->setEnabled(on);
            rangeSlider->setEnabled(on);
            actionBtn->setEnabled(on);
            moreBtn->setEnabled(on);
        };
        applyRowEnabled(rowEnabled);
        connect(enableSwitch, &QCheckBox::toggled, actionBtn, applyRowEnabled);

        m_progressRows.push_back(ProgressRowBinding{progressBar, slider, initValue, false});
    }

    table->selectRow(0);
    table->setUpdatesEnabled(true);
}

bool PageTableWidgets::isProgressAnimationRunning() const
{
    return m_progressTimer && m_progressTimer->isActive();
}

void PageTableWidgets::startProgressAnimation()
{
    ensureInitialized();
    if (isProgressAnimationRunning() || m_progressRows.isEmpty())
    {
        return;
    }

    if (!m_progressTimer)
    {
        m_progressTimer = new QTimer(this);
        m_progressTimer->setInterval(24);
        connect(m_progressTimer, &QTimer::timeout, this, &PageTableWidgets::stepProgressAnimation);
    }

    bool hasActiveRow = false;
    for (ProgressRowBinding &row : m_progressRows)
    {
        row.active     = (row.progressBar && row.progressBar->isEnabled());
        row.startValue = row.progressBar ? row.progressBar->value() : 0;
        if (row.active)
        {
            hasActiveRow = true;
        }
    }
    if (!hasActiveRow)
    {
        return;
    }

    m_animStep = 0;
    m_progressTimer->start();
    Q_EMIT progressAnimationRunningChanged(true);
}

void PageTableWidgets::stopProgressAnimation(bool restoreStartValues)
{
    const bool wasRunning = isProgressAnimationRunning();
    if (m_progressTimer && m_progressTimer->isActive())
    {
        m_progressTimer->stop();
    }
    m_animStep = 0;

    if (restoreStartValues)
    {
        for (ProgressRowBinding &row : m_progressRows)
        {
            if (row.active && row.progressBar)
            {
                row.progressBar->setValue(row.startValue);
                if (row.slider)
                {
                    QSignalBlocker blocker(row.slider);
                    row.slider->setValue(row.startValue);
                }
            }
            row.active = false;
        }
    }
    else
    {
        for (ProgressRowBinding &row : m_progressRows)
        {
            row.active = false;
        }
    }

    if (wasRunning)
    {
        Q_EMIT progressAnimationRunningChanged(false);
    }
}

void PageTableWidgets::toggleProgressAnimation()
{
    if (isProgressAnimationRunning())
    {
        stopProgressAnimation(true);
    }
    else
    {
        startProgressAnimation();
    }
}

void PageTableWidgets::stepProgressAnimation()
{
    ++m_animStep;
    if (m_animStep >= 201)
    {
        stopProgressAnimation(true);
        return;
    }

    for (const ProgressRowBinding &row : m_progressRows)
    {
        if (!row.active || !row.progressBar)
        {
            continue;
        }
        const int val = (row.startValue + m_animStep) % 201;
        row.progressBar->setValue(val);
        if (row.slider)
        {
            QSignalBlocker blocker(row.slider);
            row.slider->setValue(val);
        }
    }
}
