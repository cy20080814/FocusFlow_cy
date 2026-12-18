#pragma once

#include <QDate>
#include <QJsonObject>
#include <QString>
#include <QTime>

// 实际完成情况（规划文档 6.1：必须区分「计划做了什么」和「实际做了什么」）
enum class RecordStatus { Completed = 0, PartiallyCompleted, NotStarted };

// 记录来源：来自正式排程的计划任务 / 临时完成的任务 / 计划外活动
enum class RecordOrigin { Planned = 0, TemporaryTask, OffPlanActivity };

// 实际学习记录数据模型（每日复盘 / 每周统计的数据来源）
class StudyRecord
{
public:
    StudyRecord() = default;
    explicit StudyRecord(QString id) : m_id(std::move(id)) {}

    const QString& id() const { return m_id; }
    QDate date() const { return m_date; }
    QTime startTime() const { return m_startTime; }
    QTime endTime() const { return m_endTime; }
    const QString& taskId() const { return m_taskId; }
    const QString& routineTaskId() const { return m_routineTaskId; }
    const QString& routineSubtaskId() const { return m_routineSubtaskId; }
    const QString& scheduleId() const { return m_scheduleId; }   // 关联的正式排程项
    const QString& plannedTask() const { return m_plannedTask; } // 计划做了什么
    const QString& actualContent() const { return m_actualContent; } // 实际做了什么
    int plannedDuration() const { return m_plannedDuration; }     // 计划时长（分钟）
    int actualDuration() const { return m_actualDuration; }       // 实际学习时长（分钟）
    RecordStatus status() const { return m_status; }
    RecordOrigin origin() const { return m_origin; }
    const QString& subject() const { return m_subject; }
    const QString& note() const { return m_note; }

    void setId(const QString& v) { m_id = v; }
    void setDate(QDate v) { m_date = v; }
    void setStartTime(QTime v) { m_startTime = v; }
    void setEndTime(QTime v) { m_endTime = v; }
    void setTaskId(const QString& v) { m_taskId = v; }
    void setRoutineTaskId(const QString& v) { m_routineTaskId = v; }
    void setRoutineSubtaskId(const QString& v) { m_routineSubtaskId = v; }
    void setScheduleId(const QString& v) { m_scheduleId = v; }
    void setPlannedTask(const QString& v) { m_plannedTask = v; }
    void setActualContent(const QString& v) { m_actualContent = v; }
    void setPlannedDuration(int v) { m_plannedDuration = v; }
    void setActualDuration(int v) { m_actualDuration = v; }
    void setStatus(RecordStatus v) { m_status = v; }
    void setOrigin(RecordOrigin v) { m_origin = v; }
    void setSubject(const QString& v) { m_subject = v; }
    void setNote(const QString& v) { m_note = v; }

    // 至少要有日期，且「计划」或「实际」二者之一有内容
    bool isValid() const;
    // 计划记录默认未完成：只有用户填写实际执行情况才算完成
    bool isCompleted() const { return m_status == RecordStatus::Completed; }
    QString timeRangeText() const;
    static QString statusText(RecordStatus status);
    static QString originText(RecordOrigin origin);

    QJsonObject toJson() const;
    static StudyRecord fromJson(const QJsonObject& obj);

private:
    QString      m_id;
    QDate        m_date;
    QTime        m_startTime;
    QTime        m_endTime;
    QString      m_taskId;
    QString      m_routineTaskId;
    QString      m_routineSubtaskId;
    QString      m_scheduleId;
    QString      m_plannedTask;
    QString      m_actualContent;
    int          m_plannedDuration = 0;
    int          m_actualDuration = 0;
    RecordStatus m_status = RecordStatus::NotStarted;
    RecordOrigin m_origin = RecordOrigin::Planned;
    QString      m_subject;
    QString      m_note;
};
