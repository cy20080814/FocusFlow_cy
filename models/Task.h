#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QPair>
#include <QList>
#include <QString>
#include "models/TaskCategory.h"

// 任务状态与四象限（规划文档 3.2）
enum class TaskStatus { Pending = 0, InProgress, Completed, Cancelled };
enum class Quadrant   { Q1 = 1, Q2, Q3, Q4 };   // P1 立即处理 / P2 计划处理 / P3 尽快处理 / P4 延后处理

// 普通待办任务数据模型（规划文档「模块三：学习任务管理」3.1）
// 注意：四象限由 important / urgent 两个独立选项决定，系统自动归入对应象限。
class Task
{
public:
    Task() = default;
    explicit Task(QString id) : m_id(std::move(id)) {}

    const QString& id() const { return m_id; }
    const QString& name() const { return m_name; }
    const QString& subject() const { return m_subject; }
    TaskCategory category() const { return m_category; }
    const QString& description() const { return m_description; }
    QDateTime deadline() const { return m_deadline; }
    QDateTime availableFrom() const { return m_availableFrom; } // 任务可开始时间，目前保存并展示在任务列表
    // 预计耗时区间 [最小, 最大]（分钟），用于任务计划与复盘参考
    int minEstimatedDuration() const { return m_minEstimatedDuration; }
    int maxEstimatedDuration() const { return m_maxEstimatedDuration; }
    int estimatedDuration() const { return m_maxEstimatedDuration; }  // 兼容旧接口：取上限
    bool hasValidDuration() const { return m_minEstimatedDuration > 0
                                       && m_minEstimatedDuration <= m_maxEstimatedDuration; }
    bool isValid() const;                                            // 名称非空 + 耗时区间合法
    int completedDuration() const { return m_completedDuration; }   // 实际投入时间（分钟）
    bool isImportant() const { return m_important; }
    bool isUrgent() const { return m_urgent; }
    TaskStatus status() const { return m_status; }
    QDateTime createdAt() const { return m_createdAt; }
    const QString& deadlineId() const { return m_deadlineId; }       // 一个任务可关联一个 DDL
    const QString& routineTaskId() const { return m_routineTaskId; } // 仅供排程层标记弹性常驻任务
    const QString& routineSubtaskId() const { return m_routineSubtaskId; }
    int routineOccurrencesRemaining() const { return m_routineOccurrencesRemaining; }
    int routineOccurrenceDuration() const { return m_routineOccurrenceDuration; }
    const QList<QPair<QDate, QDate>>& routineOccurrenceWindows() const { return m_routineOccurrenceWindows; }
    Quadrant quadrant() const;                                       // 由重要/紧急两个选项推导
    int priority() const { return static_cast<int>(quadrant()); }    // P1..P4

    void setId(const QString& v) { m_id = v; }
    void setName(const QString& v) { m_name = v; }
    void setSubject(const QString& v) { m_subject = v; }
    void setCategory(TaskCategory v) { m_category = v; }
    void setDescription(const QString& v) { m_description = v; }
    void setDeadline(QDateTime v) { m_deadline = v; }
    void setAvailableFrom(QDateTime v) { m_availableFrom = v; }
    void setMinEstimatedDuration(int v) { m_minEstimatedDuration = v; }
    void setMaxEstimatedDuration(int v) { m_maxEstimatedDuration = v; }
    void setEstimatedDuration(int v) { m_minEstimatedDuration = v; m_maxEstimatedDuration = v; }
    void setCompletedDuration(int v) { m_completedDuration = v; }
    void setImportant(bool v) { m_important = v; }
    void setUrgent(bool v) { m_urgent = v; }
    void setStatus(TaskStatus v) { m_status = v; }
    void setCreatedAt(QDateTime v) { m_createdAt = v; }
    void setDeadlineId(const QString& v) { m_deadlineId = v; }
    void setRoutineTaskId(const QString& v) { m_routineTaskId = v; }
    void setRoutineSubtaskId(const QString& v) { m_routineSubtaskId = v; }
    void setRoutineOccurrencesRemaining(int v) { m_routineOccurrencesRemaining = v; }
    void setRoutineOccurrenceDuration(int v) { m_routineOccurrenceDuration = v; }
    void setRoutineOccurrenceWindows(const QList<QPair<QDate, QDate>>& v) { m_routineOccurrenceWindows = v; }

    QJsonObject toJson() const;
    static Task fromJson(const QJsonObject& obj);

private:
    QString   m_id;
    QString   m_name;
    QString   m_subject;
    TaskCategory m_category = TaskCategory::Study;
    QString   m_description;
    QDateTime m_deadline;
    QDateTime m_availableFrom;
    int       m_minEstimatedDuration = 0;
    int       m_maxEstimatedDuration = 0;
    int       m_completedDuration = 0;
    bool      m_important = false;
    bool      m_urgent = false;
    TaskStatus m_status = TaskStatus::Pending;
    QDateTime m_createdAt;
    QString   m_deadlineId;
    QString   m_routineTaskId; // 不写入 tasks.json，仅用于排程结果关联
    QString   m_routineSubtaskId;
    int       m_routineOccurrencesRemaining = 0;
    int       m_routineOccurrenceDuration = 0;
    QList<QPair<QDate, QDate>> m_routineOccurrenceWindows;
};
