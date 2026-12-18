#include "managers/StudyRecordManager.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QUuid>

#include "managers/TaskManager.h"
#include "models/RoutineTask.h"
#include "services/DataService.h"

StudyRecordManager::StudyRecordManager(DataService* dataService, TaskManager* taskManager)
    : m_dataService(dataService)
    , m_taskManager(taskManager)
{
}

bool StudyRecordManager::add(const StudyRecord& record)
{
    StudyRecord r = record;
    if (r.id().isEmpty())
        r.setId(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!r.isValid())
        return false;
    m_records.append(r);
    save();
    return true;
}

bool StudyRecordManager::update(const StudyRecord& record)
{
    if (record.id().isEmpty() || !record.isValid())
        return false;
    bool found = false;
    for (StudyRecord& r : m_records) {
        if (r.id() == record.id()) {
            r = record;
            found = true;
            break;
        }
    }
    if (!found)
        return false;
    save();
    return true;
}

bool StudyRecordManager::remove(const QString& id)
{
    const int before = m_records.size();
    m_records.removeIf([&id](const StudyRecord& r) { return r.id() == id; });
    if (m_records.size() == before)
        return false;
    save();
    return true;
}

StudyRecord StudyRecordManager::findById(const QString& id) const
{
    for (const StudyRecord& r : m_records)
        if (r.id() == id)
            return r;
    return StudyRecord();
}

QList<StudyRecord> StudyRecordManager::onDate(QDate date) const
{
    QList<StudyRecord> result;
    for (const StudyRecord& r : m_records)
        if (r.date() == date)
            result.append(r);
    return result;
}

QList<StudyRecord> StudyRecordManager::inRange(QDate from, QDate to) const
{
    QList<StudyRecord> result;
    if (!from.isValid() || !to.isValid() || from > to)
        return result;
    for (const StudyRecord& r : m_records)
        if (r.date() >= from && r.date() <= to)
            result.append(r);
    return result;
}

QString StudyRecordManager::dailyNote(QDate date) const
{
    return date.isValid() ? m_dailyNotes.value(date.toString(Qt::ISODate)) : QString();
}

void StudyRecordManager::setDailyNote(QDate date, const QString& text)
{
    if (!date.isValid())
        return;
    const QString key = date.toString(Qt::ISODate);
    if (text.trimmed().isEmpty())
        m_dailyNotes.remove(key);
    else
        m_dailyNotes.insert(key, text);
    save();
}

QString StudyRecordManager::weeklyHighlight(QDate weekStart) const
{
    if (!weekStart.isValid())
        return QString();
    weekStart = weekStart.addDays(-(weekStart.dayOfWeek() - 1));
    return m_weeklyHighlights.value(weekStart.toString(Qt::ISODate));
}

void StudyRecordManager::setWeeklyHighlight(QDate weekStart, const QString& text)
{
    if (!weekStart.isValid())
        return;
    weekStart = weekStart.addDays(-(weekStart.dayOfWeek() - 1));
    const QString key = weekStart.toString(Qt::ISODate);
    if (text.trimmed().isEmpty())
        m_weeklyHighlights.remove(key);
    else
        m_weeklyHighlights.insert(key, text);
    save();
}

int StudyRecordManager::syncPlannedRecords(QDate date, const QList<ScheduleItem>& items)
{
    if (!date.isValid())
        return 0;
    QSet<QString> existing;
    for (const StudyRecord& r : m_records) {
        if (r.date() == date && !r.scheduleId().isEmpty())
            existing.insert(r.scheduleId());
    }
    int added = 0;
    for (const ScheduleItem& item : items) {
        if (item.begin.date() != date || item.id.isEmpty())
            continue;
        const bool effective = item.confirmed || item.source == QStringLiteral("manual");
        if (!effective || existing.contains(item.id))
            continue;
        if (!item.begin.isValid() || !item.end.isValid() || item.begin >= item.end)
            continue;

        StudyRecord r(QUuid::createUuid().toString(QUuid::WithoutBraces));
        r.setDate(date);
        r.setStartTime(item.begin.time());
        r.setEndTime(item.end.time());
        r.setTaskId(item.taskId);
        r.setRoutineTaskId(item.routineTaskId);
        r.setRoutineSubtaskId(item.routineSubtaskId);
        r.setScheduleId(item.id);
        r.setPlannedTask(item.title);
        r.setPlannedDuration(int(item.begin.secsTo(item.end) / 60));
        r.setStatus(RecordStatus::NotStarted);      // 计划 ≠ 已完成
        r.setOrigin(RecordOrigin::Planned);
        if (m_taskManager && !item.taskId.isEmpty()) {
            const Task t = m_taskManager->findById(item.taskId);
            if (!t.id().isEmpty())
                r.setSubject(t.subject());
        }
        m_records.append(r);
        existing.insert(item.id);
        ++added;
    }
    if (added > 0)
        save();
    return added;
}

int StudyRecordManager::syncFixedRoutineRecords(QDate date, const QList<RoutineTask>& routines)
{
    if (!date.isValid())
        return 0;
    QSet<QString> existing;
    for (const StudyRecord& record : m_records) {
        if (record.date() == date && !record.routineTaskId().isEmpty())
            existing.insert(record.routineTaskId());
    }
    int added = 0;
    for (const RoutineTask& routine : routines) {
        if (!routine.enabled() || !routine.fixedTime() || !routine.occursOn(date.dayOfWeek())
            || existing.contains(routine.id()))
            continue;
        StudyRecord record(QUuid::createUuid().toString(QUuid::WithoutBraces));
        record.setDate(date);
        record.setStartTime(routine.startTime());
        record.setEndTime(routine.endTime());
        record.setRoutineTaskId(routine.id());
        record.setPlannedTask(routine.name());
        record.setPlannedDuration(routine.startTime().secsTo(routine.endTime()) / 60);
        record.setStatus(RecordStatus::NotStarted);
        record.setOrigin(RecordOrigin::Planned);
        m_records.append(record);
        existing.insert(routine.id());
        ++added;
    }
    if (added > 0)
        save();
    return added;
}

int StudyRecordManager::completedRoutineCount(const QString& routineTaskId, QDate from, QDate to) const
{
    int count = 0;
    QSet<QString> counted;
    for (const StudyRecord& record : m_records) {
        if (record.routineTaskId() != routineTaskId || record.date() < from || record.date() > to
            || !record.isCompleted())
            continue;
        const QString key = !record.scheduleId().isEmpty()
                                ? record.scheduleId()
                                : record.date().toString(Qt::ISODate) + QLatin1Char('|')
                                      + record.startTime().toString(Qt::ISODate);
        if (!counted.contains(key)) {
            counted.insert(key);
            ++count;
        }
    }
    return count;
}

void StudyRecordManager::load()
{
    m_records.clear();
    m_dailyNotes.clear();
    m_weeklyHighlights.clear();
    if (!m_dataService)
        return;

    const QJsonObject root = m_dataService->loadObject(QStringLiteral("study_records.json"));
    QJsonArray array;
    if (root.contains(QStringLiteral("records"))) {
        array = root.value(QStringLiteral("records")).toArray();
        const QJsonObject notes = root.value(QStringLiteral("daily_notes")).toObject();
        for (auto it = notes.constBegin(); it != notes.constEnd(); ++it)
            if (it.value().isString())
                m_dailyNotes.insert(it.key(), it.value().toString());
        const QJsonObject highlights = root.value(QStringLiteral("weekly_highlights")).toObject();
        for (auto it = highlights.constBegin(); it != highlights.constEnd(); ++it)
            if (it.value().isString())
                m_weeklyHighlights.insert(it.key(), it.value().toString());
    } else {
        // 兼容旧版：study_records.json 直接是数组
        array = m_dataService->loadArray(QStringLiteral("study_records.json"));
    }
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        const StudyRecord r = StudyRecord::fromJson(value.toObject());
        if (r.isValid() && !r.id().isEmpty())
            m_records.append(r);
    }
}

void StudyRecordManager::save()
{
    if (!m_dataService)
        return;
    QJsonArray array;
    for (const StudyRecord& r : m_records)
        array.append(r.toJson());
    QJsonObject notes;
    for (auto it = m_dailyNotes.constBegin(); it != m_dailyNotes.constEnd(); ++it)
        notes.insert(it.key(), it.value());
    QJsonObject root;
    root.insert(QStringLiteral("records"), array);
    root.insert(QStringLiteral("daily_notes"), notes);
    QJsonObject highlights;
    for (auto it = m_weeklyHighlights.constBegin(); it != m_weeklyHighlights.constEnd(); ++it)
        highlights.insert(it.key(), it.value());
    root.insert(QStringLiteral("weekly_highlights"), highlights);
    m_dataService->saveObject(QStringLiteral("study_records.json"), root);
}
