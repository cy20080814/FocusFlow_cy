#pragma once

#include <QDate>
#include <QList>

#include "services/ScheduleService.h"   // TimeSlot

class DataService;
class CourseManager;
class RoutineTaskManager;
class TaskManager;
class DeadlineManager;
class ScheduleManager;
class StatisticsManager;
class StudyRecordManager;
class BackupService;
class TimeSettings;

// 依赖聚合上下文（框架阶段的自然扩展）
// MainWindow 持有核心服务层与业务管理层的实例，各页面只持有 AppContext*，
// 避免为每个页面写一长串构造参数，后续模块也无需改动主窗口装配代码。
struct AppContext
{
    DataService*       dataService = nullptr;
    ScheduleService*   scheduleService = nullptr;
    CourseManager*     courseManager = nullptr;
    RoutineTaskManager* routineTaskManager = nullptr;
    TaskManager*       taskManager = nullptr;
    DeadlineManager*   deadlineManager = nullptr;
    ScheduleManager*   scheduleManager = nullptr;
    StatisticsManager* statisticsManager = nullptr;
    StudyRecordManager* studyRecordManager = nullptr;  // 模块六：实际学习记录
    BackupService*     backupService = nullptr;        // 模块七：备份/恢复/导出
    TimeSettings*      timeSettings = nullptr;      // 从 settings.json 载入

    // 模块二 2.3：某天的可排程范围 / 固定占用 / 空闲区间
    QList<TimeSlot> availableRangesOnDate(QDate date) const;
    QList<TimeSlot> occupiedSlotsOnDate(QDate date) const;
    QList<TimeSlot> freeSlotsOnDate(QDate date) const;
};
