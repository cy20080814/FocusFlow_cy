#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>
#include <QTime>
#include <QDate>
#include <QStringList>

#include "models/AppPreferences.h"

// 自定义时间段（规划文档 2.1「自定义时间段」）
// isRest 为 true 的段（午休、晚餐等）不参与任务安排。
struct TimeBlock
{
    QString name;
    QTime   begin;
    QTime   end;
    bool    isRest = false;

    bool isValid() const;
    QJsonObject toJson() const;
    static TimeBlock fromJson(const QJsonObject& obj);
};

struct PlanningPeriod
{
    QDate startDate;
    QDate endDate;
    QStringList plans; // 用户自行概括的阶段方向，不关联普通任务数据

    bool isValid() const { return startDate.isValid() && endDate.isValid() && startDate <= endDate; }
    QJsonObject toJson() const;
    static PlanningPeriod fromJson(const QJsonObject& obj);
};

// 每日时间框架与软件时间偏好（settings.json，规划文档 7.2）
class TimeSettings
{
public:
    TimeSettings();                                   // 载入文档 2.1 示例的默认时间框架

    QTime dayBegin() const { return m_dayBegin; }
    QTime dayEnd() const { return m_dayEnd; }
    int granularity() const { return m_granularity; } // 30 或 60 分钟
    const QList<TimeBlock>& blocks() const { return m_blocks; }
    const QList<PlanningPeriod>& planningPeriods() const { return m_planningPeriods; }
    const AppPreferences& preferences() const { return m_preferences; }

    void setDayBegin(QTime v) { m_dayBegin = v; }
    void setDayEnd(QTime v) { m_dayEnd = v; }
    void setGranularity(int v) { m_granularity = v; }
    void setBlocks(const QList<TimeBlock>& v) { m_blocks = v; }
    void setPlanningPeriods(const QList<PlanningPeriod>& v) { m_planningPeriods = v; }
    void setPreferences(const AppPreferences& v) { m_preferences = v; }

    bool isValid() const;
    // 扣除休息段之后，一天中可用于安排任务的时间区间（QTime 对，供服务层转成 TimeSlot）
    QList<QPair<QTime, QTime>> availableRanges() const;

    QJsonObject toJson() const;
    static TimeSettings fromJson(const QJsonObject& obj);

private:
    QTime          m_dayBegin = QTime(7, 0);
    QTime          m_dayEnd   = QTime(23, 0);
    int            m_granularity = 30;
    QList<TimeBlock> m_blocks;
    QList<PlanningPeriod> m_planningPeriods;
    AppPreferences m_preferences;
};
