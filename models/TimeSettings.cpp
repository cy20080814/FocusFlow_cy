#include "models/TimeSettings.h"

#include <algorithm>

bool TimeBlock::isValid() const
{
    return !name.trimmed().isEmpty()
        && begin.isValid() && end.isValid() && begin < end;
}

QJsonObject PlanningPeriod::toJson() const
{
    QJsonArray items;
    for (const QString& plan : plans) items.append(plan);
    return {{QStringLiteral("start_date"), startDate.toString(Qt::ISODate)},
            {QStringLiteral("end_date"), endDate.toString(Qt::ISODate)},
            {QStringLiteral("plans"), items}};
}

PlanningPeriod PlanningPeriod::fromJson(const QJsonObject& obj)
{
    PlanningPeriod period;
    period.startDate = QDate::fromString(obj.value(QStringLiteral("start_date")).toString(), Qt::ISODate);
    period.endDate = QDate::fromString(obj.value(QStringLiteral("end_date")).toString(), Qt::ISODate);
    for (const QJsonValue& value : obj.value(QStringLiteral("plans")).toArray())
        if (value.isString() && !value.toString().trimmed().isEmpty())
            period.plans.append(value.toString());
    return period;
}

QJsonObject TimeBlock::toJson() const
{
    return QJsonObject{
        {QStringLiteral("name"), name},
        {QStringLiteral("begin"), begin.toString(Qt::ISODate)},
        {QStringLiteral("end"), end.toString(Qt::ISODate)},
        {QStringLiteral("is_rest"), isRest}
    };
}

TimeBlock TimeBlock::fromJson(const QJsonObject& obj)
{
    TimeBlock block;
    block.name   = obj.value(QStringLiteral("name")).toString();
    block.begin  = QTime::fromString(obj.value(QStringLiteral("begin")).toString(), Qt::ISODate);
    block.end    = QTime::fromString(obj.value(QStringLiteral("end")).toString(), Qt::ISODate);
    block.isRest = obj.value(QStringLiteral("is_rest")).toBool();
    return block;
}

TimeSettings::TimeSettings()
{
    // 规划文档 2.1 给出的每日时间框架示例
    m_blocks = {
        { QStringLiteral("起床、洗漱"), QTime(7, 0),  QTime(8, 0),  true  },
        { QStringLiteral("上午时间"),   QTime(8, 0),  QTime(12, 0), false },
        { QStringLiteral("午休"),       QTime(12, 0), QTime(14, 0), true  },
        { QStringLiteral("下午时间"),   QTime(14, 0), QTime(18, 0), false },
        { QStringLiteral("晚餐"),       QTime(18, 0), QTime(19, 0), true  },
        { QStringLiteral("晚间时间"),   QTime(19, 0), QTime(23, 0), false }
    };
    m_planningPeriods = {{QDate::currentDate(), QDate::currentDate().addDays(6), QStringList()}};
}

bool TimeSettings::isValid() const
{
    if (!m_dayBegin.isValid() || !m_dayEnd.isValid() || m_dayBegin >= m_dayEnd)
        return false;
    if (m_granularity != 30 && m_granularity != 60)
        return false;
    for (const TimeBlock& block : m_blocks) {
        if (!block.isValid())
            return false;
    }
    for (int i = 0; i < m_planningPeriods.size(); ++i) {
        if (!m_planningPeriods.at(i).isValid()) return false;
        for (int j = i + 1; j < m_planningPeriods.size(); ++j)
            if (m_planningPeriods.at(i).startDate <= m_planningPeriods.at(j).endDate
                && m_planningPeriods.at(j).startDate <= m_planningPeriods.at(i).endDate)
                return false;
    }
    return true;
}

QList<QPair<QTime, QTime>> TimeSettings::availableRanges() const
{
    QList<QPair<QTime, QTime>> rests;
    for (const TimeBlock& block : m_blocks) {
        if (block.isRest && block.isValid())
            rests.append(qMakePair(block.begin, block.end));
    }
    std::sort(rests.begin(), rests.end(),
              [](const QPair<QTime, QTime>& a, const QPair<QTime, QTime>& b) {
                  return a.first < b.first;
              });
    // 合并重叠的休息段
    QList<QPair<QTime, QTime>> merged;
    for (const auto& rest : rests) {
        if (!merged.isEmpty() && rest.first <= merged.last().second)
            merged.last().second = qMax(merged.last().second, rest.second);
        else
            merged.append(rest);
    }

    QList<QPair<QTime, QTime>> result;
    QTime cursor = m_dayBegin;
    for (const auto& rest : merged) {
        if (rest.second <= cursor || rest.first >= m_dayEnd)
            continue;
        if (rest.first > cursor)
            result.append(qMakePair(cursor, qMin(rest.first, m_dayEnd)));
        cursor = qMax(cursor, rest.second);
        if (cursor >= m_dayEnd)
            break;
    }
    if (cursor < m_dayEnd)
        result.append(qMakePair(cursor, m_dayEnd));
    return result;
}

QJsonObject TimeSettings::toJson() const
{
    QJsonArray array;
    for (const TimeBlock& block : m_blocks)
        array.append(block.toJson());
    QJsonArray plannerArray;
    for (const PlanningPeriod& period : m_planningPeriods)
        plannerArray.append(period.toJson());
    return QJsonObject{
        {QStringLiteral("day_begin"), m_dayBegin.toString(Qt::ISODate)},
        {QStringLiteral("day_end"), m_dayEnd.toString(Qt::ISODate)},
        {QStringLiteral("granularity"), m_granularity},
        {QStringLiteral("blocks"), array},
        {QStringLiteral("planning_periods"), plannerArray},
        {QStringLiteral("preferences"), m_preferences.toJson()}
    };
}

TimeSettings TimeSettings::fromJson(const QJsonObject& obj)
{
    TimeSettings settings;
    settings.m_preferences = AppPreferences::fromJson(
        obj.value(QStringLiteral("preferences")).toObject());
    if (obj.isEmpty())
        return settings;                     // 首次启动：使用默认时间框架
    settings.m_dayBegin = QTime::fromString(obj.value(QStringLiteral("day_begin")).toString(), Qt::ISODate);
    settings.m_dayEnd   = QTime::fromString(obj.value(QStringLiteral("day_end")).toString(), Qt::ISODate);
    settings.m_granularity = obj.value(QStringLiteral("granularity")).toInt(30);
    if (!settings.m_dayBegin.isValid())
        settings.m_dayBegin = QTime(7, 0);
    if (!settings.m_dayEnd.isValid())
        settings.m_dayEnd = QTime(23, 0);
    if (settings.m_granularity != 30 && settings.m_granularity != 60)
        settings.m_granularity = 30;

    settings.m_blocks.clear();
    const QJsonArray array = obj.value(QStringLiteral("blocks")).toArray();
    for (const QJsonValue& value : array) {
        if (!value.isObject())
            continue;
        const TimeBlock block = TimeBlock::fromJson(value.toObject());
        if (block.isValid())
            settings.m_blocks.append(block);
    }
    if (obj.contains(QStringLiteral("planning_periods"))) {
        settings.m_planningPeriods.clear();
        const QJsonArray plannerArray = obj.value(QStringLiteral("planning_periods")).toArray();
        for (const QJsonValue& value : plannerArray) {
            if (!value.isObject()) continue;
            const PlanningPeriod period = PlanningPeriod::fromJson(value.toObject());
            if (period.isValid()) settings.m_planningPeriods.append(period);
        }
    }
    if (settings.m_blocks.isEmpty()) {
        const AppPreferences prefs = settings.m_preferences;
        settings = TimeSettings();           // 数据损坏时回退到默认框架，但保留软件偏好
        settings.m_preferences = prefs;
    }
    return settings;
}
