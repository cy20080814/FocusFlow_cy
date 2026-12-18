#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QTime>
#include <QDateTime>
#include <QUuid>
#include "models/TaskCategory.h"

struct RoutineSubtask {
    QString id;
    QString name;
    int durationMinutes = 30;
};

// 常驻任务采用周期性重复机制（规划文档「九、开发前必须确定的细节」第 1 条）
enum class RepeatType { Daily = 0, Weekly };
enum class RoutineType { Study = 0, Rest, Life, Exercise, Other };

// 常驻任务数据模型（规划文档 2.2）
// 与普通任务的区别：提前确定时间、通常重复发生，并参与空闲时间计算。
class RoutineTask
{
public:
    RoutineTask() = default;
    explicit RoutineTask(QString id) : m_id(std::move(id)) {}

    const QString& id() const { return m_id; }
    const QString& name() const { return m_name; }
    QTime startTime() const { return m_startTime; }
    QTime endTime() const { return m_endTime; }
    RepeatType repeatType() const { return m_repeatType; }
    const QList<int>& weekDays() const { return m_weekDays; }   // RepeatType::Weekly 时生效，1..7
    RoutineType type() const { return m_type; }
    TaskCategory category() const { return m_category; }
    const QString& note() const { return m_note; }
    QDateTime deadline() const { return m_deadline; }
    bool enabled() const { return m_enabled; }
    bool isImportant() const { return m_important; }
    bool isUrgent() const { return m_urgent; }
    bool fixedTime() const { return m_fixedTime; }
    bool isStructured() const { return m_structured; }
    const QList<RoutineSubtask>& subtasks() const { return m_subtasks; }
    int durationMinutes() const { return m_durationMinutes; }
    int weeklyFrequency() const { return m_weeklyFrequency; }
    bool occursOn(int dayOfWeek) const;                          // 是否占用指定星期
    bool isValid() const;

    void setId(const QString& v) { m_id = v; }
    void setName(const QString& v) { m_name = v; }
    void setStartTime(QTime v) { m_startTime = v; }
    void setEndTime(QTime v) { m_endTime = v; }
    void setRepeatType(RepeatType v) { m_repeatType = v; }
    void setWeekDays(const QList<int>& v) { m_weekDays = v; }
    void setType(RoutineType v) { m_type = v; }
    void setCategory(TaskCategory v) { m_category = v; }
    void setNote(const QString& v) { m_note = v; }
    void setDeadline(QDateTime v) { m_deadline = v; }
    void setEnabled(bool v) { m_enabled = v; }
    void setImportant(bool v) { m_important = v; }
    void setUrgent(bool v) { m_urgent = v; }
    void setFixedTime(bool v) { m_fixedTime = v; }
    void setStructured(bool v) { m_structured = v; }
    void setSubtasks(const QList<RoutineSubtask>& v) { m_subtasks = v; }
    void setDurationMinutes(int v) { m_durationMinutes = v; }
    void setWeeklyFrequency(int v) { m_weeklyFrequency = v; }

    QJsonObject toJson() const;
    static RoutineTask fromJson(const QJsonObject& obj);

private:
    QString    m_id;
    QString    m_name;
    QTime      m_startTime;
    QTime      m_endTime;
    RepeatType m_repeatType = RepeatType::Daily;
    QList<int> m_weekDays;
    RoutineType m_type = RoutineType::Other;
    TaskCategory m_category = TaskCategory::Study;
    QString    m_note;
    QDateTime  m_deadline;
    bool       m_enabled = true;
    bool       m_important = false;
    bool       m_urgent = false;
    bool       m_fixedTime = true;       // 旧数据默认固定时间
    bool       m_structured = false;
    QList<RoutineSubtask> m_subtasks;
    int        m_durationMinutes = 60;
    int        m_weeklyFrequency = 3;    // 弹性模式的每周目标次数
};
