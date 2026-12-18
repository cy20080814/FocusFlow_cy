#include "ui/WeeklyWidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QVBoxLayout>

#include "managers/CourseManager.h"
#include "services/AppContext.h"
#include "ui/CourseEditDialog.h"
#include "ui/WeeklyScheduleView.h"

QDate WeeklyWidget::mondayOf(QDate date)
{
    // Qt：周一 dayOfWeek() == 1
    return date.addDays(1 - date.dayOfWeek());
}

WeeklyWidget::WeeklyWidget(AppContext* context, QWidget* parent)
    : QWidget(parent)
    , m_ctx(context)
    , m_weekStart(mondayOf(QDate::currentDate()))
{
    buildUi();
    refresh();
}

void WeeklyWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();                 // 时间管理页改动后，切回本页立即同步
}

void WeeklyWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 16);
    root->setSpacing(12);

    auto* pageTitle = new QLabel(QStringLiteral("周计划 Weekly"), this);
    pageTitle->setObjectName(QStringLiteral("pageTitle"));
    root->addWidget(pageTitle);

    // 工具栏：切换周次、添加课程
    auto* toolbar = new QHBoxLayout();
    toolbar->setSpacing(8);
    auto* prevButton = new QPushButton(QStringLiteral("‹ 上一周"), this);
    auto* thisButton = new QPushButton(QStringLiteral("本周"), this);
    auto* nextButton = new QPushButton(QStringLiteral("下一周 ›"), this);
    auto* addButton  = new QPushButton(QStringLiteral("+ 添加课程"), this);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    prevButton->setFixedWidth(90);
    thisButton->setFixedWidth(64);
    nextButton->setFixedWidth(90);
    addButton->setFixedWidth(120);

    m_weekLabel = new QLabel(this);
    m_weekLabel->setObjectName(QStringLiteral("cardTitle"));
    m_infoLabel = new QLabel(this);
    m_infoLabel->setObjectName(QStringLiteral("hint"));

    toolbar->addWidget(prevButton);
    toolbar->addWidget(thisButton);
    toolbar->addWidget(nextButton);
    toolbar->addSpacing(16);
    toolbar->addWidget(m_weekLabel);
    toolbar->addStretch(1);
    toolbar->addWidget(addButton);
    root->addLayout(toolbar);

    // 周视图（可滚动）
    m_view = new WeeklyScheduleView(this);
    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("weeklyScroll"));
    m_scroll->setWidgetResizable(false);
    m_scroll->setWidget(m_view);
    m_scroll->setFrameShape(QFrame::NoFrame);
    root->addWidget(m_scroll, 1);

    root->addWidget(m_infoLabel);

    connect(prevButton, &QPushButton::clicked, this, &WeeklyWidget::onPrevWeek);
    connect(thisButton, &QPushButton::clicked, this, &WeeklyWidget::onThisWeek);
    connect(nextButton, &QPushButton::clicked, this, &WeeklyWidget::onNextWeek);
    connect(addButton,  &QPushButton::clicked, this, [this]() { onAddCourse(); });
    connect(m_view, &WeeklyScheduleView::courseClicked, this, &WeeklyWidget::onCourseClicked);
    connect(m_view, &WeeklyScheduleView::emptyAreaClicked, this, &WeeklyWidget::onAddCourse);
}

void WeeklyWidget::refresh()
{
    const QList<Course> courses = (m_ctx && m_ctx->courseManager)
                                     ? m_ctx->courseManager->all() : QList<Course>();
    m_view->setCourses(courses);
    m_view->setWeekStart(m_weekStart);
    refreshFreeSlots();
    updateWeekLabel();
    m_infoLabel->setText(QStringLiteral("共 %1 门课程  |  淡绿色为空闲可安排时间  |  点击课程块查看/修改，点击空白区域在该时段快速添加；课程为每周固定框架，切换周次只改变日期表头")
                             .arg(courses.size()));
}

void WeeklyWidget::refreshFreeSlots()
{
    if (!m_ctx)
        return;
    QList<TimeSlot> weekFree;
    for (int d = 0; d < 7; ++d)
        weekFree.append(m_ctx->freeSlotsOnDate(m_weekStart.addDays(d)));
    m_view->setFreeSlots(weekFree);
}

void WeeklyWidget::updateWeekLabel()
{
    const QDate end = m_weekStart.addDays(6);
    m_weekLabel->setText(QStringLiteral("%1 年 %2 月 %3 日 — %4 月 %5 日")
                             .arg(m_weekStart.year())
                             .arg(m_weekStart.month()).arg(m_weekStart.day())
                             .arg(end.month()).arg(end.day()));
}

void WeeklyWidget::onPrevWeek()
{
    m_weekStart = m_weekStart.addDays(-7);
    updateWeekLabel();
    m_view->setWeekStart(m_weekStart);
    refreshFreeSlots();
}

void WeeklyWidget::onNextWeek()
{
    m_weekStart = m_weekStart.addDays(7);
    updateWeekLabel();
    m_view->setWeekStart(m_weekStart);
    refreshFreeSlots();
}

void WeeklyWidget::onThisWeek()
{
    m_weekStart = mondayOf(QDate::currentDate());
    updateWeekLabel();
    m_view->setWeekStart(m_weekStart);
    refreshFreeSlots();
}

void WeeklyWidget::onAddCourse(int dayOfWeek, QTime time)
{
    Course course;
    if (dayOfWeek >= 1 && dayOfWeek <= 7)
        course.setDayOfWeek(dayOfWeek);
    if (time.isValid()) {
        course.setStartTime(time);
        course.setEndTime(time.addSecs(90 * 60));    // 默认 90 分钟
    } else {
        course.setStartTime(QTime(8, 0));
        course.setEndTime(QTime(9, 40));
    }
    // 超出显示范围时收敛到 23:00
    if (course.endTime() > QTime(23, 0) || course.endTime() < course.startTime())
        course.setEndTime(QTime(23, 0));

    CourseEditDialog dialog(course, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!m_ctx || !m_ctx->courseManager || !m_ctx->courseManager->add(dialog.course())) {
        QMessageBox::warning(this, QStringLiteral("无法添加课程"),
                             QStringLiteral("数据不合法，或该时间段与已有课程冲突。\n请检查上课星期与起止时间。"));
        return;
    }
    refresh();
}

void WeeklyWidget::onCourseClicked(const QString& courseId)
{
    if (!m_ctx || !m_ctx->courseManager)
        return;
    const Course course = m_ctx->courseManager->findById(courseId);
    if (course.id().isEmpty())
        return;

    CourseEditDialog dialog(course, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    if (dialog.deleteRequested()) {
        const auto answer = QMessageBox::question(this, QStringLiteral("删除课程"),
            QStringLiteral("确定删除「%1」吗？").arg(course.name()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer == QMessageBox::Yes)
            m_ctx->courseManager->remove(courseId);
    } else if (!m_ctx->courseManager->update(dialog.course())) {
        QMessageBox::warning(this, QStringLiteral("无法保存课程"),
                             QStringLiteral("数据不合法，或该时间段与已有课程冲突。"));
    }
    refresh();
}
