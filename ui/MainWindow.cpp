#include "ui/MainWindow.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPalette>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include "managers/CourseManager.h"
#include "managers/DeadlineManager.h"
#include "managers/RoutineTaskManager.h"
#include "managers/ScheduleManager.h"
#include "managers/StatisticsManager.h"
#include "managers/StudyRecordManager.h"
#include "managers/TaskManager.h"
#include "models/TimeSettings.h"
#include "services/AppContext.h"
#include "services/BackupService.h"
#include "services/DataService.h"
#include "services/ScheduleService.h"

#include "ui/DashboardWidget.h"
#include "ui/DailyReviewWidget.h"
#include "ui/SettingsWidget.h"
#include "ui/TaskWidget.h"
#include "ui/TimeWidget.h"
#include "ui/WeeklyReviewWidget.h"
#include "ui/WeeklyWidget.h"

MainWindow::MainWindow(const QString& dataDir, QWidget* parent)
    : QMainWindow(parent)
{
    // 核心服务层
    m_dataService     = std::make_unique<DataService>(dataDir);
    m_scheduleService = std::make_unique<ScheduleService>();

    // 业务管理层（依赖按规划文档 5.1「核心类之间的关系」注入）
    m_courseManager      = std::make_unique<CourseManager>(m_dataService.get());
    m_routineTaskManager = std::make_unique<RoutineTaskManager>(m_dataService.get());
    m_taskManager        = std::make_unique<TaskManager>(m_dataService.get());
    m_deadlineManager    = std::make_unique<DeadlineManager>(m_dataService.get(),
                                                             m_taskManager.get());
    m_scheduleManager    = std::make_unique<ScheduleManager>(m_courseManager.get(),
                                                            m_routineTaskManager.get(),
                                                            m_dataService.get());
    m_studyRecordManager = std::make_unique<StudyRecordManager>(m_dataService.get(),
                                                                m_taskManager.get());
    m_backupService      = std::make_unique<BackupService>(m_dataService.get());
    m_statisticsManager  = std::make_unique<StatisticsManager>(m_studyRecordManager.get(),
                                                              m_taskManager.get(),
                                                              m_deadlineManager.get(),
                                                              m_scheduleManager.get());
    m_timeSettings       = std::make_unique<TimeSettings>(
        TimeSettings::fromJson(m_dataService->loadObject(QStringLiteral("settings.json"))));

    // 启动时加载本地数据
    m_courseManager->load();        // courses.json（模块一）
    m_routineTaskManager->load();   // routine_tasks.json（模块二）
    m_taskManager->load();          // tasks.json（模块三）
    m_deadlineManager->load();      // deadlines.json（模块四，加载后同步任务关联）
    m_scheduleManager->load();      // 保留既有日程记录，供每日复盘和空闲时长统计使用
    m_studyRecordManager->load();   // study_records.json（模块六，实际执行记录与每日备注）

    // 模块七 7.3：启动时按偏好定期备份，并在事件循环开始后提示损坏文件
    m_backupService->maybeAutoBackup();

    // 装配依赖上下文，供各页面访问业务层
    m_context.dataService        = m_dataService.get();
    m_context.scheduleService    = m_scheduleService.get();
    m_context.courseManager      = m_courseManager.get();
    m_context.routineTaskManager = m_routineTaskManager.get();
    m_context.taskManager        = m_taskManager.get();
    m_context.deadlineManager    = m_deadlineManager.get();
    m_context.scheduleManager    = m_scheduleManager.get();
    m_context.statisticsManager  = m_statisticsManager.get();
    m_context.studyRecordManager = m_studyRecordManager.get();
    m_context.backupService      = m_backupService.get();
    m_context.timeSettings       = m_timeSettings.get();

    buildUi();
    applyStyle();

    QTimer::singleShot(0, this, [this]() {
        QStringList broken;
        for (const DataFileInfo& info : m_dataService->inspectFiles())
            if (info.exists && !info.valid)
                broken.append(QStringLiteral("· %1：%2").arg(info.fileName, info.error));
        if (broken.isEmpty())
            return;
        QMessageBox::warning(this, QStringLiteral("本地数据文件异常"),
            QStringLiteral("启动时发现以下数据文件无法正常读取：\n%1\n\n"
                           "本次加载已跳过损坏文件。可到「设置 → 本地数据管理」从备份恢复。")
                .arg(broken.join(QStringLiteral("\n"))));
    });

    setWindowTitle(QStringLiteral("FocusFlow — 本地个人学习与时间管理"));
    resize(1180, 760);
    setMinimumSize(900, 600);
    statusBar()->showMessage(QStringLiteral("模块七 本地数据管理  |  本地数据目录: %1").arg(dataDir));
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("appShell"));
    auto* layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 左侧导航栏
    auto* sidebar = new QWidget(central);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(210);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(12, 20, 12, 12);
    sidebarLayout->setSpacing(12);

    auto* brand = new QLabel(QStringLiteral("FocusFlow"), sidebar);
    brand->setObjectName(QStringLiteral("brand"));

    m_navList = new QListWidget(sidebar);
    m_navList->setObjectName(QStringLiteral("navList"));
    m_navList->setFocusPolicy(Qt::NoFocus);

    sidebarLayout->addWidget(brand);
    sidebarLayout->addWidget(m_navList, 1);

    // 右侧内容区域
    m_stack = new QStackedWidget(central);
    m_stack->setObjectName(QStringLiteral("stack"));

    layout->addWidget(sidebar);
    layout->addWidget(m_stack, 1);
    setCentralWidget(central);

    buildNavigation();
    buildPages();
    connect(m_navList, &QListWidget::currentRowChanged,
            m_stack, &QStackedWidget::setCurrentIndex);
    m_navList->setCurrentRow(0);
}

void MainWindow::buildNavigation()
{
    // 规划文档 4.1「主界面导航结构」
    const QStringList pages = {
        QStringLiteral("首页 Dashboard"),
        QStringLiteral("周计划 Weekly"),
        QStringLiteral("任务 Tasks"),
        QStringLiteral("时间管理 Time"),
        QStringLiteral("每日复盘 Daily Review"),
        QStringLiteral("每周复盘 Weekly Review"),
        QStringLiteral("设置 Settings")
    };
    const QList<QStyle::StandardPixmap> icons = {
        QStyle::SP_DesktopIcon, QStyle::SP_FileDialogListView,
        QStyle::SP_FileDialogContentsView, QStyle::SP_FileDialogDetailedView,
        QStyle::SP_DialogApplyButton, QStyle::SP_FileDialogInfoView, QStyle::SP_FileDialogDetailedView
    };
    for (int i = 0; i < pages.size(); ++i) {
        auto* item = new QListWidgetItem(style()->standardIcon(icons.at(i)), pages.at(i));
        m_navList->addItem(item);
    }
}

void MainWindow::buildPages()
{
    m_stack->addWidget(new DashboardWidget(&m_context, this));
    m_stack->addWidget(new WeeklyWidget(&m_context, this));
    m_stack->addWidget(new TaskWidget(&m_context, this));
    m_stack->addWidget(new TimeWidget(&m_context, this));
    m_stack->addWidget(new DailyReviewWidget(&m_context, this));
    m_stack->addWidget(new WeeklyReviewWidget(&m_context, this));
    m_stack->addWidget(new SettingsWidget(&m_context, this));
}

void MainWindow::applyStyle()
{
    // Windows 深色模式下 Qt 默认调色板会把未显式设背景的容器（滚动区 viewport、
    // 卡片之间的中间 QWidget 等）渲染成黑色，与深色文字叠加后完全看不清。
    // 这里统一固定为浅色主题：Fusion 风格 + 浅色调色板 + QSS 全量白底。
    QPalette pal = qApp->palette();
    pal.setColor(QPalette::Window,          QColor(0xf3, 0xf6, 0xf7));
    pal.setColor(QPalette::WindowText,      QColor(0x27, 0x36, 0x40));
    pal.setColor(QPalette::Base,            QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::AlternateBase,   QColor(0xf5, 0xf8, 0xf8));
    pal.setColor(QPalette::Text,            QColor(0x27, 0x36, 0x40));
    pal.setColor(QPalette::Button,          QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::ButtonText,      QColor(0x27, 0x36, 0x40));
    pal.setColor(QPalette::Light,           QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::Midlight,         QColor(0xf1, 0xf5, 0xf5));
    pal.setColor(QPalette::Mid,             QColor(0xd6, 0xe0, 0xe0));
    pal.setColor(QPalette::Dark,            QColor(0x9a, 0xa8, 0xac));
    pal.setColor(QPalette::Shadow,          QColor(0x73, 0x80, 0x84));
    pal.setColor(QPalette::ToolTipBase,     QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::ToolTipText,     QColor(0x1f, 0x29, 0x37));
    pal.setColor(QPalette::Highlight,       QColor(0x4a, 0x83, 0x7d));
    pal.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::BrightText,      QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::PlaceholderText, QColor(0x9c, 0xa3, 0xaf));
    pal.setColor(QPalette::Link,            QColor(0x4a, 0x83, 0x7d));
    pal.setColor(QPalette::Disabled, QPalette::Text,        QColor(0x9c, 0xa3, 0xaf));
    pal.setColor(QPalette::Disabled, QPalette::WindowText,  QColor(0x9c, 0xa3, 0xaf));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText,  QColor(0x9c, 0xa3, 0xaf));
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        qApp->setStyle(fusion);
    qApp->setPalette(pal);

    qApp->setStyleSheet(QString::fromUtf8(R"qss(
QWidget {
    font-family: "Microsoft YaHei", "Segoe UI", sans-serif;
    font-size: 14px;
    color: #273640;
    background-color: transparent;
}
QMainWindow, #appShell, #stack { background: #f3f6f7; }
QDialog, QMessageBox, QInputDialog, QFileDialog, QColorDialog { color: #273640; background-color: #f3f6f7; }
QDialog > QWidget, QMessageBox > QWidget, QInputDialog > QWidget, QFileDialog > QWidget { color: #273640; background-color: #f3f6f7; }
QMessageBox QLabel, QInputDialog QLabel, QFileDialog QLabel { color: #273640; background-color: transparent; }
QMessageBox QPushButton, QInputDialog QPushButton, QFileDialog QPushButton { color: #273640; background-color: #ffffff; border: 1px solid #d6e0e0; border-radius: 7px; padding: 6px 12px; }
QMessageBox QPushButton:hover, QInputDialog QPushButton:hover, QFileDialog QPushButton:hover { background-color: #edf5f3; }
QFileDialog QListView, QFileDialog QTreeView, QFileDialog QTableView { color: #273640; background-color: #ffffff; alternate-background-color: #f5f8f8; selection-background-color: #e5f0ee; selection-color: #294a47; }
#sidebar { background: #fbfcfc; border-right: 1px solid #e0e7e8; }
#brand { font-size: 22px; font-weight: bold; color: #3d7772; padding: 0 8px; }
#version { font-size: 12px; color: #849198; padding: 0 8px 8px 8px; }
#navList { border: none; background: transparent; }
#navList::item { padding: 11px 14px; border-radius: 9px; border-left: 3px solid transparent; margin: 2px 0; color: #53636b; }
#navList::item:hover { background: #edf4f3; }
#navList::item:selected { background: #e5f0ee; border-left: 3px solid #4a837d; color: #315f5b; font-weight: bold; }
#pageTitle { font-size: 24px; font-weight: bold; color: #263941; }
#card, #ddlPanel, #statCard, #chartCard, #summaryCard, #settingsCard { background: #ffffff; border: 1px solid #e1e8e8; border-radius: 12px; }
#cardTitle { font-size: 16px; font-weight: bold; color: #3d7772; }
#placeholder, #hint { color: #718087; }
#hint { font-size: 12px; }
QStatusBar { color: #718087; background: #fbfcfc; border-top: 1px solid #e1e8e8; }
QPushButton { background: #ffffff; border: 1px solid #d6e0e0; border-radius: 8px; padding: 7px 12px; }
QPushButton:hover { background: #edf5f3; border-color: #a7c4bf; }
QPushButton:pressed { background: #e2eeeb; }
QPushButton:focus { background: #f4f8f7; border: 1px solid #6b9a94; }
QToolButton { color: #273640; background: #ffffff; border: 1px solid #d6e0e0; border-radius: 6px; padding: 4px; }
QToolButton:hover, QToolButton:focus { background: #edf5f3; border-color: #a7c4bf; }
QToolButton:pressed, QToolButton:checked { color: #315f5b; background: #e2eeeb; }
QPushButton:disabled { color: #aab4b8; background: #f4f6f6; border-color: #e4e9e9; }
#primaryButton { background: #4a837d; color: #ffffff; border: 1px solid #4a837d; font-weight: bold; }
#primaryButton:hover { background: #3d716c; border-color: #3d716c; }
#weeklyScroll { background: #ffffff; border: 1px solid #e1e8e8; border-radius: 12px; }
QLineEdit, QComboBox, QDateEdit, QDateTimeEdit, QTimeEdit, QSpinBox, QPlainTextEdit { background: #ffffff; border: 1px solid #d7e0e1; border-radius: 7px; padding: 5px 8px; selection-background-color: #d8eae6; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QDateTimeEdit:focus, QTimeEdit:focus, QSpinBox:focus, QPlainTextEdit:focus { border: 1px solid #6b9a94; }
QTabWidget::pane { border: 1px solid #e1e8e8; border-radius: 10px; background: #ffffff; top: -1px; }
QTabBar::tab { padding: 9px 18px; border-bottom: 3px solid transparent; color: #718087; background: transparent; }
QTabBar::tab:hover { color: #3d7772; background: #eef4f3; }
QTabBar::tab:selected { color: #356b66; font-weight: bold; border-bottom: 3px solid #4a837d; }
QTableWidget { background: #ffffff; alternate-background-color: #f7f9f9; border: 1px solid #e1e8e8; border-radius: 9px; gridline-color: #edf1f1; font-size: 13px; }
QTableWidget::item { padding: 7px 8px; }
#taskOverviewTable, #taskListTable { background: #ffffff; border: 1px solid #e1e9e8; border-radius: 11px; gridline-color: transparent; selection-background-color: #e7f1ef; selection-color: #294a47; }
#taskOverviewTable::item, #taskListTable::item { padding: 10px 12px; border: none; }
#taskOverviewTable::item:selected, #taskListTable::item:selected { background: #e7f1ef; color: #294a47; }
#taskOverviewTable QHeaderView::section, #taskListTable QHeaderView::section { background: #f3f7f6; color: #52656b; border: none; border-bottom: 1px solid #e1e9e8; padding: 10px 12px; font-weight: bold; }
QTableWidget::item:selected { background: #e5f0ee; color: #294a47; }
QHeaderView::section { background: #f1f5f5; border: none; padding: 8px; font-weight: bold; color: #52656b; }
#ddlTitle { font-size: 18px; font-weight: bold; color: #9a6b35; }
#completedToggle { color: #53636b; font-weight: bold; padding: 7px 4px; border: none; }
#completedToggle:hover { color: #356b66; background: #f2f6f5; }
#ddlStat { color: #718087; font-size: 12px; }
/* 模块六：学习复盘 */
#summaryCard { background: #edf5f2; border-color: #cdded9; }
#weekRangeLabel { color: #718087; font-size: 13px; }
#weeklySummaryText { color: #3d716c; font-size: 14px; }
#weeklyHighlightCard { background: #f0f6f3; border: 1px solid #d7e7e0; border-radius: 12px; }
#weeklyHighlightEdit { background: #ffffff; border: 1px solid #d7e0e1; border-radius: 8px; padding: 8px; }
#weeklyDaySummary { background: #f7f9f8; border: 1px solid #e4eae8; border-radius: 8px; padding: 8px; color: #53636b; }
#weeklyCalendar { background: #ffffff; border: 0; }
#weeklyCalendar QWidget { background: #ffffff; color: #273640; }
#weeklyCalendar QToolButton { color: #273640; background: #f5f8f8; border: 1px solid #e1e8e8; border-radius: 6px; padding: 4px; }
#weeklyCalendar QToolButton:hover { background: #edf5f3; }
#weeklyCalendar QSpinBox { background: #ffffff; color: #273640; border: 1px solid #d7e0e1; border-radius: 5px; padding: 2px 4px; }
#weeklyCalendar QAbstractItemView { background: #ffffff; color: #273640; selection-background-color: #4a837d; selection-color: #ffffff; }
#dailyStatsText { color: #53636b; font-size: 13px; }
#noteStatus, #weeklyContent { color: #4a837d; }
#dailyProgressBar { border: 1px solid #cbded9; border-radius: 9px; background: #edf5f2; text-align: center; color: #356b66; }
#dailyProgressBar::chunk { background: #6c9d92; border-radius: 8px; }
#subjectDetailTable, #dailyTimelineTable { border: 1px solid #e5e7eb; border-radius: 6px; gridline-color: #eef1f5; }
#reviewDateEdit, #weekDateEdit { background: #ffffff; border: 1px solid #d7e0e1; border-radius: 7px; padding: 4px 8px; }
#dailyNoteEdit { border: 1px solid #d7e0e1; border-radius: 8px; background: #ffffff; padding: 6px; }
#prevDayButton, #nextDayButton, #todayButton, #prevWeekButton, #nextWeekButton, #thisWeekButton { background: #ffffff; border: 1px solid #d1d5db; }
#saveNoteButton, #refreshRecordsButton { background: #4a837d; color: #ffffff; border: 1px solid #4a837d; }
#saveNoteButton:hover, #refreshRecordsButton:hover { background: #3d716c; }
#removeRecordButton { color: #b65353; }
/* 模块七：本地数据管理 / 设置页 */
#settingsScroll { background: #f3f6f7; border: 1px solid #e1e8e8; border-radius: 12px; }
#settingsSummaryLabel { color: #53636b; font-size: 13px; }
#settingsStatusLabel { font-size: 13px; }
#dataFileTable, #backupTable { border: 1px solid #e5e7eb; border-radius: 6px; gridline-color: #eef1f5; }
#createBackupButton, #savePreferencesButton { background: #ffffff; color: #273640; border: 1px solid #d6e0e0; font-weight: normal; }
#createBackupButton:hover, #savePreferencesButton:hover { background: #edf5f3; border-color: #a7c4bf; }
#createBackupButton:pressed, #savePreferencesButton:pressed { background: #e2eeeb; }
#createBackupButton:focus, #savePreferencesButton:focus { background: #f4f8f7; border: 1px solid #6b9a94; }
#restoreBackupButton, #exportDataButton { background: #ffffff; border: 1px solid #d6e0e0; }
#exportDataButton { border-color: #adc5c1; }
#validateDataButton { background: #edf4f3; border: 1px solid #bfd3cf; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 3px; }
QScrollBar::handle:vertical { background: #ccd8d8; border-radius: 5px; min-height: 24px; }
QScrollBar::handle:vertical:hover { background: #a9bdbc; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
)qss"));
}
