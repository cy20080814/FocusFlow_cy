#include "ui/TimeWidget.h"

#include <algorithm>

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimeEdit>
#include <QVBoxLayout>

#include "managers/RoutineTaskManager.h"
#include "models/TimeSettings.h"
#include "services/AppContext.h"
#include "services/DataService.h"
#include "ui/RoutineTaskEditDialog.h"

namespace {

QString durationText(int minutes)
{
    if (minutes <= 0)
        return QStringLiteral("0 分钟");
    const int h = minutes / 60;
    const int m = minutes % 60;
    if (h == 0)
        return QStringLiteral("%1 分钟").arg(m);
    if (m == 0)
        return QStringLiteral("%1 小时").arg(h);
    return QStringLiteral("%1 小时 %2 分钟").arg(h).arg(m);
}

const char* const kWeekShort[7] = { "一", "二", "三", "四", "五", "六", "日" };
const char* const kTypeNames[5] = { "学习", "休息", "生活", "运动", "其他" };

QString repeatText(const RoutineTask& task)
{
    if (task.isStructured())
        return QStringLiteral("结构任务（%1 个分支）").arg(task.subtasks().size());
    if (!task.fixedTime())
        return QStringLiteral("弹性安排");
    if (task.repeatType() == RepeatType::Daily)
        return QStringLiteral("每天");
    QString days;
    for (int d = 1; d <= 7; ++d) {
        if (task.weekDays().contains(d))
            days += QString::fromUtf8(kWeekShort[d - 1]) + QStringLiteral("、");
    }
    if (!days.isEmpty())
        days.chop(1);
    return QStringLiteral("每周 %1").arg(days);
}

// ---------------------------------------------------------------- 时间段编辑对话框
class TimeBlockDialog : public QDialog
{
public:
    explicit TimeBlockDialog(const TimeBlock& block = TimeBlock(), QWidget* parent = nullptr)
        : QDialog(parent)
        , m_block(block)
    {
        setWindowTitle(m_block.name.isEmpty() ? QStringLiteral("添加时间段") : QStringLiteral("编辑时间段"));
        setMinimumWidth(320);
        auto* root = new QVBoxLayout(this);
        auto* form = new QFormLayout();
        m_nameEdit = new QLineEdit(m_block.name, this);
        m_beginEdit = new QTimeEdit(m_block.begin.isValid() ? m_block.begin : QTime(12, 0), this);
        m_endEdit = new QTimeEdit(m_block.end.isValid() ? m_block.end : QTime(13, 0), this);
        m_beginEdit->setDisplayFormat(QStringLiteral("HH:mm"));
        m_endEdit->setDisplayFormat(QStringLiteral("HH:mm"));
        m_restCheck = new QCheckBox(QStringLiteral("休息/生活时间（不安排任务）"), this);
        m_restCheck->setChecked(m_block.isRest);
        form->addRow(QStringLiteral("名称 *"), m_nameEdit);
        form->addRow(QStringLiteral("开始 *"), m_beginEdit);
        form->addRow(QStringLiteral("结束 *"), m_endEdit);
        form->addRow(QString(), m_restCheck);
        root->addLayout(form);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
        buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        root->addWidget(buttons);
    }

    TimeBlock block() const
    {
        TimeBlock b;
        b.name = m_nameEdit->text().trimmed();
        b.begin = m_beginEdit->time();
        b.end = m_endEdit->time();
        b.isRest = m_restCheck->isChecked();
        return b;
    }

protected:
    void accept() override
    {
        const TimeBlock b = block();
        if (!b.isValid()) {
            QMessageBox::warning(this, QStringLiteral("数据不合法"),
                                 QStringLiteral("请填写名称，且结束时间必须晚于开始时间。"));
            return;
        }
        QDialog::accept();
    }

private:
    TimeBlock  m_block;
    QLineEdit* m_nameEdit = nullptr;
    QTimeEdit* m_beginEdit = nullptr;
    QTimeEdit* m_endEdit = nullptr;
    QCheckBox* m_restCheck = nullptr;
};

// ---------------------------------------------------------------- 时间框架分页
class TimeSettingsPane : public QWidget
{
public:
    explicit TimeSettingsPane(AppContext* ctx, QWidget* parent = nullptr)
        : QWidget(parent), m_ctx(ctx)
    {
        buildUi();
        refresh();
    }

    void refresh()
    {
        const TimeSettings& s = *m_ctx->timeSettings;
        m_beginEdit->setTime(s.dayBegin());
        m_endEdit->setTime(s.dayEnd());
        m_granularityCombo->setCurrentIndex(s.granularity() == 60 ? 1 : 0);
        m_blocks = s.blocks();
        fillTable();
    }

private:
    void buildUi()
    {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(16, 16, 16, 16);
        root->setSpacing(10);

        auto* hint = new QLabel(QStringLiteral("按自己的作息设置每日时间框架；标记为休息/生活的段不会用于安排任务。"), this);
        hint->setObjectName(QStringLiteral("hint"));
        root->addWidget(hint);

        auto* top = new QHBoxLayout();
        m_beginEdit = new QTimeEdit(this);
        m_endEdit = new QTimeEdit(this);
        m_beginEdit->setDisplayFormat(QStringLiteral("HH:mm"));
        m_endEdit->setDisplayFormat(QStringLiteral("HH:mm"));
        m_granularityCombo = new QComboBox(this);
        m_granularityCombo->addItem(QStringLiteral("每 30 分钟"));
        m_granularityCombo->addItem(QStringLiteral("每 60 分钟"));
        top->addWidget(new QLabel(QStringLiteral("每日起始"), this));
        top->addWidget(m_beginEdit);
        top->addSpacing(12);
        top->addWidget(new QLabel(QStringLiteral("每日结束"), this));
        top->addWidget(m_endEdit);
        top->addSpacing(12);
        top->addWidget(new QLabel(QStringLiteral("时间粒度"), this));
        top->addWidget(m_granularityCombo);
        top->addStretch(1);
        auto* saveButton = new QPushButton(QStringLiteral("保存时间框架"), this);
        saveButton->setObjectName(QStringLiteral("primaryButton"));
        top->addWidget(saveButton);
        root->addLayout(top);

        m_table = new QTableWidget(0, 4, this);
        m_table->setHorizontalHeaderLabels({ QStringLiteral("时间段名称"), QStringLiteral("开始"),
                                             QStringLiteral("结束"), QStringLiteral("类型") });
        m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_table->setSelectionMode(QAbstractItemView::SingleSelection);
        m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_table->verticalHeader()->setVisible(false);
        root->addWidget(m_table, 1);

        auto* buttons = new QHBoxLayout();
        auto* addButton = new QPushButton(QStringLiteral("+ 添加时间段"), this);
        auto* editButton = new QPushButton(QStringLiteral("编辑"), this);
        auto* deleteButton = new QPushButton(QStringLiteral("删除"), this);
        auto* resetButton = new QPushButton(QStringLiteral("恢复默认"), this);
        buttons->addWidget(addButton);
        buttons->addWidget(editButton);
        buttons->addWidget(deleteButton);
        buttons->addStretch(1);
        buttons->addWidget(resetButton);
        root->addLayout(buttons);

        connect(addButton, &QPushButton::clicked, this, &TimeSettingsPane::onAddBlock);
        connect(editButton, &QPushButton::clicked, this, &TimeSettingsPane::onEditBlock);
        connect(deleteButton, &QPushButton::clicked, this, &TimeSettingsPane::onDeleteBlock);
        connect(resetButton, &QPushButton::clicked, this, &TimeSettingsPane::onReset);
        connect(saveButton, &QPushButton::clicked, this, &TimeSettingsPane::onSave);
    }

    void fillTable()
    {
        m_table->setRowCount(m_blocks.size());
        for (int i = 0; i < m_blocks.size(); ++i) {
            const TimeBlock& b = m_blocks.at(i);
            m_table->setItem(i, 0, new QTableWidgetItem(b.name));
            m_table->setItem(i, 1, new QTableWidgetItem(b.begin.toString(QStringLiteral("HH:mm"))));
            m_table->setItem(i, 2, new QTableWidgetItem(b.end.toString(QStringLiteral("HH:mm"))));
            auto* typeItem = new QTableWidgetItem(b.isRest ? QStringLiteral("休息/生活") : QStringLiteral("可安排"));
            typeItem->setForeground(b.isRest ? QColor(QStringLiteral("#9ca3af")) : QColor(QStringLiteral("#059669")));
            m_table->setItem(i, 3, typeItem);
        }
    }

    int currentRow() const { return m_table->currentRow(); }

    void onAddBlock()
    {
        TimeBlockDialog dialog(TimeBlock(), this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        m_blocks.append(dialog.block());
        std::sort(m_blocks.begin(), m_blocks.end(),
                  [](const TimeBlock& a, const TimeBlock& b) { return a.begin < b.begin; });
        fillTable();
    }

    void onEditBlock()
    {
        const int row = currentRow();
        if (row < 0 || row >= m_blocks.size())
            return;
        TimeBlockDialog dialog(m_blocks.at(row), this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        m_blocks[row] = dialog.block();
        std::sort(m_blocks.begin(), m_blocks.end(),
                  [](const TimeBlock& a, const TimeBlock& b) { return a.begin < b.begin; });
        fillTable();
    }

    void onDeleteBlock()
    {
        const int row = currentRow();
        if (row < 0 || row >= m_blocks.size())
            return;
        m_blocks.removeAt(row);
        fillTable();
    }

    void onReset()
    {
        const auto answer = QMessageBox::question(this, QStringLiteral("恢复默认"),
            QStringLiteral("确定恢复文档 2.1 的示例时间框架吗？当前自定义设置会被覆盖。"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        TimeSettings defaults;
        defaults.setPreferences(m_ctx->timeSettings->preferences());   // 模块七：不丢失软件偏好
        *m_ctx->timeSettings = defaults;
        m_ctx->dataService->saveObject(QStringLiteral("settings.json"), defaults.toJson());
        refresh();
    }

    void onSave()
    {
        TimeSettings settings = *m_ctx->timeSettings;   // 模块七：以当前偏好为基础
        settings.setDayBegin(m_beginEdit->time());
        settings.setDayEnd(m_endEdit->time());
        settings.setGranularity(m_granularityCombo->currentIndex() == 1 ? 60 : 30);
        settings.setBlocks(m_blocks);
        if (!settings.isValid()) {
            QMessageBox::warning(this, QStringLiteral("无法保存"),
                                 QStringLiteral("每日结束时间必须晚于起始时间，且时间段数据需完整。"));
            return;
        }
        *m_ctx->timeSettings = settings;
        m_ctx->dataService->saveObject(QStringLiteral("settings.json"), settings.toJson());
        QMessageBox::information(this, QStringLiteral("已保存"),
                                 QStringLiteral("时间框架已写入 settings.json，空闲时间标注已同步更新。"));
    }

    AppContext* m_ctx = nullptr;
    QTimeEdit*  m_beginEdit = nullptr;
    QTimeEdit*  m_endEdit = nullptr;
    QComboBox*  m_granularityCombo = nullptr;
    QTableWidget* m_table = nullptr;
    QList<TimeBlock> m_blocks;
};

// ---------------------------------------------------------------- 常驻任务分页
class RoutineTaskPane : public QWidget
{
public:
    explicit RoutineTaskPane(AppContext* ctx, QWidget* parent = nullptr)
        : QWidget(parent), m_ctx(ctx)
    {
        buildUi();
        refresh();
    }

    void refresh() { fillTable(); }

private:
    void buildUi()
    {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(16, 16, 16, 16);
        root->setSpacing(10);
        auto* hint = new QLabel(QStringLiteral("休息时间用于计算每日空闲时段；固定长期任务会占用对应时间，启用的长期任务可加入每日复盘。"), this);
        hint->setObjectName(QStringLiteral("hint"));
        root->addWidget(hint);

        m_table = new QTableWidget(0, 6, this);
        m_table->setHorizontalHeaderLabels({ QStringLiteral("名称"), QStringLiteral("时间"),
                                             QStringLiteral("重复周期"), QStringLiteral("类型"),
                                             QStringLiteral("状态"), QStringLiteral("备注") });
        m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_table->setSelectionMode(QAbstractItemView::SingleSelection);
        m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_table->verticalHeader()->setVisible(false);
        root->addWidget(m_table, 1);

        auto* buttons = new QHBoxLayout();
        auto* addButton = new QPushButton(QStringLiteral("+ 添加常驻任务"), this);
        addButton->setObjectName(QStringLiteral("primaryButton"));
        auto* editButton = new QPushButton(QStringLiteral("编辑"), this);
        auto* deleteButton = new QPushButton(QStringLiteral("删除"), this);
        buttons->addWidget(addButton);
        buttons->addWidget(editButton);
        buttons->addWidget(deleteButton);
        buttons->addStretch(1);
        root->addLayout(buttons);

        connect(addButton, &QPushButton::clicked, this, &RoutineTaskPane::onAdd);
        connect(editButton, &QPushButton::clicked, this, &RoutineTaskPane::onEdit);
        connect(deleteButton, &QPushButton::clicked, this, &RoutineTaskPane::onDelete);
        connect(m_table, &QTableWidget::doubleClicked, this, [this]() { onEdit(); });
    }

    QString selectedId() const
    {
        const int row = m_table->currentRow();
        if (row < 0 || !m_table->item(row, 0))
            return QString();
        return m_table->item(row, 0)->data(Qt::UserRole).toString();
    }

    void fillTable()
    {
        const QList<RoutineTask> tasks = m_ctx->routineTaskManager->all();
        m_table->setRowCount(tasks.size());
        for (int i = 0; i < tasks.size(); ++i) {
            const RoutineTask& t = tasks.at(i);
            auto* nameItem = new QTableWidgetItem(t.name());
            nameItem->setData(Qt::UserRole, t.id());
            m_table->setItem(i, 0, nameItem);
            m_table->setItem(i, 1, new QTableWidgetItem(t.isStructured()
                ? QStringLiteral("%1 个分支").arg(t.subtasks().size()) : (t.fixedTime()
                ? t.startTime().toString(QStringLiteral("HH:mm")) + QStringLiteral("—")
                    + t.endTime().toString(QStringLiteral("HH:mm"))
                : durationText(t.durationMinutes()) + QStringLiteral(" / 次"))));
            m_table->setItem(i, 2, new QTableWidgetItem(t.fixedTime() ? repeatText(t)
                : (t.isStructured() ? repeatText(t) : QStringLiteral("每周 %1 次").arg(t.weeklyFrequency()))));
            m_table->setItem(i, 3, new QTableWidgetItem(
                QString::fromUtf8(kTypeNames[qBound(0, static_cast<int>(t.type()), 4)])));
            auto* stateItem = new QTableWidgetItem(t.enabled() ? QStringLiteral("启用") : QStringLiteral("停用"));
            stateItem->setForeground(t.enabled() ? QColor(QStringLiteral("#059669")) : QColor(QStringLiteral("#9ca3af")));
            m_table->setItem(i, 4, stateItem);
            m_table->setItem(i, 5, new QTableWidgetItem(t.note()));
        }
    }

    void onAdd()
    {
        RoutineTaskEditDialog dialog(RoutineTask(), this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        if (!m_ctx->routineTaskManager->add(dialog.task())) {
            QMessageBox::warning(this, QStringLiteral("无法添加"), QStringLiteral("请检查任务名称、时间与重复周期设置。"));
            return;
        }
        refresh();
    }

    void onEdit()
    {
        const QString id = selectedId();
        if (id.isEmpty())
            return;
        const RoutineTask task = m_ctx->routineTaskManager->findById(id);
        RoutineTaskEditDialog dialog(task, this);
        if (dialog.exec() != QDialog::Accepted)
            return;
        if (dialog.deleteRequested()) {
            onDelete();
            return;
        }
        if (!m_ctx->routineTaskManager->update(dialog.task())) {
            QMessageBox::warning(this, QStringLiteral("无法保存"), QStringLiteral("任务数据不合法。"));
            return;
        }
        refresh();
    }

    void onDelete()
    {
        const QString id = selectedId();
        if (id.isEmpty())
            return;
        const RoutineTask task = m_ctx->routineTaskManager->findById(id);
        const auto answer = QMessageBox::question(this, QStringLiteral("删除常驻任务"),
            QStringLiteral("确定删除「%1」吗？").arg(task.name()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
        m_ctx->routineTaskManager->remove(id);
        refresh();
    }

    AppContext* m_ctx = nullptr;
    QTableWidget* m_table = nullptr;
};

} // namespace

// ---------------------------------------------------------------- 页面容器
TimeWidget::TimeWidget(AppContext* context, QWidget* parent)
    : QWidget(parent)
    , m_context(context)
{
    buildUi();
}

void TimeWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 16);
    root->setSpacing(12);

    auto* pageTitle = new QLabel(QStringLiteral("时间管理 Time"), this);
    pageTitle->setObjectName(QStringLiteral("pageTitle"));
    root->addWidget(pageTitle);

    m_tabs = new QTabWidget(this);
    auto* settingsPane = new TimeSettingsPane(m_context, m_tabs);
    m_tabs->addTab(settingsPane, QStringLiteral("时间框架"));
    root->addWidget(m_tabs, 1);

}
