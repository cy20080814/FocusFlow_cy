#pragma once

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>

#include "models/Course.h"
#include "models/RoutineTask.h"
#include "models/TimeSettings.h"

// 空闲时间区间（规划文档 2.3 / V0.6）
struct TimeSlot
{
    QDateTime begin;
    QDateTime end;
    QString   note;

    bool isValid() const { return begin.isValid() && end.isValid() && begin < end; }
    int  minutes() const { return isValid() ? int(begin.secsTo(end) / 60) : 0; }
};

// 日程安排项（规划文档 5.5 / V0.7）
struct ScheduleItem
{
    QString   id;
    QString   taskId;               // 关联的学习任务，可为空
    QString   routineTaskId;        // 弹性常驻任务的来源，可为空
    QString   routineSubtaskId;
    QString   title;
    QDateTime begin;
    QDateTime end;
    bool      locked = false;       // 兼容已保存日程数据的旧版锁定标记
    bool      confirmed = false;    // 日程确认状态；确认项参与占用时间计算
    QString   source;               // "manual" / "auto"
};

// 核心日程服务：提供空闲时段和已保存日程冲突计算。
class ScheduleService
{
public:
    ScheduleService() = default;

    // 模块二 2.3「空闲时间标注」三件套：
    // 1) 把每日时间框架（扣除休息段）映射到具体日期
    static QList<TimeSlot> availableRangesOnDate(QDate date, const TimeSettings& settings);
    // 2) 汇总固定占用：课程 + 常驻任务 + 已手动安排/已确认的安排
    static QList<TimeSlot> occupiedSlotsOnDate(QDate date,
                                               const QList<Course>& courses,
                                               const QList<RoutineTask>& routines,
                                               const QList<ScheduleItem>& items);
    // 3) 空闲时间 = 可排程范围 - 固定占用（区间合并后相减）
    QList<TimeSlot> calculateFreeSlots(const QList<TimeSlot> &dailyRanges,
                                      const QList<TimeSlot> &occupied) const;

    // 时间冲突检测
    static bool hasConflict(const ScheduleItem &item, const QList<ScheduleItem> &existing);

};
