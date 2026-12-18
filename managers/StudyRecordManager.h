#pragma once

#include <QDate>
#include <QHash>
#include <QList>
#include <QString>

#include "models/StudyRecord.h"
#include "services/ScheduleService.h"   // ScheduleItem

class DataService;
class TaskManager;
class RoutineTask;

// 业务管理层：实际学习记录（规划文档 6.1 / 7.2）
// study_records.json 保存「实际做了什么」，与 schedule.json 的「计划做了什么」严格分离。
// 文件为对象结构：{ "records": [...], "daily_notes": {...}, "weekly_highlights": {...} }
// 兼容旧版纯数组格式（无 daily_notes）。
class StudyRecordManager
{
public:
    explicit StudyRecordManager(DataService* dataService = nullptr,
                                TaskManager* taskManager = nullptr);

    bool add(const StudyRecord& record);
    bool update(const StudyRecord& record);
    bool remove(const QString& id);
    StudyRecord findById(const QString& id) const;
    QList<StudyRecord> all() const { return m_records; }
    QList<StudyRecord> onDate(QDate date) const;
    QList<StudyRecord> inRange(QDate from, QDate to) const;

    // 每日简短总结（今日个人备注）
    QString dailyNote(QDate date) const;
    void setDailyNote(QDate date, const QString& text);

    // 每周小确幸，以该周周一日期（ISO）作为归档键。
    QString weeklyHighlight(QDate weekStart) const;
    void setWeeklyHighlight(QDate weekStart, const QString& text);

    // 按某天的正式安排补齐「计划」记录；已有记录不覆盖，计划记录默认未完成。
    // 这是「不能仅凭任务被安排到日程就认定完成」的落地点。
    int syncPlannedRecords(QDate date, const QList<ScheduleItem>& items);
    int syncFixedRoutineRecords(QDate date, const QList<RoutineTask>& routines);
    int completedRoutineCount(const QString& routineTaskId, QDate from, QDate to) const;

    void load();                                    // study_records.json
    void save();                                    // study_records.json
    DataService* dataService() const { return m_dataService; }

private:
    QList<StudyRecord>      m_records;
    QHash<QString, QString> m_dailyNotes;           // 日期(ISO) → 备注
    QHash<QString, QString> m_weeklyHighlights;     // 周一日期(ISO) → 小确幸
    DataService*            m_dataService = nullptr;
    TaskManager*            m_taskManager = nullptr;
};
