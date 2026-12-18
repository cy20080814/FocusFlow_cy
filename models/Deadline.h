#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// DDL 紧急程度（规划文档 4.2 展示规则）
// 已逾期：红色；24 小时内：橙红色；3 天内：橙色；3 天以上：普通；已完成：灰绿
enum class DeadlineUrgency { Overdue, Within24Hours, Within3Days, Later, Completed };

// DDL 数据模型（规划文档「模块四：DDL 管理」4.1 / 4.3）
// 一个 DDL 可以关联一个或多个任务；一个任务只能关联一个 DDL；
// 没有 DDL 的任务允许存在，DDL 也可以独立存在（不需要安排学习时间）。
class Deadline
{
public:
    Deadline() = default;
    explicit Deadline(QString id) : m_id(std::move(id)) {}

    const QString& id() const { return m_id; }
    const QString& title() const { return m_title; }
    QDateTime due() const { return m_due; }
    const QStringList& taskIds() const { return m_taskIds; }
    bool completed() const { return m_completed; }
    QDateTime completedAt() const { return m_completedAt; }
    const QString& note() const { return m_note; }
    // 是否需要为这个 DDL 安排学习时间；false 表示「独立 DDL」（不需要排程）
    bool needsScheduling() const { return m_needsScheduling; }
    // 未关联任何学习任务的 DDL 也可视为独立事项
    bool isIndependent() const { return m_taskIds.isEmpty() || !m_needsScheduling; }

    bool isValid() const;                       // 名称非空 + 截止时间有效
    qint64 secondsRemaining(QDateTime now = QDateTime::currentDateTime()) const;
    int daysRemaining(QDateTime now = QDateTime::currentDateTime()) const;
    DeadlineUrgency urgency(QDateTime now = QDateTime::currentDateTime()) const;
    QString remainingText(QDateTime now = QDateTime::currentDateTime()) const;
    QString statusText(QDateTime now = QDateTime::currentDateTime()) const;

    void setId(const QString& v) { m_id = v; }
    void setTitle(const QString& v) { m_title = v; }
    void setDue(QDateTime v) { m_due = v; }
    void setTaskIds(const QStringList& v) { m_taskIds = v; }
    void setCompleted(bool v) { m_completed = v; }
    void setCompletedAt(QDateTime v) { m_completedAt = v; }
    void setNote(const QString& v) { m_note = v; }
    void setNeedsScheduling(bool v) { m_needsScheduling = v; }

    QJsonObject toJson() const;
    static Deadline fromJson(const QJsonObject& obj);

private:
    QString     m_id;
    QString     m_title;
    QDateTime   m_due;
    QStringList m_taskIds;
    bool        m_completed = false;
    QDateTime   m_completedAt;
    QString     m_note;
    bool        m_needsScheduling = true;
};
