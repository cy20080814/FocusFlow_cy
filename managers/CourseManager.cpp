#include "managers/CourseManager.h"

#include <QJsonArray>
#include <QUuid>

#include "services/DataService.h"

CourseManager::CourseManager(DataService* dataService)
    : m_dataService(dataService)
{
}

bool CourseManager::add(const Course& course)
{
    if (!course.isValid() || hasConflict(course))
        return false;
    Course c = course;
    if (c.id().isEmpty())
        c.setId(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (findById(c.id()).id() == c.id())
        return false;
    m_courses.append(c);
    save();
    return true;
}

bool CourseManager::update(const Course& course)
{
    if (!course.isValid() || hasConflict(course, course.id()))
        return false;
    for (Course& c : m_courses) {
        if (c.id() == course.id()) {
            c = course;
            save();
            return true;
        }
    }
    return false;
}

bool CourseManager::remove(const QString& id)
{
    const bool removed = m_courses.removeIf([&id](const Course& c) { return c.id() == id; }) > 0;
    if (removed)
        save();
    return removed;
}

Course CourseManager::findById(const QString& id) const
{
    for (const Course& c : m_courses) {
        if (c.id() == id)
            return c;
    }
    return Course();
}

QList<Course> CourseManager::coursesOnDay(int dayOfWeek) const
{
    QList<Course> result;
    for (const Course& c : m_courses) {
        if (c.dayOfWeek() == dayOfWeek)
            result.append(c);
    }
    return result;
}

bool CourseManager::hasConflict(const Course& course, const QString& ignoreId) const
{
    for (const Course& c : m_courses) {
        if (!ignoreId.isEmpty() && c.id() == ignoreId)
            continue;
        if (c.overlaps(course))
            return true;
    }
    return false;
}

void CourseManager::load()
{
    m_courses.clear();
    if (!m_dataService)
        return;
    const QJsonArray array = m_dataService->loadArray(QStringLiteral("courses.json"));
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        const Course c = Course::fromJson(value.toObject());
        if (c.isValid())
            m_courses.append(c);
    }
}

void CourseManager::save()
{
    if (!m_dataService)
        return;
    QJsonArray array;
    for (const Course& c : m_courses)
        array.append(c.toJson());
    m_dataService->saveArray(QStringLiteral("courses.json"), array);
}
