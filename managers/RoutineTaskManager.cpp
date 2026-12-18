#include "managers/RoutineTaskManager.h"

#include <QJsonArray>
#include <QUuid>

#include "services/DataService.h"

RoutineTaskManager::RoutineTaskManager(DataService* dataService)
    : m_dataService(dataService)
{
}

bool RoutineTaskManager::add(const RoutineTask& task)
{
    if (!task.isValid())
        return false;
    RoutineTask t = task;
    if (t.id().isEmpty())
        t.setId(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (findById(t.id()).id() == t.id())
        return false;
    m_tasks.append(t);
    save();
    return true;
}

bool RoutineTaskManager::update(const RoutineTask& task)
{
    if (!task.isValid())
        return false;
    for (RoutineTask& t : m_tasks) {
        if (t.id() == task.id()) {
            t = task;
            save();
            return true;
        }
    }
    return false;
}

bool RoutineTaskManager::remove(const QString& id)
{
    const bool removed = m_tasks.removeIf([&id](const RoutineTask& t) { return t.id() == id; }) > 0;
    if (removed)
        save();
    return removed;
}

RoutineTask RoutineTaskManager::findById(const QString& id) const
{
    for (const RoutineTask& t : m_tasks) {
        if (t.id() == id)
            return t;
    }
    return RoutineTask();
}

QList<RoutineTask> RoutineTaskManager::onDay(int dayOfWeek) const
{
    QList<RoutineTask> result;
    for (const RoutineTask& t : m_tasks) {
        if (t.occursOn(dayOfWeek))
            result.append(t);
    }
    return result;
}

void RoutineTaskManager::load()
{
    m_tasks.clear();
    if (!m_dataService)
        return;
    const QJsonArray array = m_dataService->loadArray(QStringLiteral("routine_tasks.json"));
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        const RoutineTask t = RoutineTask::fromJson(value.toObject());
        if (t.isValid())
            m_tasks.append(t);
    }
}

void RoutineTaskManager::save()
{
    if (!m_dataService)
        return;
    QJsonArray array;
    for (const RoutineTask& t : m_tasks)
        array.append(t.toJson());
    m_dataService->saveArray(QStringLiteral("routine_tasks.json"), array);
}
