#include "ui/TaskWidget.h"

#include <QAbstractItemView>
#include <QColor>
#include <QComboBox>
#include <QDateTime>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QGroupBox>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QSplitter>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "managers/TaskManager.h"
#include "managers/RoutineTaskManager.h"
#include "managers/StudyRecordManager.h"
#include "managers/DeadlineManager.h"
#include "services/AppContext.h"
#include "ui/TaskEditDialog.h"
#include "ui/RoutineTaskWidget.h"

namespace {
constexpr int kStructureIdRole = Qt::UserRole + 1;
constexpr int kStructureParentRole = Qt::UserRole + 2;
constexpr int kStructureBaseNameRole = Qt::UserRole + 3;

class SectionDividerDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void setDividerRow(int row) { m_dividerRow = row; }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);
        if (index.row() != m_dividerRow)
            return;
        painter->save();
        painter->setPen(QPen(QColor(QStringLiteral("#91b8b1")), 2));
        painter->drawLine(option.rect.left(), option.rect.top() + 1,
                          option.rect.right(), option.rect.top() + 1);
        painter->restore();
    }

private:
    int m_dividerRow = -1;
};

const char* const kQuadrantNames[4] = {
    "第一象限", "第二象限", "第三象限", "第四象限"
};
const char* const kQuadrantColors[4] = { "#dc2626", "#2563eb", "#d97706", "#6b7280" };
const char* const kQuadrantBgs[4] = { "#fef2f2", "#eff6ff", "#fffbeb", "#f3f4f6" };
const char* const kStatusNames[4] = { "待办", "进行中", "已完成", "已取消" };

QString quadrantText(Quadrant q)
{
    return QString::fromUtf8(kQuadrantNames[qBound(0, static_cast<int>(q) - 1, 3)]);
}

QString quadrantColor(Quadrant q)
{
    return QString::fromUtf8(kQuadrantColors[qBound(0, static_cast<int>(q) - 1, 3)]);
}

QString quadrantBackground(Quadrant q)
{
    return QString::fromUtf8(kQuadrantBgs[qBound(0, static_cast<int>(q) - 1, 3)]);
}

QString quadrantTextForPriority(int priority)
{
    return QString::fromUtf8(kQuadrantNames[qBound(1, priority, 4) - 1]);
}

QString quadrantColorForPriority(int priority)
{
    return QString::fromUtf8(kQuadrantColors[qBound(1, priority, 4) - 1]);
}

QString statusText(TaskStatus s)
{
    return QString::fromUtf8(kStatusNames[qBound(0, static_cast<int>(s), 3)]);
}

QString durationRangeText(const Task& t)
{
    if (t.minEstimatedDuration() == t.maxEstimatedDuration())
        return QStringLiteral("%1 分钟").arg(t.minEstimatedDuration());
    return QStringLiteral("%1–%2 分钟").arg(t.minEstimatedDuration()).arg(t.maxEstimatedDuration());
}
} // namespace

TaskWidget::TaskWidget(AppContext* context, QWidget* parent)
    : QWidget(parent)
    , m_ctx(context)
{
    buildUi();
    refresh();
}

void TaskWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void TaskWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 16);
    root->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("任务 Tasks"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    root->addWidget(title);

    auto* tabs = new QTabWidget(this);
    auto* overviewPage = new QWidget(tabs);
    auto* overviewLayout = new QVBoxLayout(overviewPage);
    overviewLayout->setContentsMargins(12, 12, 12, 12);
    auto* overviewTools = new QHBoxLayout();
    overviewTools->addWidget(new QLabel(QStringLiteral("全部待办任务与长期任务"), overviewPage));
    overviewTools->addStretch(1);
    overviewTools->addWidget(new QLabel(QStringLiteral("排序"), overviewPage));
    m_overviewSort = new QComboBox(overviewPage);
    m_overviewSort->addItems({QStringLiteral("四象限优先级"), QStringLiteral("截止时间优先级")});
    overviewTools->addWidget(m_overviewSort);
    overviewLayout->addLayout(overviewTools);
    // 同页左右展示两个分类，拖动中间分隔条可调整各自空间。
    m_overviewSplitter = new QSplitter(Qt::Horizontal, overviewPage);
    m_overviewSplitter->setChildrenCollapsible(false);
    const QStringList categoryNames{QStringLiteral("学习"), QStringLiteral("生活")};
    for (int category = 0; category < 2; ++category) {
        auto* group = new QGroupBox(categoryNames.at(category), m_overviewSplitter);
        auto* groupLayout = new QVBoxLayout(group);
        groupLayout->setContentsMargins(8, 8, 8, 8);
        auto* table = new QTableWidget(0, 5, group);
        table->setObjectName(category == 0 ? QStringLiteral("studyTodoTable") : QStringLiteral("lifeTodoTable"));
        table->setItemDelegate(new SectionDividerDelegate(table));
        table->setHorizontalHeaderLabels({QStringLiteral("类别"), QStringLiteral("任务"), QStringLiteral("四象限"), QStringLiteral("截止时间"), QStringLiteral("安排 / 周期")});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->verticalHeader()->setVisible(false);
        table->setShowGrid(false);
        table->setAlternatingRowColors(false);
        m_overviewGroups[category] = group;
        m_overviewTables[category] = table;
        connect(table, &QTableWidget::cellClicked, this, [this, table](int row, int) {
            QTableWidgetItem* nameItem = table->item(row, 1);
            if (!nameItem || !nameItem->data(kStructureParentRole).toBool()) return;
            const QString structureId = nameItem->data(kStructureIdRole).toString();
            if (structureId.isEmpty()) return;
            const bool expand = !m_expandedStructureIds.contains(structureId);
            if (expand) m_expandedStructureIds.insert(structureId);
            else m_expandedStructureIds.remove(structureId);
            nameItem->setText(QStringLiteral("%1 %2")
                .arg(expand ? QStringLiteral("▼") : QStringLiteral("▶"),
                     nameItem->data(kStructureBaseNameRole).toString()));
            for (int childRow = row + 1; childRow < table->rowCount(); ++childRow) {
                QTableWidgetItem* child = table->item(childRow, 1);
                if (!child || child->data(kStructureIdRole).toString() != structureId) break;
                table->setRowHidden(childRow, !expand);
            }
        });
        groupLayout->addWidget(table);
        m_overviewSplitter->addWidget(group);
    }
    m_overviewSplitter->setStretchFactor(0, 1);
    m_overviewSplitter->setStretchFactor(1, 1);
    overviewLayout->addWidget(m_overviewSplitter, 1);

    auto* taskPage = new QWidget(tabs);
    auto* taskLayout = new QVBoxLayout(taskPage);
    taskLayout->setContentsMargins(0, 8, 0, 0);
    taskLayout->setSpacing(12);

    // 筛选 / 排序栏
    auto* filters = new QHBoxLayout();
    filters->setSpacing(8);
    m_subjectFilter = new QComboBox(this);
    m_quadrantFilter = new QComboBox(this);
    m_statusFilter = new QComboBox(this);
    m_sortCombo = new QComboBox(this);
    m_subjectFilter->addItem(QStringLiteral("全部科目"));
    m_quadrantFilter->addItems({ QStringLiteral("全部象限"), QStringLiteral("第一象限 P1"),
                                 QStringLiteral("第二象限 P2"), QStringLiteral("第三象限 P3"),
                                 QStringLiteral("第四象限 P4") });
    m_statusFilter->addItems({ QStringLiteral("全部状态"), QStringLiteral("待办"),
                               QStringLiteral("进行中"), QStringLiteral("已完成"),
                               QStringLiteral("已取消") });
    m_sortCombo->addItems({ QStringLiteral("按优先级排序"), QStringLiteral("按截止日期排序") });
    filters->addWidget(new QLabel(QStringLiteral("科目"), this));
    filters->addWidget(m_subjectFilter);
    filters->addWidget(new QLabel(QStringLiteral("象限"), this));
    filters->addWidget(m_quadrantFilter);
    filters->addWidget(new QLabel(QStringLiteral("状态"), this));
    filters->addWidget(m_statusFilter);
    filters->addSpacing(12);
    filters->addWidget(m_sortCombo);
    filters->addStretch(1);
    taskLayout->addLayout(filters);

    // 操作按钮
    auto* actions = new QHBoxLayout();
    actions->setSpacing(8);
    auto* addButton = new QPushButton(QStringLiteral("+ 添加任务"), this);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    auto* editButton = new QPushButton(QStringLiteral("编辑"), this);
    auto* deleteButton = new QPushButton(QStringLiteral("删除"), this);
    auto* detailButton = new QPushButton(QStringLiteral("查看详情"), this);
    auto* completeButton = new QPushButton(QStringLiteral("标记完成"), this);
    actions->addWidget(addButton);
    actions->addWidget(editButton);
    actions->addWidget(deleteButton);
    actions->addWidget(detailButton);
    actions->addWidget(completeButton);
    actions->addStretch(1);
    taskLayout->addLayout(actions);

    m_table = new QTableWidget(0, 9, this);
    m_table->setObjectName(QStringLiteral("taskListTable"));
    m_table->setHorizontalHeaderLabels({ QStringLiteral("任务名称"), QStringLiteral("科目"),
                                         QStringLiteral("象限 / 优先级"), QStringLiteral("预计耗时"),
                                         QStringLiteral("可开始时间"), QStringLiteral("截止时间"), QStringLiteral("状态"),
                                         QStringLiteral("实际投入"), QStringLiteral("创建时间") });
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->setVisible(false);
    taskLayout->addWidget(m_table, 1);

    m_completedToggle = new QToolButton(taskPage);
    m_completedToggle->setObjectName(QStringLiteral("completedToggle"));
    m_completedToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_completedToggle->setText(QStringLiteral("已完成任务（0）"));
    m_completedToggle->setCheckable(true);
    m_completedToggle->setChecked(false);
    m_completedToggle->setArrowType(Qt::RightArrow);
    taskLayout->addWidget(m_completedToggle, 0, Qt::AlignLeft);

    m_completedTable = new QTableWidget(0, 9, taskPage);
    m_completedTable->setObjectName(QStringLiteral("completedTaskTable"));
    m_completedTable->setHorizontalHeaderLabels({ QStringLiteral("任务名称"), QStringLiteral("科目"),
        QStringLiteral("象限 / 优先级"), QStringLiteral("预计耗时"), QStringLiteral("可开始时间"),
        QStringLiteral("截止时间"), QStringLiteral("状态"), QStringLiteral("实际投入"), QStringLiteral("创建时间") });
    m_completedTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_completedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_completedTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_completedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_completedTable->setShowGrid(false);
    m_completedTable->verticalHeader()->setVisible(false);
    m_completedTable->setMaximumHeight(190);
    m_completedTable->hide();
    taskLayout->addWidget(m_completedTable);
    connect(m_completedToggle, &QToolButton::toggled, this, [this](bool open) {
        m_completedToggle->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
        m_completedTable->setVisible(open);
    });
    connect(m_table, &QTableWidget::currentCellChanged, this,
            [this](int row) { if (row >= 0) m_selectedTable = m_table; });
    connect(m_completedTable, &QTableWidget::currentCellChanged, this,
            [this](int row) { if (row >= 0) m_selectedTable = m_completedTable; });

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("cardTitle"));
    taskLayout->addWidget(m_summary);

    auto* hint = new QLabel(
        QStringLiteral("四象限由「重要」「紧急」两个独立选项决定，系统自动归类；"
                       "四象限用于任务分类，排序时可结合真实 DDL 查看先后顺序。"), this);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);
    taskLayout->addWidget(hint);

    auto* routinePage = new RoutineTaskWidget(m_ctx, tabs);
    tabs->addTab(overviewPage, QStringLiteral("待办总览"));
    tabs->addTab(taskPage, QStringLiteral("普通任务"));
    tabs->addTab(routinePage, QStringLiteral("长期任务"));
    root->addWidget(tabs, 1);
    connect(m_overviewSort, &QComboBox::currentIndexChanged, this, [this] { refreshOverview(); });
    connect(tabs, &QTabWidget::currentChanged, this, [this, routinePage](int index) {
        if (index == 0) refreshOverview();
        if (index == 2) routinePage->refresh();
    });
    connect(tabs, &QTabWidget::currentChanged, this, [routinePage](int index) { if (index == 2) routinePage->refresh(); });

    connect(addButton, &QPushButton::clicked, this, &TaskWidget::onAdd);
    connect(editButton, &QPushButton::clicked, this, &TaskWidget::onEdit);
    connect(deleteButton, &QPushButton::clicked, this, &TaskWidget::onDelete);
    connect(detailButton, &QPushButton::clicked, this, &TaskWidget::onDetails);
    connect(completeButton, &QPushButton::clicked, this, &TaskWidget::onMarkCompleted);
    connect(m_table, &QTableWidget::doubleClicked, this, [this]() { onEdit(); });
    connect(m_completedTable, &QTableWidget::doubleClicked, this, [this]() { onEdit(); });
    for (QComboBox* combo : { m_subjectFilter, m_quadrantFilter, m_statusFilter, m_sortCombo })
        connect(combo, &QComboBox::currentIndexChanged, this, &TaskWidget::onFiltersChanged);
}

void TaskWidget::reloadSubjectFilter()
{
    const QString selected = m_subjectFilter->currentIndex() > 0
                                 ? m_subjectFilter->currentText() : QString();
    QSignalBlocker blocker(m_subjectFilter);
    m_subjectFilter->clear();
    m_subjectFilter->addItem(QStringLiteral("全部科目"));
    if (m_ctx && m_ctx->taskManager) {
        QStringList subjects;
        for (const Task& t : m_ctx->taskManager->all()) {
            if (!t.subject().isEmpty() && !subjects.contains(t.subject()))
                subjects.append(t.subject());
        }
        subjects.sort();
        m_subjectFilter->addItems(subjects);
    }
    if (!selected.isEmpty()) {
        const int index = m_subjectFilter->findText(selected);
        m_subjectFilter->setCurrentIndex(index >= 0 ? index : 0);
    }
}

QList<Task> TaskWidget::visibleTasks() const
{
    return visibleTasks(false);
}

QList<Task> TaskWidget::visibleTasks(bool completedGroup) const
{
    if (!m_ctx || !m_ctx->taskManager)
        return QList<Task>();
    const QList<Task> ordered = (m_sortCombo->currentIndex() == 1)
                                    ? m_ctx->taskManager->sortedByDeadline()
                                    : m_ctx->taskManager->sortedByPriority();
    const QString subject = m_subjectFilter->currentIndex() > 0
                                ? m_subjectFilter->currentText() : QString();
    const int quadrantIndex = m_quadrantFilter->currentIndex();   // 0 = 全部
    const int statusIndex = m_statusFilter->currentIndex();       // 0 = 全部

    QList<Task> result;
    for (const Task& t : ordered) {
        if ((t.status() == TaskStatus::Completed) != completedGroup)
            continue;
        if (!subject.isEmpty() && t.subject() != subject)
            continue;
        if (quadrantIndex > 0 && static_cast<int>(t.quadrant()) != quadrantIndex)
            continue;
        if (statusIndex > 0 && static_cast<int>(t.status()) != statusIndex - 1)
            continue;
        result.append(t);
    }
    return result;
}

QString TaskWidget::selectedId() const
{
    QTableWidget* table = m_selectedTable ? m_selectedTable : m_table;
    const int row = table->currentRow();
    if (row < 0 || !table->item(row, 0))
        return QString();
    return table->item(row, 0)->data(Qt::UserRole).toString();
}

void TaskWidget::refresh()
{
    reloadSubjectFilter();
    const QList<Task> tasks = visibleTasks();
    const QList<Task> completedTasks = visibleTasks(true);
    const auto fillTasks = [this](QTableWidget* table, const QList<Task>& items) {
    table->setRowCount(items.size());
    QList<QTableWidgetItem*> rowItems;
    for (int i = 0; i < items.size(); ++i) {
        const Task& t = items.at(i);
        auto* nameItem = new QTableWidgetItem(t.name());
        nameItem->setData(Qt::UserRole, t.id());
        auto* subjectItem = new QTableWidgetItem(t.subject());
        auto* quadrantItem = new QTableWidgetItem(quadrantText(t.quadrant()));
        auto* durationItem = new QTableWidgetItem(durationRangeText(t));
        auto* availableItem = new QTableWidgetItem(
            t.availableFrom().isValid() ? t.availableFrom().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                        : QStringLiteral("随时"));
        auto* deadlineItem = new QTableWidgetItem(
            t.deadline().isValid() ? t.deadline().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                   : QStringLiteral("—"));
        auto* statusItem = new QTableWidgetItem(statusText(t.status()));
        auto* actualItem = new QTableWidgetItem(QStringLiteral("%1 分钟").arg(t.completedDuration()));
        auto* createdItem = new QTableWidgetItem(
            t.createdAt().isValid() ? t.createdAt().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                    : QStringLiteral("—"));
        quadrantItem->setForeground(QColor(quadrantColor(t.quadrant())));
        if (t.status() == TaskStatus::Completed)
            statusItem->setForeground(QColor(QStringLiteral("#059669")));

        const QColor rowBackground(i % 2 == 0 ? QStringLiteral("#ffffff") : QStringLiteral("#f8fafb"));
        quadrantItem->setBackground(QColor(quadrantBackground(t.quadrant())));
        QFont nameFont = nameItem->font();
        nameFont.setBold(true);
        nameItem->setFont(nameFont);
        rowItems = { nameItem, subjectItem, quadrantItem, durationItem, availableItem,
                     deadlineItem, statusItem, actualItem, createdItem };
        for (int col = 0; col < rowItems.size(); ++col) {
            if (col != 2)
                rowItems.at(col)->setBackground(rowBackground);
            table->setItem(i, col, rowItems.at(col));
        }
        table->setRowHeight(i, 42);
    }};
    fillTasks(m_table, tasks);
    fillTasks(m_completedTable, completedTasks);
    m_completedToggle->setText(QStringLiteral("已完成任务（%1）").arg(completedTasks.size()));

    int counts[4] = { 0, 0, 0, 0 };
    int completed = 0;
    if (m_ctx && m_ctx->taskManager) {
        for (const Task& t : m_ctx->taskManager->all()) {
            counts[static_cast<int>(t.quadrant()) - 1]++;
            if (t.status() == TaskStatus::Completed)
                completed++;
        }
    }
    m_summary->setText(QStringLiteral("任务总数 %1  |  当前显示 %2  |  P1 %3 / P2 %4 / P3 %5 / P4 %6  |  已完成 %7")
                           .arg(m_ctx && m_ctx->taskManager ? m_ctx->taskManager->all().size() : 0)
                           .arg(tasks.size() + completedTasks.size())
                           .arg(counts[0]).arg(counts[1]).arg(counts[2]).arg(counts[3])
                           .arg(completed));
    refreshOverview();
}

void TaskWidget::refreshOverview()
{
    if (!m_overviewSplitter) return;
    struct Row {
        QString type, name, quadrant, dueText, plan;
        QString structureId;
        int priority = 4;
        QDateTime due;
        bool parent = false;
    };
    const auto makeRow = [](const QString& type, const QString& name, int priority,
                            const QDateTime& due, const QString& plan,
                            bool parent = false, const QString& structureId = QString()) {
        Row row;
        row.type = type; row.name = name; row.priority = priority;
        row.quadrant = quadrantTextForPriority(priority);
        row.due = due;
        row.dueText = due.isValid() ? due.toString(QStringLiteral("yyyy-MM-dd HH:mm")) : QStringLiteral("—");
        row.plan = plan; row.parent = parent; row.structureId = structureId;
        return row;
    };
    for (int category = 0; category < 2; ++category) {
    QList<Row> pinned;
    QList<QList<Row>> groups;
    if (m_ctx && m_ctx->routineTaskManager) {
        for (const RoutineTask& routine : m_ctx->routineTaskManager->all()) {
            if (!routine.enabled() || static_cast<int>(routine.category()) != category) continue;
            const int priority = routine.isImportant() ? (routine.isUrgent() ? 1 : 2)
                                                       : (routine.isUrgent() ? 3 : 4);
            const QDateTime due = routine.deadline();
            if (!routine.isStructured()) {
                const QString plan = routine.fixedTime()
                    ? QStringLiteral("固定时间 · %1–%2")
                          .arg(routine.startTime().toString(QStringLiteral("HH:mm")), routine.endTime().toString(QStringLiteral("HH:mm")))
                    : QStringLiteral("周期 · 每周 %1 次 · %2 分钟/次")
                          .arg(routine.weeklyFrequency()).arg(routine.durationMinutes());
                pinned.append(makeRow(routine.fixedTime() ? QStringLiteral("固定长期任务") : QStringLiteral("周期任务"),
                                      routine.name(), priority, due, plan));
                continue;
            }
            QList<RoutineSubtask> pending;
            for (const RoutineSubtask& subtask : routine.subtasks()) {
                bool completed = false;
                if (m_ctx->studyRecordManager) {
                    for (const StudyRecord& record : m_ctx->studyRecordManager->all()) {
                        if (record.routineTaskId() == routine.id()
                            && record.routineSubtaskId() == subtask.id && record.isCompleted()) {
                            completed = true;
                            break;
                        }
                    }
                }
                if (!completed) pending.append(subtask);
            }
            if (pending.isEmpty()) continue;
            QList<Row> group;
            group.append(makeRow(QStringLiteral("结构任务"), routine.name(), priority, due,
                                 QStringLiteral("%1 个未完成子任务").arg(pending.size()), true, routine.id()));
            for (const RoutineSubtask& subtask : pending)
                group.append(makeRow(QStringLiteral("子任务"), QStringLiteral("　↳ %1").arg(subtask.name), priority, due,
                                     QStringLiteral("%1 分钟").arg(subtask.durationMinutes), false, routine.id()));
            groups.append(group);
        }
    }
    if (m_ctx && m_ctx->taskManager) {
        for (const Task& task : m_ctx->taskManager->all()) {
            if (task.status() == TaskStatus::Completed || task.status() == TaskStatus::Cancelled
                || static_cast<int>(task.category()) != category) continue;
            QDateTime due = task.deadline();
            if (m_ctx->deadlineManager && !task.deadlineId().isEmpty()) {
                const Deadline linked = m_ctx->deadlineManager->findById(task.deadlineId());
                if (linked.due().isValid()) due = linked.due();
            }
            groups.append({makeRow(QStringLiteral("普通任务"), task.name(), static_cast<int>(task.quadrant()), due,
                                   durationRangeText(task))});
        }
    }
    const auto rowLess = [this](const Row& a, const Row& b) {
        if (m_overviewSort && m_overviewSort->currentIndex() == 1) {
            if (a.due.isValid() != b.due.isValid()) return a.due.isValid();
            if (a.due.isValid() && a.due != b.due) return a.due < b.due;
            if (a.priority != b.priority) return a.priority < b.priority;
        } else {
            if (a.priority != b.priority) return a.priority < b.priority;
            if (a.due.isValid() != b.due.isValid()) return a.due.isValid();
            if (a.due.isValid() && a.due != b.due) return a.due < b.due;
        }
        return a.name.localeAwareCompare(b.name) < 0;
    };
    std::stable_sort(pinned.begin(), pinned.end(), rowLess);
    std::stable_sort(groups.begin(), groups.end(), [&rowLess](const QList<Row>& a, const QList<Row>& b) {
        return rowLess(a.first(), b.first());
    });
    QList<Row> rows = pinned;
    for (const QList<Row>& group : groups) rows.append(group);
    QTableWidget* table = m_overviewTables[category];
    const bool showPinnedDivider = !pinned.isEmpty() && !groups.isEmpty();
    const int dividerRow = showPinnedDivider ? pinned.size() : -1;
    auto* dividerDelegate = static_cast<SectionDividerDelegate*>(table->itemDelegate());
    dividerDelegate->setDividerRow(dividerRow);
    table->setRowCount(rows.size());
    const char* const backgrounds[4] = {"#fef2f2", "#eff6ff", "#fffbeb", "#f3f4f6"};
    for (int i = 0; i < rows.size(); ++i) {
        const Row& row = rows.at(i);
        const QStringList values{row.type, row.name, row.quadrant, row.dueText, row.plan};
        const QColor rowBackground(i % 2 == 0 ? QStringLiteral("#ffffff") : QStringLiteral("#f8fafb"));
        for (int col = 0; col < values.size(); ++col) {
            auto* item = new QTableWidgetItem(values.at(col));
            item->setBackground(col == 2
                ? QColor(QString::fromLatin1(backgrounds[qBound(0, row.priority - 1, 3)]))
                : rowBackground);
            if (col == 2)
                item->setForeground(QColor(quadrantColorForPriority(row.priority)));
            if (row.parent) { QFont font = item->font(); font.setBold(true); item->setFont(font); }
            if (!row.structureId.isEmpty()) item->setData(kStructureIdRole, row.structureId);
            if (row.parent) {
                const bool expanded = m_expandedStructureIds.contains(row.structureId);
                if (col == 1) {
                    item->setData(kStructureParentRole, true);
                    item->setData(kStructureBaseNameRole, row.name);
                    item->setText(QStringLiteral("%1 %2")
                        .arg(expanded ? QStringLiteral("▼") : QStringLiteral("▶"), row.name));
                }
            }
            table->setItem(i, col, item);
        }
        table->setRowHeight(i, 42);
        if (!row.parent && !row.structureId.isEmpty())
            table->setRowHidden(i, !m_expandedStructureIds.contains(row.structureId));
    }
    table->viewport()->update();
    m_overviewGroups[category]->setTitle(QStringLiteral("%1（%2）")
        .arg(category == 0 ? QStringLiteral("学习") : QStringLiteral("生活"))
        .arg(rows.size()));
    }
}

void TaskWidget::onFiltersChanged()
{
    refresh();
}

void TaskWidget::onAdd()
{
    TaskEditDialog dialog(Task(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!m_ctx || !m_ctx->taskManager || !m_ctx->taskManager->add(dialog.task())) {
        QMessageBox::warning(this, QStringLiteral("无法添加任务"),
                             QStringLiteral("请检查任务名称与预计耗时区间（最小不能大于最大）。"));
        return;
    }
    refresh();
}

void TaskWidget::onEdit()
{
    const QString id = selectedId();
    if (id.isEmpty() || !m_ctx || !m_ctx->taskManager)
        return;
    const Task task = m_ctx->taskManager->findById(id);
    TaskEditDialog dialog(task, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (dialog.deleteRequested()) {
        onDelete();
        return;
    }
    if (!m_ctx->taskManager->update(dialog.task())) {
        QMessageBox::warning(this, QStringLiteral("无法保存任务"), QStringLiteral("任务数据不合法。"));
        return;
    }
    refresh();
}

void TaskWidget::onDelete()
{
    const QString id = selectedId();
    if (id.isEmpty() || !m_ctx || !m_ctx->taskManager)
        return;
    const Task task = m_ctx->taskManager->findById(id);
    const auto answer = QMessageBox::question(this, QStringLiteral("删除任务"),
        QStringLiteral("确定删除「%1」吗？").arg(task.name()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;
    m_ctx->taskManager->remove(id);
    refresh();
}

void TaskWidget::onDetails()
{
    const QString id = selectedId();
    if (id.isEmpty() || !m_ctx || !m_ctx->taskManager)
        return;
    const Task t = m_ctx->taskManager->findById(id);
    const QString text = QStringLiteral(
        "任务名称：%1\n所属科目：%2\n任务描述：%3\n"
        "四象限：%4（重要：%5，紧急：%6）\n"
        "预计耗时：%7\n可开始时间：%8\n截止时间：%9\n状态：%10\n"
        "实际投入：%11 分钟\n创建时间：%12\n关联 DDL：%13")
        .arg(t.name(), t.subject(),
             t.description().isEmpty() ? QStringLiteral("（无）") : t.description(),
             quadrantText(t.quadrant()),
             t.isImportant() ? QStringLiteral("是") : QStringLiteral("否"),
             t.isUrgent() ? QStringLiteral("是") : QStringLiteral("否"),
             durationRangeText(t),
             t.availableFrom().isValid() ? t.availableFrom().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                        : QStringLiteral("（随时）"),
             t.deadline().isValid() ? t.deadline().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                    : QStringLiteral("（未设置）"))
        .arg(statusText(t.status()))
        .arg(t.completedDuration())
        .arg(t.createdAt().isValid() ? t.createdAt().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                     : QStringLiteral("—"))
        .arg(t.deadlineId().isEmpty() ? QStringLiteral("（未关联）") : t.deadlineId());
    QMessageBox::information(this, QStringLiteral("任务详情"), text);
}

void TaskWidget::onMarkCompleted()
{
    const QString id = selectedId();
    if (id.isEmpty() || !m_ctx || !m_ctx->taskManager)
        return;
    const Task task = m_ctx->taskManager->findById(id);
    bool accepted = false;
    const int minutes = QInputDialog::getInt(this, QStringLiteral("标记完成"),
        QStringLiteral("「%1」实际投入时间（分钟）：").arg(task.name()),
        task.maxEstimatedDuration(), 0, 100000, 5, &accepted);
    if (!accepted)
        return;
    m_ctx->taskManager->markCompleted(id, minutes);
    refresh();
}
