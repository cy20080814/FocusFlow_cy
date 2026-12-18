#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include "services/ScheduleService.h"

class CourseManager;
class RoutineTaskManager;
class DataService;

// 业务管理层：时间安排管理（规划文档 5.1 / 模块五 5.6）
// 管理已有日程记录，供复盘和每日空闲时长统计使用。
class ScheduleManager
{
public:
    explicit ScheduleManager(CourseManager* courseManager = nullptr,
                             RoutineTaskManager* routineTaskManager = nullptr,
                             DataService* dataService = nullptr);

    bool addItem(const ScheduleItem& item);
    bool removeItem(const QString& id);
    bool updateItem(const ScheduleItem& item);
    QList<ScheduleItem> all() const { return m_items; }
    QList<ScheduleItem> itemsOnDate(QDate date) const;

    void load();                                       // schedule.json
    void save();                                       // schedule.json
    DataService* dataService() const { return m_dataService; }

private:
    bool hasFixedConflict(const ScheduleItem& item) const;

    QList<ScheduleItem> m_items;
    CourseManager*       m_courseManager = nullptr;
    RoutineTaskManager*  m_routineTaskManager = nullptr;
    DataService*         m_dataService = nullptr;
};
