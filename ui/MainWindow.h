#pragma once

#include <QMainWindow>
#include <QString>
#include <memory>

#include "services/AppContext.h"

class QListWidget;
class QStackedWidget;

class CourseManager;
class TaskManager;
class TimeSettings;
class RoutineTaskManager;
class DeadlineManager;
class ScheduleManager;
class StatisticsManager;
class StudyRecordManager;
class BackupService;
class DataService;
class ScheduleService;

// GUI 界面层：左侧导航栏 + 右侧内容区域（规划文档 4.1）
// 主窗口持有核心服务层与业务管理层实例，后续各页面按需注入依赖。
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(const QString& dataDir, QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void buildUi();
    void buildNavigation();
    void buildPages();
    void applyStyle();

    // 核心服务层
    std::unique_ptr<DataService>     m_dataService;
    std::unique_ptr<ScheduleService> m_scheduleService;

    // 业务管理层
    std::unique_ptr<CourseManager>       m_courseManager;
    std::unique_ptr<RoutineTaskManager>  m_routineTaskManager;
    std::unique_ptr<TaskManager>         m_taskManager;
    std::unique_ptr<DeadlineManager>     m_deadlineManager;
    std::unique_ptr<ScheduleManager>     m_scheduleManager;
    std::unique_ptr<StatisticsManager>   m_statisticsManager;
    std::unique_ptr<StudyRecordManager>  m_studyRecordManager;
    std::unique_ptr<BackupService>       m_backupService;
    std::unique_ptr<TimeSettings>        m_timeSettings;

    // 各页面共享的依赖上下文
    AppContext m_context;

    // 界面层
    QListWidget*    m_navList = nullptr;
    QStackedWidget* m_stack = nullptr;
};
