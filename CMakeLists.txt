cmake_minimum_required(VERSION 3.16)

project(FocusFlow VERSION 0.1.0 LANGUAGES CXX)

# 规划文档：C++17 + Qt 6 本地桌面应用
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
# V0.9 每周统计图表需要 Charts，届时启用下面一行并在链接列表中加入 Qt6::Charts
# find_package(Qt6 REQUIRED COMPONENTS Widgets Charts)

qt_add_executable(FocusFlow WIN32
    main.cpp

    models/Course.h          models/Course.cpp
    models/Task.h            models/Task.cpp
    models/RoutineTask.h     models/RoutineTask.cpp
    models/Deadline.h        models/Deadline.cpp
    models/StudyRecord.h     models/StudyRecord.cpp
    models/TimeSettings.h    models/TimeSettings.cpp
    models/AppPreferences.h  models/AppPreferences.cpp

    managers/CourseManager.h        managers/CourseManager.cpp
    managers/TaskManager.h          managers/TaskManager.cpp
    managers/RoutineTaskManager.h   managers/RoutineTaskManager.cpp
    managers/DeadlineManager.h      managers/DeadlineManager.cpp
    managers/ScheduleManager.h      managers/ScheduleManager.cpp
    managers/StatisticsManager.h    managers/StatisticsManager.cpp
    managers/StudyRecordManager.h   managers/StudyRecordManager.cpp

    services/DataService.h       services/DataService.cpp
    services/ScheduleService.h       services/ScheduleService.cpp
    services/AppContext.h            services/AppContext.cpp
    services/BackupService.h         services/BackupService.cpp

    ui/MainWindow.h              ui/MainWindow.cpp
    ui/DashboardWidget.h         ui/DashboardWidget.cpp
    ui/WeeklyWidget.h            ui/WeeklyWidget.cpp
    ui/WeeklyScheduleView.h      ui/WeeklyScheduleView.cpp
    ui/CourseEditDialog.h        ui/CourseEditDialog.cpp
    ui/RoutineTaskEditDialog.h   ui/RoutineTaskEditDialog.cpp
    ui/TaskEditDialog.h          ui/TaskEditDialog.cpp
    ui/DeadlineEditDialog.h      ui/DeadlineEditDialog.cpp
    ui/TaskWidget.h              ui/TaskWidget.cpp
    ui/RoutineTaskWidget.h       ui/RoutineTaskWidget.cpp
    ui/TimeWidget.h              ui/TimeWidget.cpp
    ui/ReviewCharts.h            ui/ReviewCharts.cpp
    ui/RecordEditDialog.h        ui/RecordEditDialog.cpp
    ui/DailyReviewWidget.h       ui/DailyReviewWidget.cpp
    ui/WeeklyReviewWidget.h      ui/WeeklyReviewWidget.cpp
    ui/SettingsWidget.h          ui/SettingsWidget.cpp
)

target_link_libraries(FocusFlow PRIVATE Qt6::Widgets)
target_include_directories(FocusFlow PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(MSVC)
    target_compile_options(FocusFlow PRIVATE /utf-8)
endif()

set_target_properties(FocusFlow PROPERTIES OUTPUT_NAME "FocusFlow")
