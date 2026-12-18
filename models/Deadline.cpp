#include "models/Deadline.h"

namespace {
constexpr qint64 kSecondsPerDay = 86400;
constexpr qint64 kSecondsPerHour = 3600;
}

bool Deadline::isValid() const
{
    return !m_title.trimmed().isEmpty() && m_due.isValid();
}

qint64 Deadline::secondsRemaining(QDateTime now) const
{
    if (!m_due.isValid())
        return 0;
    return now.secsTo(m_due);
}

int Deadline::daysRemaining(QDateTime now) const
{
    return int(secondsRemaining(now) / kSecondsPerDay);
}

DeadlineUrgency Deadline::urgency(QDateTime now) const
{
    if (m_completed)
        return DeadlineUrgency::Completed;
    const qint64 seconds = secondsRemaining(now);
    if (seconds < 0)
        return DeadlineUrgency::Overdue;
    if (seconds <= kSecondsPerDay)
        return DeadlineUrgency::Within24Hours;
    if (seconds <= 3 * kSecondsPerDay)
        return DeadlineUrgency::Within3Days;
    return DeadlineUrgency::Later;
}

QString Deadline::remainingText(QDateTime now) const
{
    if (!m_due.isValid())
        return QStringLiteral("—");

    const qint64 seconds = secondsRemaining(now);
    const bool overdue = seconds < 0;
    qint64 rest = seconds < 0 ? -seconds : seconds;
    const int days = int(rest / kSecondsPerDay);
    rest %= kSecondsPerDay;
    const int hours = int(rest / kSecondsPerHour);
    const int minutes = int((rest % kSecondsPerHour) / 60);

    QString text;
    if (days > 0)
        text = QStringLiteral("%1 天").arg(days);
    if (hours > 0) {
        if (!text.isEmpty())
            text += QStringLiteral(" ");
        text += QStringLiteral("%1 小时").arg(hours);
    }
    if (days == 0 && minutes > 0) {
        if (!text.isEmpty())
            text += QStringLiteral(" ");
        text += QStringLiteral("%1 分钟").arg(minutes);
    }
    if (text.isEmpty())
        text = QStringLiteral("不足 1 分钟");

    return overdue ? QStringLiteral("已逾期 %1").arg(text) : text;
}

QString Deadline::statusText(QDateTime now) const
{
    switch (urgency(now)) {
    case DeadlineUrgency::Overdue:       return QStringLiteral("已逾期");
    case DeadlineUrgency::Within24Hours: return QStringLiteral("即将截止");
    case DeadlineUrgency::Within3Days:   return QStringLiteral("临近截止");
    case DeadlineUrgency::Later:         return QStringLiteral("待完成");
    case DeadlineUrgency::Completed:     return QStringLiteral("已完成");
    }
    return QString();
}

QJsonObject Deadline::toJson() const
{
    QJsonArray ids;
    for (const QString& id : m_taskIds)
        ids.append(id);
    return QJsonObject{
        {QStringLiteral("deadline_id"), m_id},
        {QStringLiteral("title"), m_title},
        {QStringLiteral("due"), m_due.toString(Qt::ISODate)},
        {QStringLiteral("task_ids"), ids},
        {QStringLiteral("completed"), m_completed},
        {QStringLiteral("completed_at"), m_completedAt.toString(Qt::ISODate)},
        {QStringLiteral("needs_scheduling"), m_needsScheduling},
        {QStringLiteral("note"), m_note}
    };
}

Deadline Deadline::fromJson(const QJsonObject& obj)
{
    Deadline d(obj.value(QStringLiteral("deadline_id")).toString());
    d.setTitle(obj.value(QStringLiteral("title")).toString());
    d.setDue(QDateTime::fromString(obj.value(QStringLiteral("due")).toString(), Qt::ISODate));
    QStringList ids;
    const QJsonArray arr = obj.value(QStringLiteral("task_ids")).toArray();
    for (const QJsonValue& v : arr)
        ids.append(v.toString());
    d.setTaskIds(ids);
    d.setCompleted(obj.value(QStringLiteral("completed")).toBool());
    d.setCompletedAt(QDateTime::fromString(obj.value(QStringLiteral("completed_at")).toString(), Qt::ISODate));
    // 旧版数据没有该键时默认需要排程（与成员默认值一致）
    d.setNeedsScheduling(obj.value(QStringLiteral("needs_scheduling")).toBool(true));
    d.setNote(obj.value(QStringLiteral("note")).toString());
    return d;
}
