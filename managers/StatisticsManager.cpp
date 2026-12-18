#include "managers/StatisticsManager.h"

#include <algorithm>

#include <QDateTime>
#include <QJsonArray>

#include "managers/DeadlineManager.h"
#include "managers/ScheduleManager.h"
#include "managers/StudyRecordManager.h"
#include "managers/TaskManager.h"
#include "models/Deadline.h"
#include "models/StudyRecord.h"
#include "models/Task.h"

namespace {

QString hoursText(int minutes)
{
    if (minutes <= 0)
        return QStringLiteral("0 小时");
    if (minutes < 60)
        return QStringLiteral("%1 分钟").arg(minutes);
    QString value = QString::number(minutes / 60.0, 'f', 1);
    if (value.endsWith(QStringLiteral(".0")))
        value.chop(2);
    return value + QStringLiteral(" 小时");
}

int percent(double ratio)
{
    return int(qBound(0.0, ratio * 100.0, 100.0) + 0.5);
}

} // namespace

StatisticsManager::StatisticsManager(StudyRecordManager* recordManager,
                                     TaskManager* taskManager,
                                     DeadlineManager* deadlineManager,
                                     ScheduleManager* scheduleManager)
    : m_recordManager(recordManager)
    , m_taskManager(taskManager)
    , m_deadlineManager(deadlineManager)
    , m_scheduleManager(scheduleManager)
{
}

QDateTime StatisticsManager::effectiveDue(const QString& taskId) const
{
    if (!m_taskManager)
        return QDateTime();
    const Task t = m_taskManager->findById(taskId);
    if (t.id().isEmpty())
        return QDateTime();
    if (!t.deadlineId().isEmpty() && m_deadlineManager) {
        const Deadline d = m_deadlineManager->findById(t.deadlineId());
        if (!d.id().isEmpty() && d.due().isValid())
            return d.due();
    }
    return t.deadline();
}

QJsonObject DailyStats::toJson() const
{
    return QJsonObject{
        {QStringLiteral("date"), date.toString(Qt::ISODate)},
        {QStringLiteral("planned_count"), plannedCount},
        {QStringLiteral("completed_count"), completedCount},
        {QStringLiteral("partial_count"), partialCount},
        {QStringLiteral("not_started_count"), notStartedCount},
        {QStringLiteral("planned_minutes"), plannedMinutes},
        {QStringLiteral("actual_minutes"), actualMinutes},
        {QStringLiteral("completion_rate"), completionRate},
        {QStringLiteral("note"), note}
    };
}

QJsonObject WeeklyStats::toJson() const
{
    QJsonObject subjects;
    for (auto it = subjectMinutes.constBegin(); it != subjectMinutes.constEnd(); ++it)
        subjects.insert(it.key(), it.value());
    QJsonArray daily;
    for (int v : dailyMinutes)
        daily.append(v);
    QJsonArray completion;
    for (double v : dailyCompletion)
        completion.append(v);
    QJsonObject o{
        {QStringLiteral("week_start"), weekStart.toString(Qt::ISODate)},
        {QStringLiteral("week_end"), weekEnd.toString(Qt::ISODate)},
        {QStringLiteral("total_minutes"), totalMinutes},
        {QStringLiteral("completed_tasks"), completedTasks},
        {QStringLiteral("due_tasks"), dueTasks},
        {QStringLiteral("completion_rate"), completionRate},
        {QStringLiteral("overdue_tasks"), overdueTasks},
        {QStringLiteral("planned_task_count"), plannedTaskCount},
        {QStringLiteral("executed_planned_count"), executedPlannedCount},
        {QStringLiteral("planned_exec_rate"), plannedExecRate},
        {QStringLiteral("planned_minutes"), plannedMinutes},
        {QStringLiteral("actual_minutes"), actualMinutes},
        {QStringLiteral("time_utilization"), timeUtilization}
    };
    o.insert(QStringLiteral("subject_minutes"), subjects);
    o.insert(QStringLiteral("daily_minutes"), daily);
    o.insert(QStringLiteral("daily_completion"), completion);
    return o;
}

DailyStats StatisticsManager::dailyStats(QDate date) const
{
    DailyStats s;
    s.date = date;
    if (!date.isValid() || !m_recordManager)
        return s;
    const QList<StudyRecord> records = m_recordManager->onDate(date);
    for (const StudyRecord& r : records) {
        if (r.origin() == RecordOrigin::Planned)
            ++s.plannedCount;
        s.plannedMinutes += r.plannedDuration();
        s.actualMinutes += r.actualDuration();
        switch (r.status()) {
        case RecordStatus::Completed:          ++s.completedCount; break;
        case RecordStatus::PartiallyCompleted: ++s.partialCount; break;
        case RecordStatus::NotStarted:         ++s.notStartedCount; break;
        }
    }
    s.completionRate = s.plannedCount > 0
                           ? double(s.completedCount) / s.plannedCount : 0.0;
    s.note = m_recordManager->dailyNote(date);
    return s;
}

WeeklyStats StatisticsManager::weeklyStats(QDate weekStart) const
{
    WeeklyStats s;
    s.weekStart = weekStart;
    s.weekEnd = weekStart.isValid() ? weekStart.addDays(6) : QDate();
    s.dailyMinutes = QList<int>(7, 0);
    s.dailyCompletion = QList<double>(7, 0.0);
    if (!weekStart.isValid() || !m_recordManager)
        return s;

    const QList<StudyRecord> records = m_recordManager->inRange(s.weekStart, s.weekEnd);
    QList<int> dailyPlanned(7, 0);
    QList<int> dailyDone(7, 0);
    for (const StudyRecord& r : records) {
        const int day = s.weekStart.daysTo(r.date());
        if (day < 0 || day >= 7)
            continue;
        s.actualMinutes += r.actualDuration();
        s.dailyMinutes[day] += r.actualDuration();
        s.plannedMinutes += r.plannedDuration();
        const QString subject = r.subject().trimmed().isEmpty()
                                    ? QStringLiteral("未分类") : r.subject().trimmed();
        s.subjectMinutes[subject] += r.actualDuration();
        if (r.origin() == RecordOrigin::Planned) {
            ++s.plannedTaskCount;
            ++dailyPlanned[day];
            if (r.status() == RecordStatus::Completed) {
                ++s.executedPlannedCount;
                ++dailyDone[day];
            }
        }
        if (r.status() == RecordStatus::Completed
            && r.origin() != RecordOrigin::OffPlanActivity)
            ++s.completedTasks;
    }
    s.totalMinutes = s.actualMinutes;
    for (int d = 0; d < 7; ++d)
        s.dailyCompletion[d] = dailyPlanned[d] > 0
                                   ? double(dailyDone[d]) / dailyPlanned[d] : 0.0;

    s.plannedExecRate = s.plannedTaskCount > 0
                            ? double(s.executedPlannedCount) / s.plannedTaskCount : 0.0;
    s.timeUtilization = s.plannedMinutes > 0
                            ? double(s.actualMinutes) / s.plannedMinutes : 0.0;

    // 到期任务数 / 延期数量：以任务的有效截止时间（DDL 权威）为准
    if (m_taskManager) {
        const QDateTime rangeEnd(s.weekEnd, QTime(23, 59, 59));
        const QDateTime now = QDateTime::currentDateTime();
        for (const Task& t : m_taskManager->all()) {
            if (t.status() == TaskStatus::Cancelled)
                continue;
            const QDateTime due = effectiveDue(t.id());
            if (!due.isValid())
                continue;
            if (due.date() >= s.weekStart && due <= rangeEnd)
                ++s.dueTasks;
            if (due < now && t.status() != TaskStatus::Completed)
                ++s.overdueTasks;
        }
    }
    if (s.dueTasks > 0)
        s.completionRate = qMin(1.0, double(s.completedTasks) / s.dueTasks);
    else
        s.completionRate = s.plannedExecRate;   // 无到期任务时退化为计划执行率

    return s;
}

QString StatisticsManager::weeklyTextSummary(QDate weekStart) const
{
    const WeeklyStats s = weeklyStats(weekStart);
    if (s.totalMinutes == 0 && s.completedTasks == 0 && s.plannedTaskCount == 0)
        return QStringLiteral("本周暂无学习记录。添加任务并在「每日复盘」记录实际完成情况后，这里会汇总本周进度。");

    QString text = QStringLiteral("本周共完成 %1 项任务，实际学习 %2。")
                       .arg(s.completedTasks)
                       .arg(hoursText(s.totalMinutes));
    if (!s.subjectMinutes.isEmpty()) {
        QString bestSubject;
        int bestMinutes = 0;
        for (auto it = s.subjectMinutes.constBegin(); it != s.subjectMinutes.constEnd(); ++it) {
            if (it.value() > bestMinutes) {
                bestMinutes = it.value();
                bestSubject = it.key();
            }
        }
        if (bestMinutes > 0)
            text += QStringLiteral("其中 %1 学习时间最多，为 %2。")
                        .arg(bestSubject, hoursText(bestMinutes));
    }
    const int uncompleted = qMax(0, s.plannedTaskCount - s.executedPlannedCount);
    text += QStringLiteral("共有 %1 项任务未按计划完成。").arg(uncompleted);
    text += QStringLiteral("任务完成率 %1%，计划执行率 %2%，时间利用率 %3%。")
                .arg(percent(s.completionRate))
                .arg(percent(s.plannedExecRate))
                .arg(percent(s.timeUtilization));
    if (s.overdueTasks > 0)
        text += QStringLiteral("另有 %1 项任务已超过 DDL 仍未完成，建议优先处理。")
                    .arg(s.overdueTasks);
    return text;
}
