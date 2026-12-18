#pragma once

#include <QList>
#include <QString>

#include "models/Task.h"

class DataService;

// 业务管理层：普通学习任务管理（规划文档 3.1 / 5.1）
class TaskManager
{
public:
    explicit TaskManager(DataService* dataService = nullptr);

    bool add(const Task& task);
    bool update(const Task& task);
    bool remove(const QString& id);
    Task findById(const QString& id) const;
    QList<Task> all() const { return m_tasks; }
    QList<Task> byQuadrant(Quadrant q) const;         // 四象限筛选
    QList<Task> bySubject(const QString& subject) const;
    QList<Task> withDeadlineBefore(QDateTime time) const;   // 截止日期筛选
    QList<Task> sortedByPriority(bool ascending = true) const;
    QList<Task> sortedByDeadline(bool ascending = true) const;
    bool markCompleted(const QString& id, int actualMinutes = 0);

    void load();                                      // tasks.json → 内存
    void save();                                      // 内存 → tasks.json
    DataService* dataService() const { return m_dataService; }

private:
    QList<Task>  m_tasks;
    DataService* m_dataService = nullptr;
};
