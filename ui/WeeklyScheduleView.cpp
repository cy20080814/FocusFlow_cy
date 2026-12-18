#include "ui/WeeklyScheduleView.h"

#include <QFontMetrics>
#include <QHash>
#include <QMouseEvent>
#include <QPainter>

namespace {
const char* const kWeekNames[7] = { "周一", "周二", "周三", "周四", "周五", "周六", "周日" };

// 课程块配色：浅底深边，保证文字可读（规划文档 1.2「不同课程可以使用不同颜色」）
const char* const kPalette[] = {
    "#3b82f6", "#10b981", "#f59e0b", "#8b5cf6",
    "#ec4899", "#06b6d4", "#84cc16", "#f97316"
};
constexpr int kPaletteSize = 8;
}

WeeklyScheduleView::WeeklyScheduleView(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("weeklyScheduleView"));
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setMouseTracking(false);
    setMinimumSize(sizeHint());
}

int WeeklyScheduleView::minutesFromBegin(QTime time) const
{
    const int begin = m_dayBegin.hour() * 60 + m_dayBegin.minute();
    return time.hour() * 60 + time.minute() - begin;
}

int WeeklyScheduleView::totalHeight() const
{
    const int minutes = m_dayEnd.hour() * 60 + m_dayEnd.minute()
                      - (m_dayBegin.hour() * 60 + m_dayBegin.minute());
    return kHeaderHeight + (minutes * kHourHeight / 60) + 16;
}

QSize WeeklyScheduleView::sizeHint() const
{
    return QSize(kTimeWidth + 7 * kDayWidth, totalHeight());
}

QColor WeeklyScheduleView::courseColor(const Course& course) const
{
    const QColor custom(course.color());
    if (custom.isValid())
        return custom;
    const uint index = qHash(course.name()) % kPaletteSize;
    return QColor(kPalette[index]);
}

QRect WeeklyScheduleView::blockRect(const Course& course) const
{
    const int day = course.dayOfWeek() - 1;
    if (day < 0 || day > 6)
        return QRect();

    const int start = minutesFromBegin(course.startTime());
    const int end   = minutesFromBegin(course.endTime());
    if (end <= 0 || start >= (m_dayEnd.hour() * 60 + m_dayEnd.minute()
                              - m_dayBegin.hour() * 60 - m_dayBegin.minute()))
        return QRect();

    const int visibleStart = qMax(0, start);
    const int visibleEnd   = qMin(minutesFromBegin(m_dayEnd), end);
    const int x = kTimeWidth + day * kDayWidth + 3;
    const int y = kHeaderHeight + visibleStart * kHourHeight / 60;
    const int h = qMax(24, (visibleEnd - visibleStart) * kHourHeight / 60) - 4;
    return QRect(x, y, kDayWidth - 6, h);
}

void WeeklyScheduleView::rebuildBlocks()
{
    m_blocks.clear();
    for (const Course& course : m_courses) {
        const QRect rect = blockRect(course);
        if (rect.isValid() && !rect.isEmpty())
            m_blocks.append(Block{rect, course});
    }
}

void WeeklyScheduleView::setCourses(const QList<Course>& courses)
{
    m_courses = courses;
    rebuildBlocks();
    update();
}

void WeeklyScheduleView::setFreeSlots(const QList<TimeSlot>& freeSlots)
{
    m_freeSlots = freeSlots;
    update();
}

void WeeklyScheduleView::setWeekStart(QDate monday)
{
    m_weekStart = monday;
    update();
}

void WeeklyScheduleView::setDayRange(QTime begin, QTime end)
{
    if (!begin.isValid() || !end.isValid() || begin >= end)
        return;
    m_dayBegin = QTime(begin.hour(), begin.minute());
    m_dayEnd   = QTime(end.hour(), end.minute());
    setMinimumSize(sizeHint());
    resize(sizeHint());
    rebuildBlocks();
    update();
}

void WeeklyScheduleView::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(QStringLiteral("#ffffff")));

    const int width = kTimeWidth + 7 * kDayWidth;
    const int bottom = kHeaderHeight + minutesFromBegin(m_dayEnd) * kHourHeight / 60;
    const QDate today = QDate::currentDate();

    // 今日所在列淡色高亮
    if (m_weekStart.isValid()) {
        for (int d = 0; d < 7; ++d) {
            if (m_weekStart.addDays(d) == today) {
                p.fillRect(QRect(kTimeWidth + d * kDayWidth, kHeaderHeight, kDayWidth, bottom - kHeaderHeight),
                           QColor(QStringLiteral("#f0f7ff")));
                break;
            }
        }
    }

    // 空闲时间标注：淡绿色底纹（规划文档 2.3）
    const int dayMinutes = minutesFromBegin(m_dayEnd);
    for (const TimeSlot& slot : m_freeSlots) {
        const int day = slot.begin.date().dayOfWeek() - 1;
        if (day < 0 || day > 6)
            continue;
        const int s = qMax(0, minutesFromBegin(slot.begin.time()));
        const int e = qMin(dayMinutes, minutesFromBegin(slot.end.time()));
        if (e <= s)
            continue;
        const QRect area(kTimeWidth + day * kDayWidth + 1,
                         kHeaderHeight + s * kHourHeight / 60,
                         kDayWidth - 2, (e - s) * kHourHeight / 60);
        p.fillRect(area, QColor(16, 185, 129, 20));
    }

    // 小时网格线 + 时间标签
    QFont smallFont = p.font();
    smallFont.setPointSizeF(9.5);
    p.setFont(smallFont);
    const int beginMinutes = m_dayBegin.hour() * 60 + m_dayBegin.minute();
    for (int m = 0; m <= minutesFromBegin(m_dayEnd); m += 30) {
        const int y = kHeaderHeight + m * kHourHeight / 60;
        const bool isHour = (m % 60 == 0);
        p.setPen(isHour ? QColor(QStringLiteral("#d1d5db")) : QColor(QStringLiteral("#eef1f5")));
        p.drawLine(kTimeWidth, y, width, y);
        if (isHour) {
            const QTime t = QTime(0, 0).addSecs((beginMinutes + m) * 60);
            p.setPen(QColor(QStringLiteral("#6b7280")));
            p.drawText(QRect(0, y - 10, kTimeWidth - 8, 20), Qt::AlignRight | Qt::AlignVCenter,
                       t.toString(QStringLiteral("HH:mm")));
        }
    }

    // 列分隔线
    p.setPen(QColor(QStringLiteral("#d1d5db")));
    for (int d = 0; d <= 7; ++d) {
        const int x = kTimeWidth + d * kDayWidth;
        p.drawLine(x, kHeaderHeight, x, bottom);
    }

    // 表头（星期 + 日期）
    p.fillRect(QRect(0, 0, width, kHeaderHeight), QColor(QStringLiteral("#f8fafc")));
    p.setPen(QColor(QStringLiteral("#e5e7eb")));
    p.drawLine(0, kHeaderHeight, width, kHeaderHeight);
    QFont headerFont = p.font();
    headerFont.setBold(true);
    p.setFont(headerFont);
    for (int d = 0; d < 7; ++d) {
        QString label = QString::fromUtf8(kWeekNames[d]);
        if (m_weekStart.isValid()) {
            const QDate date = m_weekStart.addDays(d);
            label += QStringLiteral("\n%1/%2").arg(date.month()).arg(date.day());
        }
        const bool isToday = m_weekStart.isValid() && m_weekStart.addDays(d) == today;
        p.setPen(isToday ? QColor(QStringLiteral("#2563eb")) : QColor(QStringLiteral("#374151")));
        p.drawText(QRect(kTimeWidth + d * kDayWidth, 0, kDayWidth, kHeaderHeight),
                   Qt::AlignCenter, label);
    }

    // 课程块
    QFont courseFont = p.font();
    courseFont.setPointSizeF(10.0);
    QFont timeFont = p.font();
    timeFont.setPointSizeF(8.5);
    for (const Block& block : m_blocks) {
        const QColor base = courseColor(block.course);
        const QColor fill = QColor(base.red(), base.green(), base.blue(), 46);
        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawRoundedRect(block.rect, 6, 6);
        p.setPen(QPen(base, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(block.rect, 6, 6);
        // 左侧色条
        p.setPen(Qt::NoPen);
        p.setBrush(base);
        p.drawRoundedRect(QRect(block.rect.left(), block.rect.top(), 4, block.rect.height()), 2, 2);

        const QRect textRect = block.rect.adjusted(10, 5, -6, -4);
        if (textRect.height() < 16)
            continue;
        const QFontMetrics fm(courseFont);
        p.setFont(courseFont);
        p.setPen(QColor(QStringLiteral("#111827")));
        const QString name = fm.elidedText(block.course.name(), Qt::ElideRight, textRect.width());
        p.drawText(QRect(textRect.left(), textRect.top(), textRect.width(), 20),
                   Qt::AlignLeft | Qt::AlignVCenter, name);

        if (textRect.height() > 40) {
            p.setFont(timeFont);
            p.setPen(QColor(QStringLiteral("#4b5563")));
            const QString time = block.course.startTime().toString(QStringLiteral("HH:mm"))
                               + QStringLiteral("-")
                               + block.course.endTime().toString(QStringLiteral("HH:mm"));
            p.drawText(QRect(textRect.left(), textRect.top() + 20, textRect.width(), 18),
                       Qt::AlignLeft | Qt::AlignVCenter, time);
            if (!block.course.location().isEmpty() && textRect.height() > 60) {
                const QString loc = QFontMetrics(timeFont).elidedText(
                    block.course.location(), Qt::ElideRight, textRect.width());
                p.drawText(QRect(textRect.left(), textRect.top() + 38, textRect.width(), 18),
                           Qt::AlignLeft | Qt::AlignVCenter, loc);
            }
        }
    }
}

void WeeklyScheduleView::mousePressEvent(QMouseEvent* event)
{
    const QPoint pos = event->pos();
    for (int i = m_blocks.size() - 1; i >= 0; --i) {
        if (m_blocks.at(i).rect.contains(pos)) {
            emit courseClicked(m_blocks.at(i).course.id());
            return;
        }
    }

    const int column = (pos.x() - kTimeWidth) / kDayWidth;
    if (column < 0 || column > 6 || pos.y() < kHeaderHeight)
        return;
    const int beginMinutes = m_dayBegin.hour() * 60 + m_dayBegin.minute();
    int minutes = beginMinutes + (pos.y() - kHeaderHeight) * 60 / kHourHeight;
    minutes = (minutes / 30) * 30;                 // 按 30 分钟粒度对齐
    const int endMinutes = m_dayEnd.hour() * 60 + m_dayEnd.minute();
    if (minutes < beginMinutes || minutes >= endMinutes)
        return;
    emit emptyAreaClicked(column + 1, QTime(0, 0).addSecs(minutes * 60));
}
