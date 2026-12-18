#include "managers/TaskManager.h"

#include <algorithm>

#include <QJsonArray>
#include <QUuid>

#include "services/DataService.h"

TaskManager::TaskManager(DataService* dataService)
    : m_dataService(dataService)
{
}

bool TaskManager::add(const Task& task)
{
    if (!task.isValid())
        return false;
    Task t = task;
    if (t.id().isEmpty())
        t.setId(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (findById(t.id()).id() == t.id())
        return false;
    if (!t.createdAt().isValid())
        t.setCreatedAt(QDateTime::currentDateTime());
    m_tasks.append(t);
    save();
    return true;
}

bool TaskManager::update(const Task& task)
{
    if (!task.isValid())
        return false;
    for (Task& t : m_tasks) {
        if (t.id() == task.id()) {
            Task updated = task;
            if (!updated.createdAt().isValid())
                updated.setCreatedAt(t.createdAt());
            t = updated;
            save();
            return true;
        }
    }
    return false;
}

bool TaskManager::remove(const QString& id)
{
    const bool removed = m_tasks.removeIf([&id](const Task& t) { return t.id() == id; }) > 0;
    if (removed)
        save();
    return removed;
}

Task TaskManager::findById(const QString& id) const
{
    for (const Task& t : m_tasks) {
        if (t.id() == id)
            return t;
    }
    return Task();
}

QList<Task> TaskManager::byQuadrant(Quadrant q) const
{
    QList<Task> result;
    for (const Task& t : m_tasks) {
        if (t.quadrant() == q)
            result.append(t);
    }
    return result;
}

QList<Task> TaskManager::bySubject(const QString& subject) const
{
    QList<Task> result;
    for (const Task& t : m_tasks) {
        if (t.subject() == subject)
            result.append(t);
    }
    return result;
}

QList<Task> TaskManager::withDeadlineBefore(QDateTime time) const
{
    QList<Task> result;
    for (const Task& t : m_tasks) {
        if (t.deadline().isValid() && t.deadline() <= time)
            result.append(t);
    }
    return result;
}

QList<Task> TaskManager::sortedByPriority(bool ascending) const
{
    QList<Task> result = m_tasks;
    std::sort(result.begin(), result.end(), [ascending](const Task& a, const Task& b) {
        if (a.priority() != b.priority())
            return ascending ? a.priority() < b.priority() : a.priority() > b.priority();
        // 同象限按截止时间近的在前（不影响「四象限 ≠ 排程顺序」的原则）
        if (a.deadline().isValid() && b.deadline().isValid() && a.deadline() != b.deadline())
            return a.deadline() < b.deadline();
        return a.createdAt() < b.createdAt();
    });
    return result;
}

QList<Task> TaskManager::sortedByDeadline(bool ascending) const
{
    QList<Task> result = m_tasks;
    std::sort(result.begin(), result.end(), [ascending](const Task& a, const Task& b) {
        const bool av = a.deadline().isValid();
        const bool bv = b.deadline().isValid();
        if (av != bv)
            return av;                          // 无截止时间的排在后面
        if (av && a.deadline() != b.deadline())
            return ascending ? a.deadline() < b.deadline() : a.deadline() > b.deadline();
        return a.priority() < b.priority();
    });
    return result;
}

bool TaskManager::markCompleted(const QString& id, int actualMinutes)
{
    for (Task& t : m_tasks) {
        if (t.id() == id) {
            t.setStatus(TaskStatus::Completed);
            t.setCompletedDuration(actualMinutes);
            save();
            return true;
        }
    }
    return false;
}

void TaskManager::load()
{
    m_tasks.clear();
    if (!m_dataService)
        return;
    const QJsonArray array = m_dataService->loadArray(QStringLiteral("tasks.json"));
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        const Task t = Task::fromJson(value.toObject());
        if (t.isValid())
            m_tasks.append(t);
    }
}

void TaskManager::save()
{
    if (!m_dataService)
        return;
    QJsonArray array;
    for (const Task& t : m_tasks)
        array.append(t.toJson());
    m_dataService->saveArray(QStringLiteral("tasks.json"), array);
}
