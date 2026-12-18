#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include "models/Deadline.h"

class DataService;
class TaskManager;

// 业务管理层：DDL 管理（规划文档 4.1 / 4.2 / 4.3）
// 关联规则：一个 DDL 可关联一个或多个任务；一个任务只能关联一个 DDL；
// 没有 DDL 的任务、不关联任何任务的独立 DDL 都允许存在。
// 关联以 DDL 的 task_ids 为准，并同步回 Task::deadlineId，保证双向一致。
class DeadlineManager
{
public:
    explicit DeadlineManager(DataService* dataService = nullptr,
                             TaskManager* taskManager = nullptr);

    bool add(const Deadline& deadline);
    bool update(const Deadline& deadline);
    bool remove(const QString& id);
    Deadline findById(const QString& id) const;
    QList<Deadline> all() const { return m_deadlines; }

    // DDL 区：未完成，按距离截止日期从近到远排序（逾期排最前）
    QList<Deadline> activeDeadlines(QDateTime now = QDateTime::currentDateTime()) const;
    // 已完成区：按完成日期从新到旧排序；已完成项不出现在 DDL 区
    QList<Deadline> completedDeadlines() const;
    // 临期提醒：未完成且截止时间在 withinDays 天内（含逾期）
    QList<Deadline> upcoming(int withinDays = 3,
                             QDateTime now = QDateTime::currentDateTime()) const;
    bool markCompleted(const QString& id, bool completed = true);

    // 某个任务已关联的 DDL id（ignoreDeadlineId 用于编辑时排除自身）
    QString deadlineIdForTask(const QString& taskId,
                              const QString& ignoreDeadlineId = QString()) const;
    bool isTaskAvailable(const QString& taskId,
                         const QString& ignoreDeadlineId = QString()) const;

    void load();                                        // deadlines.json → 内存
    void save();                                        // 内存 → deadlines.json
    DataService* dataService() const { return m_dataService; }

private:
    bool validateLinks(const Deadline& deadline, const QString& ignoreDeadlineId) const;
    void syncTaskLinks(const Deadline& before, const Deadline& after);
    void rebuildTaskLinks();

    QList<Deadline> m_deadlines;
    DataService*    m_dataService = nullptr;
    TaskManager*    m_taskManager = nullptr;
};
