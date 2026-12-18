#include "managers/DeadlineManager.h"

#include <algorithm>

#include <QHash>
#include <QJsonArray>
#include <QUuid>

#include "managers/TaskManager.h"
#include "services/DataService.h"

DeadlineManager::DeadlineManager(DataService* dataService, TaskManager* taskManager)
    : m_dataService(dataService)
    , m_taskManager(taskManager)
{
}

bool DeadlineManager::add(const Deadline& deadline)
{
    if (!deadline.isValid())
        return false;
    Deadline d = deadline;
    if (d.id().isEmpty())
        d.setId(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (findById(d.id()).id() == d.id())
        return false;
    if (!validateLinks(d, QString()))
        return false;
    m_deadlines.append(d);
    syncTaskLinks(Deadline(), d);
    save();
    return true;
}

bool DeadlineManager::update(const Deadline& deadline)
{
    if (!deadline.isValid() || deadline.id().isEmpty())
        return false;
    for (int i = 0; i < m_deadlines.size(); ++i) {
        if (m_deadlines.at(i).id() != deadline.id())
            continue;
        if (!validateLinks(deadline, deadline.id()))
            return false;
        const Deadline before = m_deadlines.at(i);
        m_deadlines[i] = deadline;
        syncTaskLinks(before, deadline);
        save();
        return true;
    }
    return false;
}

bool DeadlineManager::remove(const QString& id)
{
    bool removed = false;
    for (int i = 0; i < m_deadlines.size(); ++i) {
        if (m_deadlines.at(i).id() == id) {
            syncTaskLinks(m_deadlines.at(i), Deadline());
            m_deadlines.removeAt(i);
            removed = true;
            break;
        }
    }
    if (removed)
        save();
    return removed;
}

Deadline DeadlineManager::findById(const QString& id) const
{
    for (const Deadline& d : m_deadlines) {
        if (d.id() == id)
            return d;
    }
    return Deadline();
}

QList<Deadline> DeadlineManager::activeDeadlines(QDateTime now) const
{
    QList<Deadline> result;
    for (const Deadline& d : m_deadlines) {
        if (!d.completed())
            result.append(d);
    }
    std::sort(result.begin(), result.end(), [now](const Deadline& a, const Deadline& b) {
        const bool av = a.due().isValid();
        const bool bv = b.due().isValid();
        if (av != bv)
            return av;                       // 无截止时间的排最后
        if (av && a.due() != b.due())
            return a.due() < b.due();        // 逾期自然排在最前
        return a.id() < b.id();
    });
    return result;
}

QList<Deadline> DeadlineManager::completedDeadlines() const
{
    QList<Deadline> result;
    for (const Deadline& d : m_deadlines) {
        if (d.completed())
            result.append(d);
    }
    std::sort(result.begin(), result.end(), [](const Deadline& a, const Deadline& b) {
        if (a.completedAt() != b.completedAt())
            return a.completedAt() > b.completedAt();   // 按完成日期从新到旧
        return a.due() > b.due();
    });
    return result;
}

QList<Deadline> DeadlineManager::upcoming(int withinDays, QDateTime now) const
{
    const QDateTime limit = now.addDays(withinDays);
    QList<Deadline> result;
    for (const Deadline& d : activeDeadlines(now)) {
        if (d.due().isValid() && d.due() <= limit)
            result.append(d);
    }
    return result;
}

bool DeadlineManager::markCompleted(const QString& id, bool completed)
{
    for (Deadline& d : m_deadlines) {
        if (d.id() == id) {
            d.setCompleted(completed);
            d.setCompletedAt(completed ? QDateTime::currentDateTime() : QDateTime());
            save();
            return true;
        }
    }
    return false;
}

QString DeadlineManager::deadlineIdForTask(const QString& taskId,
                                          const QString& ignoreDeadlineId) const
{
    for (const Deadline& d : m_deadlines) {
        if (!ignoreDeadlineId.isEmpty() && d.id() == ignoreDeadlineId)
            continue;
        if (d.taskIds().contains(taskId))
            return d.id();
    }
    return QString();
}

bool DeadlineManager::isTaskAvailable(const QString& taskId,
                                     const QString& ignoreDeadlineId) const
{
    if (!deadlineIdForTask(taskId, ignoreDeadlineId).isEmpty())
        return false;
    if (m_taskManager) {
        const Task t = m_taskManager->findById(taskId);
        if (t.id().isEmpty())
            return false;                    // 任务必须存在
        if (!t.deadlineId().isEmpty() && t.deadlineId() != ignoreDeadlineId)
            return false;                    // 任务侧已关联其它 DDL
    }
    return true;
}

bool DeadlineManager::validateLinks(const Deadline& deadline,
                                   const QString& ignoreDeadlineId) const
{
    QStringList seen;
    for (const QString& taskId : deadline.taskIds()) {
        if (taskId.isEmpty() || seen.contains(taskId))
            return false;                    // 关联任务不可重复
        seen.append(taskId);
        if (!isTaskAvailable(taskId, ignoreDeadlineId.isEmpty()
                                         ? deadline.id() : ignoreDeadlineId))
            return false;
    }
    return true;
}

void DeadlineManager::syncTaskLinks(const Deadline& before, const Deadline& after)
{
    if (!m_taskManager)
        return;
    const QString& id = after.id().isEmpty() ? before.id() : after.id();

    // 解除不再关联的任务
    for (const QString& taskId : before.taskIds()) {
        if (after.taskIds().contains(taskId))
            continue;
        Task t = m_taskManager->findById(taskId);
        if (t.id().isEmpty() || t.deadlineId() != id)
            continue;
        t.setDeadlineId(QString());
        m_taskManager->update(t);
    }
    // 建立新关联（一个任务只能属于一个 DDL，validateLinks 已保证）
    for (const QString& taskId : after.taskIds()) {
        Task t = m_taskManager->findById(taskId);
        if (t.id().isEmpty() || t.deadlineId() == id)
            continue;
        t.setDeadlineId(id);
        m_taskManager->update(t);
    }
}

void DeadlineManager::rebuildTaskLinks()
{
    if (!m_taskManager)
        return;
    QHash<QString, QString> owner;           // taskId → deadlineId
    for (const Deadline& d : m_deadlines) {
        for (const QString& taskId : d.taskIds()) {
            if (!owner.contains(taskId))
                owner.insert(taskId, d.id());
        }
    }
    for (const Task& t : m_taskManager->all()) {
        const QString wanted = owner.value(t.id());
        if (t.deadlineId() == wanted)
            continue;
        Task copy = t;
        copy.setDeadlineId(wanted);
        m_taskManager->update(copy);
    }
}

void DeadlineManager::load()
{
    m_deadlines.clear();
    if (!m_dataService)
        return;
    const QJsonArray array = m_dataService->loadArray(QStringLiteral("deadlines.json"));
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        const Deadline d = Deadline::fromJson(value.toObject());
        if (d.isValid())
            m_deadlines.append(d);
    }
    rebuildTaskLinks();                      // 以 DDL 的 task_ids 为准同步 Task::deadlineId
}

void DeadlineManager::save()
{
    if (!m_dataService)
        return;
    QJsonArray array;
    for (const Deadline& d : m_deadlines)
        array.append(d.toJson());
    m_dataService->saveArray(QStringLiteral("deadlines.json"), array);
}
