#include "services/ScheduleService.h"

#include <algorithm>

namespace {
// 合并重叠时间区间，说明文字合并保留
QList<TimeSlot> mergeSlots(QList<TimeSlot> input)
{
    std::sort(input.begin(), input.end(),
              [](const TimeSlot& a, const TimeSlot& b) { return a.begin < b.begin; });
    QList<TimeSlot> merged;
    for (const TimeSlot& slot : input) {
        if (!slot.isValid())
            continue;
        if (!merged.isEmpty() && slot.begin <= merged.last().end) {
            TimeSlot& last = merged.last();
            last.end = qMax(last.end, slot.end);
            if (!slot.note.isEmpty() && !last.note.contains(slot.note))
                last.note += QStringLiteral(" / ") + slot.note;
        } else {
            merged.append(slot);
        }
    }
    return merged;
}
} // namespace

QList<TimeSlot> ScheduleService::availableRangesOnDate(QDate date, const TimeSettings& settings)
{
    QList<TimeSlot> result;
    // TimeSettings 已经扣除了休息段；这里把每天重复的时分区间映射到具体日期。
    const QList<QPair<QTime, QTime>> ranges = settings.availableRanges();
    for (const auto& range : ranges) {
        TimeSlot slot{ QDateTime(date, range.first), QDateTime(date, range.second),
                       QStringLiteral("可安排任务") };
        if (slot.isValid())
            result.append(slot);
    }
    return result;
}

QList<TimeSlot> ScheduleService::occupiedSlotsOnDate(QDate date,
                                                     const QList<Course>& courses,
                                                     const QList<RoutineTask>& routines,
                                                     const QList<ScheduleItem>& items)
{
    QList<TimeSlot> result;
    const int dayOfWeek = date.dayOfWeek();

    // 收集当天固定占用，随后统一合并重叠区间，避免重复扣除。
    for (const Course& c : courses) {
        if (c.dayOfWeek() != dayOfWeek)
            continue;
        TimeSlot slot{ QDateTime(date, c.startTime()), QDateTime(date, c.endTime()),
                       QStringLiteral("课程：%1").arg(c.name()) };
        if (slot.isValid())
            result.append(slot);
    }
    for (const RoutineTask& r : routines) {
        if (!r.fixedTime() || !r.occursOn(dayOfWeek))
            continue;
        TimeSlot slot{ QDateTime(date, r.startTime()), QDateTime(date, r.endTime()),
                       QStringLiteral("常驻任务：%1").arg(r.name()) };
        if (slot.isValid())
            result.append(slot);
    }
    for (const ScheduleItem& item : items) {
        // 只有手动安排或已确认的历史日程才占用空闲时间；待确认记录不计入。
        const bool effective = item.confirmed || item.source == QStringLiteral("manual");
        if (!effective || item.begin.date() != date)
            continue;
        TimeSlot slot{ item.begin, item.end, QStringLiteral("已安排：%1").arg(item.title) };
        if (slot.isValid())
            result.append(slot);
    }
    return mergeSlots(result);
}

QList<TimeSlot> ScheduleService::calculateFreeSlots(const QList<TimeSlot> &dailyRanges,
                                                   const QList<TimeSlot> &occupied) const
{
    QList<TimeSlot> result;
    const QList<TimeSlot> occ = mergeSlots(occupied);
    for (const TimeSlot& range : dailyRanges) {
        if (!range.isValid())
            continue;
        // cursor 始终表示当前尚未检查的起点；每个占用区间前的空隙就是可用时间。
        QDateTime cursor = range.begin;
        for (const TimeSlot& o : occ) {
            if (o.end <= cursor || o.begin >= range.end)
                continue;
            if (o.begin > cursor) {
                TimeSlot free{ cursor, qMin(o.begin, range.end), QStringLiteral("可安排任务") };
                if (free.isValid())
                    result.append(free);
            }
            cursor = qMax(cursor, o.end);
            if (cursor >= range.end)
                break;
        }
        if (cursor < range.end) {
            TimeSlot free{ cursor, range.end, QStringLiteral("可安排任务") };
            if (free.isValid())
                result.append(free);
        }
    }
    return result;
}

bool ScheduleService::hasConflict(const ScheduleItem &item, const QList<ScheduleItem> &existing)
{
    for (const ScheduleItem &other : existing) {
        if (item.begin < other.end && other.begin < item.end)
            return true;
    }
    return false;
}

