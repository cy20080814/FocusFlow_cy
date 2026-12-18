#include "ui/DailyReviewWidget.h"

#include <algorithm>

#include <QAbstractItemView>
#include <QDateEdit>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QSet>

#include "managers/ScheduleManager.h"
#include "managers/StatisticsManager.h"
#include "managers/StudyRecordManager.h"
#include "managers/TaskManager.h"
#include "managers/DeadlineManager.h"
#include "managers/RoutineTaskManager.h"
#include "models/StudyRecord.h"
#include "services/AppContext.h"

namespace {

QString minutesText(int minutes)
{
    if (minutes < 60)
        return QStringLiteral("%1 分钟").arg(minutes);
    const int h = minutes / 60;
    const int m = minutes % 60;
    return m == 0 ? QStringLiteral("%1 小时").arg(h)
                  : QStringLiteral("%1 小时 %2 分钟").arg(h).arg(m);
}

QColor statusColor(RecordStatus status)
{
    switch (status) {
    case RecordStatus::Completed:          return QColor(0x05, 0x96, 0x69);
    case RecordStatus::PartiallyCompleted: return QColor(0xd9, 0x77, 0x06);
    case RecordStatus::NotStarted:         return QColor(0x9c, 0xa3, 0xaf);
    }
    return QColor(0x9c, 0xa3, 0xaf);
}

} // namespace

DailyReviewWidget::DailyReviewWidget(AppContext* ctx, QWidget* parent)
    : QWidget(parent)
    , m_ctx(ctx)
    , m_date(QDate::currentDate())
{
    buildUi();
    refresh();
}

void DailyReviewWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    auto* titleRow = new QHBoxLayout();
    auto* title = new QLabel(QStringLiteral("每日复盘 Daily Review"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch(1);

    auto* prev = new QPushButton(QStringLiteral("◀ 前一天"), this);
    prev->setObjectName(QStringLiteral("prevDayButton"));
    m_dateEdit = new QDateEdit(m_date, this);
    m_dateEdit->setObjectName(QStringLiteral("reviewDateEdit"));
    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    auto* next = new QPushButton(QStringLiteral("后一天 ▶"), this);
    next->setObjectName(QStringLiteral("nextDayButton"));
    auto* today = new QPushButton(QStringLiteral("今天"), this);
    today->setObjectName(QStringLiteral("todayButton"));
    titleRow->addWidget(prev);
    titleRow->addWidget(m_dateEdit);
    titleRow->addWidget(next);
    titleRow->addWidget(today);
    m_freeTimeLabel = new QLabel(this);
    m_freeTimeLabel->setObjectName(QStringLiteral("dailyFreeTime"));
    titleRow->addSpacing(12);
    titleRow->addWidget(m_freeTimeLabel);
    root->addLayout(titleRow);

    // 统计卡片（参考首页示意图的大数字卡片）
    auto* statsRow = new QHBoxLayout();
    statsRow->setSpacing(10);
    const QStringList captions = {
        QStringLiteral("今日完成任务数"), QStringLiteral("今日计划学习时长"),
        QStringLiteral("今日实际学习时长"), QStringLiteral("未完成任务数"),
        QStringLiteral("计划完成率"), QStringLiteral("记录条数")
    };
    const QStringList names = {
        QStringLiteral("statCompleted"), QStringLiteral("statPlannedMinutes"),
        QStringLiteral("statActualMinutes"), QStringLiteral("statNotStarted"),
        QStringLiteral("statRate"), QStringLiteral("statRecords")
    };
    for (int i = 0; i < captions.size(); ++i) {
        auto* card = new QFrame(this);
        card->setObjectName(QStringLiteral("statCard"));
        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(14, 10, 14, 10);
        lay->setSpacing(2);
        auto* value = new QLabel(QStringLiteral("—"), card);
        value->setObjectName(names.at(i));
        QFont f = value->font();
        f.setPointSize(f.pointSize() + 9);
        f.setBold(true);
        value->setFont(f);
        auto* cap = new QLabel(captions.at(i), card);
        cap->setObjectName(QStringLiteral("hint"));
        lay->addWidget(value);
        lay->addWidget(cap);
        m_statValues.append(value);
        statsRow->addWidget(card, 1);
    }
    root->addLayout(statsRow);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setObjectName(QStringLiteral("dailyProgressBar"));
    m_progressBar->setRange(0, 100);
    m_progressBar->setTextVisible(true);
    m_progressBar->setFixedHeight(18);
    root->addWidget(m_progressBar);

    m_statsText = new QLabel(this);
    m_statsText->setObjectName(QStringLiteral("dailyStatsText"));
    m_statsText->setWordWrap(true);
    root->addWidget(m_statsText);

    auto* zones = new QHBoxLayout();
    zones->setSpacing(12);
    auto makeZone = [this, zones](const QString& titleText, QTableWidget** table,
                                  const QStringList& headers, bool done) {
        auto* panel = new QFrame(this);
        panel->setObjectName(QStringLiteral("card"));
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(8);
        auto* header = new QHBoxLayout();
        auto* title = new QLabel(titleText, panel);
        title->setObjectName(QStringLiteral("cardTitle"));
        header->addWidget(title);
        header->addStretch(1);
        auto* addTodo = new QPushButton(done ? QStringLiteral("+ 添加任务并标记完成")
                                             : QStringLiteral("+ 添加已设置任务"), panel);
        addTodo->setObjectName(QStringLiteral("primaryButton"));
        header->addWidget(addTodo);
        if (done) {
            auto* addOff = new QPushButton(QStringLiteral("计划外活动"), panel);
            header->addWidget(addOff);
            connect(addOff, &QPushButton::clicked, this, [this] { addRecord(RecordEditDialog::Mode::OffPlanActivity); });
        }
        auto* actionEdit = new QPushButton(done ? QStringLiteral("复盘选中项") : QStringLiteral("编辑待办"), panel);
        auto* actionRemove = new QPushButton(QStringLiteral("移除"), panel);
        header->addWidget(actionEdit);
        header->addWidget(actionRemove);
        layout->addLayout(header);
        *table = new QTableWidget(0, headers.size(), panel);
        (*table)->setHorizontalHeaderLabels(headers);
        if (done) {
            (*table)->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        } else {
            (*table)->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
            (*table)->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
            (*table)->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
            (*table)->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
            (*table)->setWordWrap(true);
        }
        (*table)->setSelectionBehavior(QAbstractItemView::SelectRows);
        (*table)->setSelectionMode(QAbstractItemView::SingleSelection);
        (*table)->setEditTriggers(QAbstractItemView::NoEditTriggers);
        (*table)->setAlternatingRowColors(false);
        (*table)->setShowGrid(false);
        (*table)->verticalHeader()->setVisible(false);
        layout->addWidget(*table, 1);
        connect(addTodo, &QPushButton::clicked, this, [this, done] { addConfiguredTask(done); });
        connect(actionEdit, &QPushButton::clicked, this, [this, table] { editSelected(*table); });
        connect(actionRemove, &QPushButton::clicked, this, [this, table] { removeSelected(*table); });
        connect(*table, &QTableWidget::doubleClicked, this, [this, table] { editSelected(*table); });
        zones->addWidget(panel, done ? 2 : 3);
    };
    makeZone(QStringLiteral("待办 To-do"), &m_todoTable,
             {QStringLiteral("任务"), QStringLiteral("计划时长"), QStringLiteral("象限 / DDL"), QStringLiteral("状态")}, false);
    makeZone(QStringLiteral("完成复盘 Done"), &m_doneTable,
             {QStringLiteral("时间"), QStringLiteral("计划任务"), QStringLiteral("实际完成情况"), QStringLiteral("状态"), QStringLiteral("实际时长"), QStringLiteral("来源")}, true);
    root->addLayout(zones, 2);

    // 每日简短总结
    auto* noteTitle = new QLabel(QStringLiteral("每日简短总结（今日个人备注）"), this);
    noteTitle->setObjectName(QStringLiteral("cardTitle"));
    root->addWidget(noteTitle);
    m_noteEdit = new QPlainTextEdit(this);
    m_noteEdit->setObjectName(QStringLiteral("dailyNoteEdit"));
    m_noteEdit->setFixedHeight(58);
    m_noteEdit->setPlaceholderText(QStringLiteral("记录今天的收获、问题与调整……"));
    root->addWidget(m_noteEdit);
    auto* noteRow = new QHBoxLayout();
    auto* saveNoteBtn = new QPushButton(QStringLiteral("保存总结"), this);
    saveNoteBtn->setObjectName(QStringLiteral("saveNoteButton"));
    m_noteStatus = new QLabel(this);
    m_noteStatus->setObjectName(QStringLiteral("noteStatus"));
    noteRow->addWidget(saveNoteBtn);
    noteRow->addWidget(m_noteStatus);
    noteRow->addStretch(1);
    root->addLayout(noteRow);

    auto* hint = new QLabel(
        QStringLiteral("系统严格区分「计划做了什么」与「实际做了什么」：任务被安排进日程不会自动视为完成，需在此记录实际执行情况。"),
        this);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    connect(prev, &QPushButton::clicked, this, [this] { setDate(m_date.addDays(-1)); });
    connect(next, &QPushButton::clicked, this, [this] { setDate(m_date.addDays(1)); });
    connect(today, &QPushButton::clicked, this, [this] { setDate(QDate::currentDate()); });
    connect(m_dateEdit, &QDateEdit::dateChanged, this, [this](QDate d) { setDate(d); });
    connect(saveNoteBtn, &QPushButton::clicked, this, [this] { saveNote(); });
}

void DailyReviewWidget::setDate(QDate date)
{
    if (!date.isValid() || date == m_date)
        return;
    m_date = date;
    if (m_dateEdit->date() != date)
        m_dateEdit->setDate(date);
    refresh();
}

void DailyReviewWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();      // 跨页同步任务与日程变更，并补齐当日计划记录
}

void DailyReviewWidget::refresh()
{
    if (m_ctx && m_ctx->studyRecordManager && m_ctx->scheduleManager) {
        // 进入或切换日期时补齐已有日程与固定长期任务；已存在的执行记录不会被覆盖。
        m_ctx->studyRecordManager->syncPlannedRecords(m_date, m_ctx->scheduleManager->all());
        if (m_ctx->routineTaskManager)
            m_ctx->studyRecordManager->syncFixedRoutineRecords(
                m_date, m_ctx->routineTaskManager->all());
    }
    refreshStats();
    refreshTable();
    loadNote();
}

void DailyReviewWidget::refreshStats()
{
    const DailyStats s = (m_ctx && m_ctx->statisticsManager)
                             ? m_ctx->statisticsManager->dailyStats(m_date) : DailyStats();
    const int recordCount = (m_ctx && m_ctx->studyRecordManager)
                                ? m_ctx->studyRecordManager->onDate(m_date).size() : 0;
    const QStringList values = {
        QString::number(s.completedCount),
        minutesText(s.plannedMinutes),
        minutesText(s.actualMinutes),
        QString::number(s.notStartedCount),
        QStringLiteral("%1%").arg(int(s.completionRate * 100 + 0.5)),
        QString::number(recordCount)
    };
    for (int i = 0; i < m_statValues.size() && i < values.size(); ++i)
        m_statValues.at(i)->setText(values.at(i));
    int freeMinutes = 0;
    if (m_ctx) for (const TimeSlot& slot : m_ctx->freeSlotsOnDate(m_date))
        freeMinutes += slot.minutes();
    if (m_freeTimeLabel)
        m_freeTimeLabel->setText(QStringLiteral("当日空闲时长：%1").arg(minutesText(freeMinutes)));
    const int pct = qBound(0, int(s.completionRate * 100 + 0.5), 100);
    m_progressBar->setValue(pct);
    m_progressBar->setFormat(QStringLiteral("计划完成率 %1%").arg(pct));
    m_statsText->setText(
        QStringLiteral("%1：已完成 %2 项，部分完成 %3 项，未完成 %4 项；计划 %5，实际投入 %6。")
            .arg(m_date.toString(QStringLiteral("yyyy-MM-dd")))
            .arg(s.completedCount)
            .arg(s.partialCount)
            .arg(s.notStartedCount)
            .arg(minutesText(s.plannedMinutes))
            .arg(minutesText(s.actualMinutes)));
}

void DailyReviewWidget::refreshTable()
{
    m_todoTable->setRowCount(0);
    m_doneTable->setRowCount(0);
    if (!m_ctx || !m_ctx->studyRecordManager) return;
    const QList<StudyRecord> records = m_ctx->studyRecordManager->onDate(m_date);
    QList<StudyRecord> todoRecords;
    QList<StudyRecord> doneRecords;
    for (const StudyRecord& record : records) {
        // 部分完成仍属待办；只有完全完成的记录进入 Done。
        if (record.status() == RecordStatus::Completed) doneRecords.append(record);
        else todoRecords.append(record);
    }
    const auto byTime = [](const StudyRecord& a, const StudyRecord& b) {
        const QTime ta = a.startTime().isValid() ? a.startTime() : QTime(23, 59);
        const QTime tb = b.startTime().isValid() ? b.startTime() : QTime(23, 59);
        return ta < tb;
    };
    struct TodoOrder { int quadrant = 5; QDateTime deadline; };
    const auto orderFor = [this](const StudyRecord& record) {
        TodoOrder order;
        if (!m_ctx) return order;
        if (!record.taskId().isEmpty() && m_ctx->taskManager) {
            const Task task = m_ctx->taskManager->findById(record.taskId());
            if (!task.id().isEmpty()) {
                order.quadrant = static_cast<int>(task.quadrant());
                order.deadline = task.deadline();
                if (!order.deadline.isValid() && m_ctx->deadlineManager && !task.deadlineId().isEmpty())
                    order.deadline = m_ctx->deadlineManager->findById(task.deadlineId()).due();
                return order;
            }
        }
        if (!record.routineTaskId().isEmpty() && m_ctx->routineTaskManager) {
            const RoutineTask routine = m_ctx->routineTaskManager->findById(record.routineTaskId());
            if (!routine.id().isEmpty()) {
                order.quadrant = routine.isImportant() ? (routine.isUrgent() ? 1 : 2)
                                                       : (routine.isUrgent() ? 3 : 4);
                order.deadline = routine.deadline();
            }
        }
        return order;
    };
    const auto todoOrder = [&orderFor](const StudyRecord& a, const StudyRecord& b) {
        const TodoOrder oa = orderFor(a);
        const TodoOrder ob = orderFor(b);
        // 象限优先，其次有效 DDL 由早到晚；无 DDL 的任务排在同象限末尾。
        if (oa.quadrant != ob.quadrant) return oa.quadrant < ob.quadrant;
        if (oa.deadline.isValid() != ob.deadline.isValid()) return oa.deadline.isValid();
        if (oa.deadline.isValid() && oa.deadline != ob.deadline) return oa.deadline < ob.deadline;
        return a.plannedTask().localeAwareCompare(b.plannedTask()) < 0;
    };
    std::sort(todoRecords.begin(), todoRecords.end(), todoOrder);
    std::sort(doneRecords.begin(), doneRecords.end(), byTime);
    m_todoTable->setRowCount(todoRecords.size());
    for (int i = 0; i < todoRecords.size(); ++i) {
        const StudyRecord& r = todoRecords.at(i);
        const TodoOrder order = orderFor(r);
        const QStringList quadrantNames = {
            QStringLiteral("第一象限"), QStringLiteral("第二象限"),
            QStringLiteral("第三象限"), QStringLiteral("第四象限")
        };
        const QStringList quadrantColors = {
            QStringLiteral("#dc2626"), QStringLiteral("#2563eb"),
            QStringLiteral("#d97706"), QStringLiteral("#6b7280")
        };
        const QString priorityText = order.quadrant >= 1 && order.quadrant <= 4
            ? quadrantNames.at(order.quadrant - 1) : QStringLiteral("未分类");
        const QString dueText = order.deadline.isValid()
            ? QStringLiteral("DDL %1").arg(order.deadline.toString(QStringLiteral("yyyy-MM-dd HH:mm")))
            : QStringLiteral("无 DDL");
        const QStringList cells = {
            r.plannedTask().isEmpty() ? QStringLiteral("待办任务") : r.plannedTask(),
            r.plannedDuration() > 0 ? minutesText(r.plannedDuration()) : QStringLiteral("未设置"),
            priorityText + QStringLiteral(" · ") + dueText,
            StudyRecord::statusText(r.status())
        };
        for (int c = 0; c < cells.size(); ++c) {
            auto* item = new QTableWidgetItem(cells.at(c));
            if (c == 0) item->setData(Qt::UserRole, r.id());
            if (c == 2 && order.quadrant >= 1 && order.quadrant <= 4)
                item->setForeground(QColor(quadrantColors.at(order.quadrant - 1)));
            if (c == 3) item->setForeground(statusColor(r.status()));
            m_todoTable->setItem(i, c, item);
        }
    }
    m_doneTable->setRowCount(doneRecords.size());
    for (int i = 0; i < doneRecords.size(); ++i) {
        const StudyRecord& r = doneRecords.at(i);
        const QStringList cells = {
            r.timeRangeText().isEmpty() ? QStringLiteral("—") : r.timeRangeText(),
            r.plannedTask().isEmpty() ? QStringLiteral("—") : r.plannedTask(),
            r.actualContent().isEmpty() ? QStringLiteral("—") : r.actualContent(),
            StudyRecord::statusText(r.status()),
            r.actualDuration() > 0 ? QStringLiteral("%1 分钟").arg(r.actualDuration())
                                   : QStringLiteral("—"),
            StudyRecord::originText(r.origin())
        };
        for (int c = 0; c < cells.size(); ++c) {
            auto* item = new QTableWidgetItem(cells.at(c));
            if (c == 0)
                item->setData(Qt::UserRole, r.id());
            if (c == 3)
                item->setForeground(statusColor(r.status()));
            m_doneTable->setItem(i, c, item);
        }
    }
    m_todoTable->resizeRowsToContents();
    m_doneTable->resizeRowsToContents();
}

void DailyReviewWidget::loadNote()
{
    if (!m_noteEdit)
        return;
    const QString note = (m_ctx && m_ctx->studyRecordManager)
                             ? m_ctx->studyRecordManager->dailyNote(m_date) : QString();
    if (m_noteEdit->toPlainText() != note)
        m_noteEdit->setPlainText(note);
    if (m_noteStatus)
        m_noteStatus->clear();
}

QStringList DailyReviewWidget::subjectOptions() const
{
    QStringList result;
    if (m_ctx && m_ctx->taskManager) {
        for (const Task& t : m_ctx->taskManager->all())
            if (!t.subject().trimmed().isEmpty() && !result.contains(t.subject()))
                result.append(t.subject());
    }
    if (m_ctx && m_ctx->studyRecordManager) {
        for (const StudyRecord& r : m_ctx->studyRecordManager->all())
            if (!r.subject().trimmed().isEmpty() && !result.contains(r.subject()))
                result.append(r.subject());
    }
    std::sort(result.begin(), result.end());
    return result;
}

QString DailyReviewWidget::selectedRecordId(const QTableWidget* table) const
{
    if (!table) return QString();
    const int row = table->currentRow();
    if (row < 0 || row >= table->rowCount())
        return QString();
    return table->item(row, 0)->data(Qt::UserRole).toString();
}

void DailyReviewWidget::editSelected(QTableWidget* table)
{
    if (!m_ctx || !m_ctx->studyRecordManager)
        return;
    const QString id = selectedRecordId(table);
    if (id.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选中记录"),
                                 QStringLiteral("请先在对应区域选中一行。"));
        return;
    }
    const StudyRecord r = m_ctx->studyRecordManager->findById(id);
    RecordEditDialog dialog(m_date, this);
    dialog.setSubjects(subjectOptions());
    dialog.setMode(RecordEditDialog::Mode::Edit);
    dialog.setRecord(r);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (dialog.deleted()) {
        m_ctx->studyRecordManager->remove(id);
    } else {
        const StudyRecord updated = dialog.record();
        m_ctx->studyRecordManager->update(updated);
        // 复盘状态同步回普通任务：只有完全完成才归档，部分完成保持进行中。
        if (!updated.taskId().isEmpty() && m_ctx->taskManager) {
            Task task = m_ctx->taskManager->findById(updated.taskId());
            if (!task.id().isEmpty()) {
                if (updated.status() == RecordStatus::Completed) {
                    m_ctx->taskManager->markCompleted(task.id(), updated.actualDuration());
                } else {
                    task.setStatus(updated.status() == RecordStatus::PartiallyCompleted
                                        ? TaskStatus::InProgress : TaskStatus::Pending);
                    m_ctx->taskManager->update(task);
                }
            }
        }
    }
    refresh();
}

void DailyReviewWidget::addRecord(RecordEditDialog::Mode mode)
{
    if (!m_ctx || !m_ctx->studyRecordManager)
        return;
    RecordEditDialog dialog(m_date, this);
    dialog.setSubjects(subjectOptions());
    dialog.setMode(mode);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_ctx->studyRecordManager->add(dialog.record());
    refresh();
}

void DailyReviewWidget::addConfiguredTask(bool markCompleted)
{
    if (!m_ctx || !m_ctx->studyRecordManager) return;
    struct Candidate { QString label; StudyRecord record; };
    QList<Candidate> candidates;
    QStringList labels;
    const QList<StudyRecord> todayRecords = m_ctx->studyRecordManager->onDate(m_date);
    QSet<QString> existingTaskIds;
    QSet<QString> existingRoutineKeys;
    for (const StudyRecord& record : todayRecords) {
        if (!record.taskId().isEmpty()) existingTaskIds.insert(record.taskId());
        if (!record.routineTaskId().isEmpty()) {
            existingRoutineKeys.insert(record.routineTaskId() + QLatin1Char('|') + record.routineSubtaskId());
        }
    }
    const auto addCandidate = [&candidates, &labels](const QString& label, const StudyRecord& record) {
        candidates.append({label, record});
        labels.append(label);
    };
    if (markCompleted) for (const StudyRecord& record : todayRecords) {
        if (record.status() == RecordStatus::Completed) continue;
        const QString label = QStringLiteral("[今日待办] %1").arg(record.plannedTask());
        addCandidate(label, record);
    }
    if (m_ctx->taskManager) {
        for (const Task& task : m_ctx->taskManager->all()) {
            if (task.status() == TaskStatus::Completed || task.status() == TaskStatus::Cancelled
                || existingTaskIds.contains(task.id())) continue;
            StudyRecord record;
            record.setDate(m_date);
            record.setTaskId(task.id());
            record.setPlannedTask(task.name());
            record.setPlannedDuration(task.maxEstimatedDuration());
            record.setSubject(task.subject());
            record.setOrigin(RecordOrigin::Planned);
            record.setStatus(RecordStatus::NotStarted);
            addCandidate(QStringLiteral("[普通任务 P%1] %2").arg(task.priority()).arg(task.name()), record);
        }
    }
    if (m_ctx->routineTaskManager) {
        for (const RoutineTask& routine : m_ctx->routineTaskManager->all()) {
            if (!routine.enabled()) continue;
            if (routine.isStructured()) {
                for (const RoutineSubtask& subtask : routine.subtasks()) {
                    bool completed = false;
                    for (const StudyRecord& record : m_ctx->studyRecordManager->all())
                        if (record.routineTaskId() == routine.id() && record.routineSubtaskId() == subtask.id && record.isCompleted()) {
                            completed = true; break;
                        }
                    const QString routineKey = routine.id() + QLatin1Char('|') + subtask.id;
                    if (completed || existingRoutineKeys.contains(routineKey)) continue;
                    StudyRecord record;
                    record.setDate(m_date);
                    record.setRoutineTaskId(routine.id());
                    record.setRoutineSubtaskId(subtask.id);
                    record.setPlannedTask(routine.name() + QStringLiteral(" · ") + subtask.name);
                    record.setPlannedDuration(subtask.durationMinutes);
                    record.setOrigin(RecordOrigin::Planned);
                    record.setStatus(RecordStatus::NotStarted);
                    addCandidate(QStringLiteral("[结构子任务] %1 · %2").arg(routine.name(), subtask.name), record);
                }
                continue;
            }
            if (existingRoutineKeys.contains(routine.id() + QLatin1Char('|'))) continue;
            if (routine.fixedTime()) {
                if (!routine.occursOn(m_date.dayOfWeek())) continue;
                StudyRecord record;
                record.setDate(m_date);
                record.setStartTime(routine.startTime());
                record.setEndTime(routine.endTime());
                record.setRoutineTaskId(routine.id());
                record.setPlannedTask(routine.name());
                record.setPlannedDuration(routine.startTime().secsTo(routine.endTime()) / 60);
                record.setOrigin(RecordOrigin::Planned);
                record.setStatus(RecordStatus::NotStarted);
                addCandidate(QStringLiteral("[固定长期任务] %1").arg(routine.name()), record);
            } else {
                const QDate weekStart = m_date.addDays(1 - m_date.dayOfWeek());
                const QDate weekEnd = weekStart.addDays(6);
                QSet<QString> occurrences;
                if (m_ctx->scheduleManager) for (const ScheduleItem& item : m_ctx->scheduleManager->all())
                    if (item.routineTaskId == routine.id() && item.confirmed
                        && item.begin.date() >= weekStart && item.begin.date() <= weekEnd) occurrences.insert(item.id);
                for (const StudyRecord& record : m_ctx->studyRecordManager->all())
                    if (record.routineTaskId() == routine.id() && record.isCompleted()
                        && record.date() >= weekStart && record.date() <= weekEnd)
                        occurrences.insert(record.scheduleId().isEmpty() ? QStringLiteral("record:%1").arg(record.id()) : record.scheduleId());
                if (occurrences.size() >= routine.weeklyFrequency()) continue;
                StudyRecord record;
                record.setDate(m_date);
                record.setRoutineTaskId(routine.id());
                record.setPlannedTask(routine.name());
                record.setPlannedDuration(routine.durationMinutes());
                record.setOrigin(RecordOrigin::Planned);
                record.setStatus(RecordStatus::NotStarted);
                addCandidate(QStringLiteral("[周期长期任务] %1 · 每周 %2 次").arg(routine.name()).arg(routine.weeklyFrequency()), record);
            }
        }
    }
    if (candidates.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("没有可添加的任务"),
            markCompleted ? QStringLiteral("没有可标记完成的已设置任务。")
                          : QStringLiteral("任务管理中没有可加入当天待办的未完成任务。"));
        return;
    }
    bool accepted = false;
    const QString selected = QInputDialog::getItem(this,
        markCompleted ? QStringLiteral("添加并完成任务") : QStringLiteral("添加待办任务"),
        QStringLiteral("选择已设置的任务"), labels, 0, false, &accepted);
    if (!accepted) return;
    const int index = labels.indexOf(selected);
    if (index < 0) return;
    StudyRecord record = candidates.at(index).record;
    if (markCompleted) {
        record.setStatus(RecordStatus::Completed);
        if (record.actualContent().trimmed().isEmpty()) record.setActualContent(QStringLiteral("已完成"));
        if (!record.taskId().isEmpty() && m_ctx->taskManager)
            m_ctx->taskManager->markCompleted(record.taskId(), 0);
    }
    if (record.id().isEmpty()) m_ctx->studyRecordManager->add(record);
    else m_ctx->studyRecordManager->update(record);
    refresh();
}

void DailyReviewWidget::removeSelected(QTableWidget* table)
{
    if (!m_ctx || !m_ctx->studyRecordManager)
        return;
    const QString id = selectedRecordId(table);
    if (id.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选中记录"),
                                 QStringLiteral("请先在对应区域选中一行。"));
        return;
    }
    const StudyRecord record = m_ctx->studyRecordManager->findById(id);
    const bool returnToTodo = table == m_doneTable && record.origin() == RecordOrigin::Planned;
    const QString question = returnToTodo
        ? QStringLiteral("将「%1」从 Done 移回 To-do？原任务会保留。")
              .arg(record.plannedTask())
        : QStringLiteral("确定移除这条实际执行记录吗？");
    if (QMessageBox::question(this, returnToTodo ? QStringLiteral("移回待办") : QStringLiteral("移除记录"),
                              question, QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    if (returnToTodo) {
        // To-do 与 Done 共用同一条计划记录；撤销完成时重置状态而不是删除记录。
        StudyRecord pending = record;
        pending.setStatus(RecordStatus::NotStarted);
        pending.setActualContent(QString());
        pending.setActualDuration(0);
        m_ctx->studyRecordManager->update(pending);
        if (!pending.taskId().isEmpty() && m_ctx->taskManager) {
            Task task = m_ctx->taskManager->findById(pending.taskId());
            if (!task.id().isEmpty() && task.status() == TaskStatus::Completed) {
                task.setStatus(TaskStatus::Pending);
                m_ctx->taskManager->update(task);
            }
        }
    } else {
        m_ctx->studyRecordManager->remove(id);
    }
    refresh();
}

void DailyReviewWidget::saveNote()
{
    if (!m_ctx || !m_ctx->studyRecordManager)
        return;
    m_ctx->studyRecordManager->setDailyNote(m_date, m_noteEdit->toPlainText());
    if (m_noteStatus)
        m_noteStatus->setText(QStringLiteral("已保存"));
}
