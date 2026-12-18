#pragma once

#include <QDate>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>

class TaskManager;
class StudyRecordManager;
class DeadlineManager;
class ScheduleManager;

// 模块六 6.1：每日复盘统计（全部基于实际执行记录，不把排程结果当作完成）
struct DailyStats
{
    QDate   date;
    int     plannedCount = 0;        // 计划任务数
    int     completedCount = 0;      // 今日完成任务数
    int     partialCount = 0;
    int     notStartedCount = 0;     // 未完成任务数
    int     plannedMinutes = 0;      // 今日计划学习时长
    int     actualMinutes = 0;       // 今日实际学习时长
    double  completionRate = 0;      // 计划完成率
    QString note;                    // 今日个人备注

    QJsonObject toJson() const;
};

// 模块六 6.2：每周复盘统计（7 个统计维度 + 三种可视化所需序列）
struct WeeklyStats
{
    QDate weekStart;
    QDate weekEnd;
    int totalMinutes = 0;                  // 总学习时长（实际投入）
    QMap<QString, int> subjectMinutes;     // 科目学习时长
    QList<int> dailyMinutes;               // 7 天每日实际学习时长（柱状图）
    QList<double> dailyCompletion;         // 7 天每日任务完成率（完成度网格）
    int completedTasks = 0;                // 任务完成数量
    int dueTasks = 0;                      // 到期任务数
    double completionRate = 0;             // 任务完成率
    int overdueTasks = 0;                  // 任务延期数量（超 DDL 未完成）
    int plannedTaskCount = 0;              // 计划任务数
    int executedPlannedCount = 0;          // 实际完成的计划任务数
    double plannedExecRate = 0;            // 计划执行率
    int plannedMinutes = 0;                // 已安排时间
    int actualMinutes = 0;                 // 实际投入时间
    double timeUtilization = 0;            // 时间利用情况

    QJsonObject toJson() const;
};

// 业务管理层：学习统计（规划文档 6.2 / 5.1）
// 只读取各 Manager 的公开查询接口做汇总计算，不修改数据、不碰 UI、不调用 AI。
class StatisticsManager
{
public:
    explicit StatisticsManager(StudyRecordManager* recordManager = nullptr,
                               TaskManager* taskManager = nullptr,
                               DeadlineManager* deadlineManager = nullptr,
                               ScheduleManager* scheduleManager = nullptr);

    DailyStats  dailyStats(QDate date) const;
    WeeklyStats weeklyStats(QDate weekStart) const;
    QString     weeklyTextSummary(QDate weekStart) const;   // 规则性总结，不调用 AI

    QJsonObject computeDailySummary(QDate date) const { return dailyStats(date).toJson(); }
    QJsonObject computeWeeklySummary(QDate weekStart) const { return weeklyStats(weekStart).toJson(); }

    TaskManager* taskManager() const { return m_taskManager; }
    StudyRecordManager* studyRecordManager() const { return m_recordManager; }
    DeadlineManager* deadlineManager() const { return m_deadlineManager; }
    ScheduleManager* scheduleManager() const { return m_scheduleManager; }

private:
    // 任务的有效截止时间：DDL 关联优先，回退任务自身 deadline
    QDateTime effectiveDue(const QString& taskId) const;

    StudyRecordManager* m_recordManager = nullptr;
    TaskManager*        m_taskManager = nullptr;
    DeadlineManager*    m_deadlineManager = nullptr;
    ScheduleManager*    m_scheduleManager = nullptr;
};
