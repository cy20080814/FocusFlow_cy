#pragma once

#include <QJsonObject>
#include <QString>
#include <QTime>

// 课程数据模型（规划文档「模块一：周课程表管理」）
// 课程表是整个软件的基础时间数据，为时间管理/排程提供固定占用时间。
class Course
{
public:
    Course() = default;
    explicit Course(QString id) : m_id(std::move(id)) {}

    const QString& id() const { return m_id; }
    const QString& name() const { return m_name; }
    int dayOfWeek() const { return m_dayOfWeek; }        // 1 = 周一 ... 7 = 周日
    QTime startTime() const { return m_startTime; }
    QTime endTime() const { return m_endTime; }
    const QString& location() const { return m_location; }
    const QString& note() const { return m_note; }
    const QString& color() const { return m_color; }      // 不同课程使用不同颜色

    void setId(const QString& v) { m_id = v; }
    void setName(const QString& v) { m_name = v; }
    void setDayOfWeek(int v) { m_dayOfWeek = v; }
    void setStartTime(QTime v) { m_startTime = v; }
    void setEndTime(QTime v) { m_endTime = v; }
    void setLocation(const QString& v) { m_location = v; }
    void setNote(const QString& v) { m_note = v; }
    void setColor(const QString& v) { m_color = v; }

    // 数据合法性：名称非空、星期 1~7、起止时间有效且开始早于结束
    bool isValid() const;
    // 与另一门课程是否构成时间冲突（同星期且时间区间重叠）
    bool overlaps(const Course& other) const;

    QJsonObject toJson() const;
    static Course fromJson(const QJsonObject& obj);

private:
    QString m_id;
    QString m_name;
    int     m_dayOfWeek = 1;
    QTime   m_startTime;
    QTime   m_endTime;
    QString m_location;
    QString m_note;
    QString m_color;
};
