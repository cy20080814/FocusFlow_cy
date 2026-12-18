#pragma once

#include <QDate>
#include <QList>
#include <QRect>
#include <QString>
#include <QTime>
#include <QWidget>

#include "models/Course.h"
#include "services/ScheduleService.h"   // TimeSlot

// 周课程表视图（规划文档 1.2「周课程表展示」）
// 星期一至星期日为横向维度，时间段为纵向维度；课程块按时间排布、按课程着色，
// 点击课程块可查看和修改课程信息。
class WeeklyScheduleView : public QWidget
{
    Q_OBJECT
public:
    explicit WeeklyScheduleView(QWidget* parent = nullptr);

    void setCourses(const QList<Course>& courses);
    void setFreeSlots(const QList<TimeSlot>& freeSlots); // 空闲时间标注（规划文档 2.3）
    void setWeekStart(QDate monday);                 // 表头显示该周日期
    void setDayRange(QTime begin, QTime end);        // 显示范围，默认 07:00—23:00

    QSize sizeHint() const override;

signals:
    void courseClicked(const QString& courseId);
    void emptyAreaClicked(int dayOfWeek, QTime time);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    struct Block {
        QRect  rect;
        Course course;
    };

    void   rebuildBlocks();
    QRect  blockRect(const Course& course) const;
    QColor courseColor(const Course& course) const;
    int    minutesFromBegin(QTime time) const;
    int    totalHeight() const;

    QList<Course>   m_courses;
    QList<TimeSlot> m_freeSlots;
    QList<Block>    m_blocks;
    QDate         m_weekStart;
    QTime         m_dayBegin = QTime(7, 0);
    QTime         m_dayEnd   = QTime(23, 0);

    static constexpr int kHourHeight   = 56;
    static constexpr int kHeaderHeight = 46;
    static constexpr int kTimeWidth    = 66;
    static constexpr int kDayWidth     = 144;
};
