#include "models/Task.h"

bool Task::isValid() const
{
    return !m_name.trimmed().isEmpty() && hasValidDuration();
}

Quadrant Task::quadrant() const
{
    if (m_important && m_urgent)   return Quadrant::Q1;
    if (m_important && !m_urgent)  return Quadrant::Q2;
    if (!m_important && m_urgent)  return Quadrant::Q3;
    return Quadrant::Q4;
}

QJsonObject Task::toJson() const
{
    return QJsonObject{
        {QStringLiteral("task_id"), m_id},
        {QStringLiteral("task_name"), m_name},
        {QStringLiteral("subject"), m_subject},
        {QStringLiteral("category"), static_cast<int>(m_category)},
        {QStringLiteral("description"), m_description},
        {QStringLiteral("deadline"), m_deadline.toString(Qt::ISODate)},
        {QStringLiteral("available_from"), m_availableFrom.toString(Qt::ISODate)},
        {QStringLiteral("min_estimated_duration"), m_minEstimatedDuration},
        {QStringLiteral("max_estimated_duration"), m_maxEstimatedDuration},
        {QStringLiteral("completed_duration"), m_completedDuration},
        {QStringLiteral("important"), m_important},
        {QStringLiteral("urgent"), m_urgent},
        {QStringLiteral("priority"), priority()},
        {QStringLiteral("status"), static_cast<int>(m_status)},
        {QStringLiteral("created_at"), m_createdAt.toString(Qt::ISODate)},
        {QStringLiteral("deadline_id"), m_deadlineId}
    };
}

Task Task::fromJson(const QJsonObject& obj)
{
    Task t(obj.value(QStringLiteral("task_id")).toString());
    t.setName(obj.value(QStringLiteral("task_name")).toString());
    t.setSubject(obj.value(QStringLiteral("subject")).toString());
    t.setCategory(static_cast<TaskCategory>(qBound(0, obj.value(QStringLiteral("category")).toInt(), 1)));
    t.setDescription(obj.value(QStringLiteral("description")).toString());
    t.setDeadline(QDateTime::fromString(obj.value(QStringLiteral("deadline")).toString(), Qt::ISODate));
    t.setAvailableFrom(QDateTime::fromString(obj.value(QStringLiteral("available_from")).toString(), Qt::ISODate));
    if (obj.contains(QStringLiteral("min_estimated_duration"))) {
        t.setMinEstimatedDuration(obj.value(QStringLiteral("min_estimated_duration")).toInt());
        t.setMaxEstimatedDuration(obj.value(QStringLiteral("max_estimated_duration")).toInt());
    } else {
        const int legacy = obj.value(QStringLiteral("estimated_duration")).toInt();
        if (legacy > 0)
            t.setEstimatedDuration(legacy);      // 兼容旧版单一「预计耗时」
    }
    t.setCompletedDuration(obj.value(QStringLiteral("completed_duration")).toInt());
    t.setImportant(obj.value(QStringLiteral("important")).toBool());
    t.setUrgent(obj.value(QStringLiteral("urgent")).toBool());
    t.setStatus(static_cast<TaskStatus>(obj.value(QStringLiteral("status")).toInt()));
    t.setCreatedAt(QDateTime::fromString(obj.value(QStringLiteral("created_at")).toString(), Qt::ISODate));
    t.setDeadlineId(obj.value(QStringLiteral("deadline_id")).toString());
    return t;
}
