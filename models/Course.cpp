#include "models/Course.h"

bool Course::isValid() const
{
    return !m_name.trimmed().isEmpty()
        && m_dayOfWeek >= 1 && m_dayOfWeek <= 7
        && m_startTime.isValid() && m_endTime.isValid()
        && m_startTime < m_endTime;
}

bool Course::overlaps(const Course& other) const
{
    return m_dayOfWeek == other.m_dayOfWeek
        && m_startTime < other.m_endTime
        && other.m_startTime < m_endTime;
}

QJsonObject Course::toJson() const
{
    return QJsonObject{
        {QStringLiteral("course_id"), m_id},
        {QStringLiteral("course_name"), m_name},
        {QStringLiteral("day_of_week"), m_dayOfWeek},
        {QStringLiteral("start_time"), m_startTime.toString(Qt::ISODate)},
        {QStringLiteral("end_time"), m_endTime.toString(Qt::ISODate)},
        {QStringLiteral("location"), m_location},
        {QStringLiteral("note"), m_note},
        {QStringLiteral("color"), m_color}
    };
}

Course Course::fromJson(const QJsonObject& obj)
{
    Course c(obj.value(QStringLiteral("course_id")).toString());
    c.setName(obj.value(QStringLiteral("course_name")).toString());
    c.setDayOfWeek(obj.value(QStringLiteral("day_of_week")).toInt(1));
    c.setStartTime(QTime::fromString(obj.value(QStringLiteral("start_time")).toString(), Qt::ISODate));
    c.setEndTime(QTime::fromString(obj.value(QStringLiteral("end_time")).toString(), Qt::ISODate));
    c.setLocation(obj.value(QStringLiteral("location")).toString());
    c.setNote(obj.value(QStringLiteral("note")).toString());
    c.setColor(obj.value(QStringLiteral("color")).toString());
    return c;
}
