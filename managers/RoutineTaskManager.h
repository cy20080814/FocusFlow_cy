#pragma once

#include <QList>
#include <QString>

#include "models/RoutineTask.h"

class DataService;

// 业务管理层：常驻任务管理（规划文档 2.2）
// 常驻任务参与空闲时间计算，是排程的固定占用时间来源之一。
class RoutineTaskManager
{
public:
    explicit RoutineTaskManager(DataService* dataService = nullptr);

    bool add(const RoutineTask& task);
    bool update(const RoutineTask& task);
    bool remove(const QString& id);
    RoutineTask findById(const QString& id) const;
    QList<RoutineTask> all() const { return m_tasks; }
    QList<RoutineTask> onDay(int dayOfWeek) const;    // 周期性重复展开到指定星期

    void load();                                      // routine_tasks.json → 内存
    void save();                                      // 内存 → routine_tasks.json
    DataService* dataService() const { return m_dataService; }

private:
    QList<RoutineTask> m_tasks;
    DataService*       m_dataService = nullptr;
};
