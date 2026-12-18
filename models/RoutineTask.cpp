#include "models/RoutineTask.h"

#include <QJsonArray>

bool RoutineTask::isValid() const
{
    if (m_name.trimmed().isEmpty())
        return false;
    if (m_structured) {
        if (m_subtasks.isEmpty()) return false;
        for (const RoutineSubtask& subtask : m_subtasks)
            if (subtask.name.trimmed().isEmpty() || subtask.durationMinutes < 5 || subtask.durationMinutes > 1440) return false;
        return true;
    }
    if (!m_fixedTime)
        return m_durationMinutes >= 5 && m_durationMinutes <= 1440
            && m_weeklyFrequency >= 1 && m_weeklyFrequency <= 7;
    if (!m_startTime.isValid() || !m_endTime.isValid() || m_startTime >= m_endTime)
        return false;
    if (m_repeatType == RepeatType::Weekly) {
        if (m_weekDays.isEmpty())
            return false;
        for (int day : m_weekDays) {
            if (day < 1 || day > 7)
                return false;
        }
    }
    return true;
}

bool RoutineTask::occursOn(int dayOfWeek) const
{
    if (!m_enabled)
        return false;
    if (!m_fixedTime)
        return false;
    if (m_repeatType == RepeatType::Daily)
        return true;
    return m_weekDays.contains(dayOfWeek);
}

QJsonObject RoutineTask::toJson() const
{
    QJsonArray days;
    for (int d : m_weekDays)
        days.append(d);
    QJsonArray subtasks;
    for (const RoutineSubtask& subtask : m_subtasks)
        subtasks.append(QJsonObject{{QStringLiteral("id"), subtask.id}, {QStringLiteral("name"), subtask.name},
                                    {QStringLiteral("duration_minutes"), subtask.durationMinutes}});
    return QJsonObject{
        {QStringLiteral("routine_id"), m_id},
        {QStringLiteral("name"), m_name},
        {QStringLiteral("start_time"), m_startTime.toString(Qt::ISODate)},
        {QStringLiteral("end_time"), m_endTime.toString(Qt::ISODate)},
        {QStringLiteral("repeat_type"), static_cast<int>(m_repeatType)},
        {QStringLiteral("week_days"), days},
        {QStringLiteral("task_type"), static_cast<int>(m_type)},
        {QStringLiteral("category"), static_cast<int>(m_category)},
        {QStringLiteral("note"), m_note},
        {QStringLiteral("deadline"), m_deadline.toString(Qt::ISODate)},
        {QStringLiteral("enabled"), m_enabled},
        {QStringLiteral("important"), m_important},
        {QStringLiteral("urgent"), m_urgent},
        {QStringLiteral("fixed_time"), m_fixedTime},
        {QStringLiteral("duration_minutes"), m_durationMinutes},
        {QStringLiteral("weekly_frequency"), m_weeklyFrequency},
        {QStringLiteral("structured"), m_structured},
        {QStringLiteral("subtasks"), subtasks}
    };
}

RoutineTask RoutineTask::fromJson(const QJsonObject& obj)
{
    RoutineTask r(obj.value(QStringLiteral("routine_id")).toString());
    r.setName(obj.value(QStringLiteral("name")).toString());
    r.setStartTime(QTime::fromString(obj.value(QStringLiteral("start_time")).toString(), Qt::ISODate));
    r.setEndTime(QTime::fromString(obj.value(QStringLiteral("end_time")).toString(), Qt::ISODate));
    r.setRepeatType(static_cast<RepeatType>(obj.value(QStringLiteral("repeat_type")).toInt()));
    QList<int> days;
    const QJsonArray arr = obj.value(QStringLiteral("week_days")).toArray();
    for (const QJsonValue& v : arr)
        days.append(v.toInt());
    r.setWeekDays(days);
    r.setType(static_cast<RoutineType>(obj.value(QStringLiteral("task_type")).toInt()));
    // 兼容旧数据：老的任务类型中“学习”归到学习，其余归到生活。
    const int fallbackCategory = r.type() == RoutineType::Study ? 0 : 1;
    r.setCategory(static_cast<TaskCategory>(qBound(0, obj.value(QStringLiteral("category")).toInt(fallbackCategory), 1)));
    r.setNote(obj.value(QStringLiteral("note")).toString());
    r.setDeadline(QDateTime::fromString(obj.value(QStringLiteral("deadline")).toString(), Qt::ISODate));
    r.setEnabled(obj.value(QStringLiteral("enabled")).toBool(true));
    r.setImportant(obj.value(QStringLiteral("important")).toBool(false));
    r.setUrgent(obj.value(QStringLiteral("urgent")).toBool(false));
    r.setFixedTime(obj.value(QStringLiteral("fixed_time")).toBool(true));
    r.setDurationMinutes(obj.value(QStringLiteral("duration_minutes")).toInt(60));
    r.setWeeklyFrequency(obj.value(QStringLiteral("weekly_frequency")).toInt(3));
    r.setStructured(obj.value(QStringLiteral("structured")).toBool(false));
    QList<RoutineSubtask> subtasks;
    for (const QJsonValue& value : obj.value(QStringLiteral("subtasks")).toArray()) {
        const QJsonObject sub = value.toObject();
        RoutineSubtask item;
        item.id = sub.value(QStringLiteral("id")).toString();
        if (item.id.isEmpty()) item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        item.name = sub.value(QStringLiteral("name")).toString();
        item.durationMinutes = sub.value(QStringLiteral("duration_minutes")).toInt(30);
        subtasks.append(item);
    }
    r.setSubtasks(subtasks);
    return r;
}
