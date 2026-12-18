#include "services/AppContext.h"

#include "managers/CourseManager.h"
#include "managers/RoutineTaskManager.h"
#include "managers/ScheduleManager.h"
#include "models/TimeSettings.h"
#include "services/ScheduleService.h"

QList<TimeSlot> AppContext::availableRangesOnDate(QDate date) const
{
    if (!scheduleService || !timeSettings)
        return QList<TimeSlot>();
    return scheduleService->availableRangesOnDate(date, *timeSettings);
}

QList<TimeSlot> AppContext::occupiedSlotsOnDate(QDate date) const
{
    if (!scheduleService)
        return QList<TimeSlot>();
    const QList<Course> courses = courseManager ? courseManager->all() : QList<Course>();
    const QList<RoutineTask> routines = routineTaskManager ? routineTaskManager->all() : QList<RoutineTask>();
    const QList<ScheduleItem> items = scheduleManager ? scheduleManager->all() : QList<ScheduleItem>();
    return scheduleService->occupiedSlotsOnDate(date, courses, routines, items);
}

QList<TimeSlot> AppContext::freeSlotsOnDate(QDate date) const
{
    if (!scheduleService)
        return QList<TimeSlot>();
    // 页面统一通过此入口取得空闲时间，保证周课表和每日复盘使用同一套扣除规则。
    return scheduleService->calculateFreeSlots(availableRangesOnDate(date),
                                               occupiedSlotsOnDate(date));
}
