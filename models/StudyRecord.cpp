#include "models/StudyRecord.h"

bool StudyRecord::isValid() const
{
    return m_date.isValid()
        && m_actualDuration >= 0
        && m_plannedDuration >= 0
        && (!m_plannedTask.trimmed().isEmpty() || !m_actualContent.trimmed().isEmpty());
}

QString StudyRecord::timeRangeText() const
{
    if (m_startTime.isValid() && m_endTime.isValid())
        return m_startTime.toString(QStringLiteral("HH:mm")) + QStringLiteral("–")
               + m_endTime.toString(QStringLiteral("HH:mm"));
    return QString();
}

QString StudyRecord::statusText(RecordStatus status)
{
    switch (status) {
    case RecordStatus::Completed:          return QStringLiteral("已完成");
    case RecordStatus::PartiallyCompleted: return QStringLiteral("部分完成");
    case RecordStatus::NotStarted:         return QStringLiteral("未完成");
    }
    return QString();
}

QString StudyRecord::originText(RecordOrigin origin)
{
    switch (origin) {
    case RecordOrigin::Planned:        return QStringLiteral("计划任务");
    case RecordOrigin::TemporaryTask:  return QStringLiteral("临时任务");
    case RecordOrigin::OffPlanActivity:return QStringLiteral("计划外活动");
    }
    return QString();
}

QJsonObject StudyRecord::toJson() const
{
    return QJsonObject{
        {QStringLiteral("record_id"), m_id},
        {QStringLiteral("date"), m_date.toString(Qt::ISODate)},
        {QStringLiteral("start_time"), m_startTime.toString(Qt::ISODate)},
        {QStringLiteral("end_time"), m_endTime.toString(Qt::ISODate)},
        {QStringLiteral("task_id"), m_taskId},
        {QStringLiteral("routine_task_id"), m_routineTaskId},
        {QStringLiteral("routine_subtask_id"), m_routineSubtaskId},
        {QStringLiteral("schedule_id"), m_scheduleId},
        {QStringLiteral("planned_task"), m_plannedTask},
        {QStringLiteral("actual_content"), m_actualContent},
        {QStringLiteral("planned_duration"), m_plannedDuration},
        {QStringLiteral("actual_duration"), m_actualDuration},
        {QStringLiteral("status"), static_cast<int>(m_status)},
        {QStringLiteral("origin"), static_cast<int>(m_origin)},
        {QStringLiteral("subject"), m_subject},
        {QStringLiteral("note"), m_note}
    };
}

StudyRecord StudyRecord::fromJson(const QJsonObject& obj)
{
    StudyRecord r(obj.value(QStringLiteral("record_id")).toString());
    r.setDate(QDate::fromString(obj.value(QStringLiteral("date")).toString(), Qt::ISODate));
    r.setStartTime(QTime::fromString(obj.value(QStringLiteral("start_time")).toString(), Qt::ISODate));
    r.setEndTime(QTime::fromString(obj.value(QStringLiteral("end_time")).toString(), Qt::ISODate));
    r.setTaskId(obj.value(QStringLiteral("task_id")).toString());
    r.setRoutineTaskId(obj.value(QStringLiteral("routine_task_id")).toString());
    r.setRoutineSubtaskId(obj.value(QStringLiteral("routine_subtask_id")).toString());
    r.setScheduleId(obj.value(QStringLiteral("schedule_id")).toString());
    r.setPlannedTask(obj.value(QStringLiteral("planned_task")).toString());
    r.setActualContent(obj.value(QStringLiteral("actual_content")).toString());
    r.setPlannedDuration(obj.value(QStringLiteral("planned_duration")).toInt());
    r.setActualDuration(obj.value(QStringLiteral("actual_duration")).toInt());
    r.setStatus(static_cast<RecordStatus>(obj.value(QStringLiteral("status")).toInt()));
    // 旧版文件没有 origin / subject 键，按「计划任务」兼容
    if (obj.contains(QStringLiteral("origin")))
        r.setOrigin(static_cast<RecordOrigin>(obj.value(QStringLiteral("origin")).toInt()));
    r.setSubject(obj.value(QStringLiteral("subject")).toString());
    r.setNote(obj.value(QStringLiteral("note")).toString());
    return r;
}
