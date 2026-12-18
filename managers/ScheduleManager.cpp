#include "managers/ScheduleManager.h"

#include <algorithm>

#include <QJsonArray>
#include <QJsonObject>

#include "managers/CourseManager.h"
#include "managers/RoutineTaskManager.h"
#include "services/DataService.h"

namespace {
QJsonObject itemToJson(const ScheduleItem& item)
{
    return QJsonObject{
        {QStringLiteral("schedule_id"), item.id},
        {QStringLiteral("task_id"), item.taskId},
        {QStringLiteral("routine_task_id"), item.routineTaskId},
        {QStringLiteral("routine_subtask_id"), item.routineSubtaskId},
        {QStringLiteral("title"), item.title},
        {QStringLiteral("begin"), item.begin.toString(Qt::ISODate)},
        {QStringLiteral("end"), item.end.toString(Qt::ISODate)},
        {QStringLiteral("locked"), item.locked},
        {QStringLiteral("confirmed"), item.confirmed},
        {QStringLiteral("source"), item.source}
    };
}

ScheduleItem itemFromJson(const QJsonObject& obj)
{
    ScheduleItem item;
    item.id = obj.value(QStringLiteral("schedule_id")).toString();
    item.taskId = obj.value(QStringLiteral("task_id")).toString();
    item.routineTaskId = obj.value(QStringLiteral("routine_task_id")).toString();
    item.routineSubtaskId = obj.value(QStringLiteral("routine_subtask_id")).toString();
    item.title = obj.value(QStringLiteral("title")).toString();
    item.begin = QDateTime::fromString(obj.value(QStringLiteral("begin")).toString(), Qt::ISODate);
    item.end = QDateTime::fromString(obj.value(QStringLiteral("end")).toString(), Qt::ISODate);
    item.locked = obj.value(QStringLiteral("locked")).toBool();
    item.confirmed = obj.value(QStringLiteral("confirmed")).toBool();
    item.source = obj.value(QStringLiteral("source")).toString();
    return item;
}
} // namespace

ScheduleManager::ScheduleManager(CourseManager* courseManager,
                                 RoutineTaskManager* routineTaskManager,
                                 DataService* dataService)
    : m_courseManager(courseManager)
    , m_routineTaskManager(routineTaskManager)
    , m_dataService(dataService)
{
}

bool ScheduleManager::hasFixedConflict(const ScheduleItem& item) const
{
    if (item.begin.date() != item.end.date() || item.begin >= item.end)
        return true;
    const QList<Course> courses = m_courseManager ? m_courseManager->all() : QList<Course>();
    const QList<RoutineTask> routines = m_routineTaskManager
                                            ? m_routineTaskManager->all() : QList<RoutineTask>();
    const QList<TimeSlot> occupied = ScheduleService::occupiedSlotsOnDate(
        item.begin.date(), courses, routines, m_items);
    for (const TimeSlot& slot : occupied) {
        if (item.begin < slot.end && slot.begin < item.end)
            return true;
    }
    return false;
}

bool ScheduleManager::addItem(const ScheduleItem& item)
{
    if (item.id.isEmpty() || ScheduleService::hasConflict(item, m_items))
        return false;
    if (hasFixedConflict(item))
        return false;
    m_items.append(item);
    save();
    return true;
}

bool ScheduleManager::removeItem(const QString& id)
{
    const bool removed = m_items.removeIf([&id](const ScheduleItem& i) { return i.id == id; }) > 0;
    if (removed)
        save();
    return removed;
}

bool ScheduleManager::updateItem(const ScheduleItem& item)
{
    auto it = std::find_if(m_items.begin(), m_items.end(), [&item](const ScheduleItem& current) {
        return current.id == item.id;
    });
    if (it == m_items.end() || item.begin.date() != item.end.date() || item.begin >= item.end)
        return false;
    QList<ScheduleItem> others = m_items;
    others.removeIf([&item](const ScheduleItem& current) { return current.id == item.id; });
    if (ScheduleService::hasConflict(item, others))
        return false;
    const QList<Course> courses = m_courseManager ? m_courseManager->all() : QList<Course>();
    const QList<RoutineTask> routines = m_routineTaskManager
                                            ? m_routineTaskManager->all() : QList<RoutineTask>();
    const QList<TimeSlot> occupied = ScheduleService::occupiedSlotsOnDate(
        item.begin.date(), courses, routines, others);
    for (const TimeSlot& slot : occupied) {
        if (item.begin < slot.end && slot.begin < item.end)
            return false;
    }
    *it = item;
    save();
    return true;
}

QList<ScheduleItem> ScheduleManager::itemsOnDate(QDate date) const
{
    QList<ScheduleItem> result;
    for (const ScheduleItem& i : m_items) {
        if (i.begin.date() == date)
            result.append(i);
    }
    return result;
}

void ScheduleManager::load()
{
    m_items.clear();
    if (!m_dataService)
        return;
    bool migratedLegacyLocks = false;
    const QJsonArray array = m_dataService->loadArray(QStringLiteral("schedule.json"));
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        ScheduleItem item = itemFromJson(value.toObject());
        if (item.locked) {
            item.locked = false;
            item.confirmed = true;
            migratedLegacyLocks = true;
        }
        if (!item.id.isEmpty() && item.begin.isValid() && item.end.isValid() && item.begin < item.end)
            m_items.append(item);
    }
    if (migratedLegacyLocks)
        save();
}

void ScheduleManager::save()
{
    if (!m_dataService)
        return;
    QJsonArray array;
    for (const ScheduleItem& item : m_items)
        array.append(itemToJson(item));
    m_dataService->saveArray(QStringLiteral("schedule.json"), array);
}
