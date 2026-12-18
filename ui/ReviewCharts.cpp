#include "ui/ReviewCharts.h"

#include <algorithm>
#include <cmath>

#include <QFont>
#include <QFontMetrics>
#include <QHash>
#include <QLinearGradient>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>

namespace {

const QColor kInk(0x1f, 0x29, 0x37);
const QColor kMuted(0x9c, 0xa3, 0xaf);
const QColor kGrid(0xe5, 0xe7, 0xeb);
constexpr double kPi = 3.14159265358979323846;

QString hoursLabel(int minutes)
{
    if (minutes <= 0)
        return QStringLiteral("0");
    const double h = minutes / 60.0;
    QString v = QString::number(h, 'f', 1);
    if (v.endsWith(QStringLiteral(".0")))
        v.chop(2);
    return v;
}

QString minutesText(int minutes)
{
    if (minutes < 60)
        return QStringLiteral("%1 分钟").arg(minutes);
    const int h = minutes / 60;
    const int m = minutes % 60;
    return m == 0 ? QStringLiteral("%1 小时").arg(h)
                  : QStringLiteral("%1 小时 %2 分钟").arg(h).arg(m);
}

} // namespace

// ------------------------------------------------------------------ 柱状图
BarChartWidget::BarChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(230);
}

QSize BarChartWidget::sizeHint() const
{
    return QSize(560, 240);
}

void BarChartWidget::setData(const QStringList& labels, const QList<int>& minutes)
{
    m_labels = labels;
    m_values = minutes;
    update();
}

void BarChartWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), Qt::white);

    const int n = qMin(m_labels.size(), m_values.size());
    if (n <= 0) {
        p.setPen(kMuted);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无学习记录"));
        return;
    }
    int maxMinutes = 0;
    for (int i = 0; i < n; ++i)
        maxMinutes = qMax(maxMinutes, m_values.at(i));
    const double top = qMax(60.0, std::ceil(maxMinutes / 60.0) * 60.0);  // 至少 1 小时刻度

    const int left = 44, right = 12, topPad = 22, bottom = 34;
    const QRect plot(left, topPad, qMax(10, width() - left - right),
                     qMax(10, height() - topPad - bottom));

    // 横向网格线与刻度（小时）
    QFont small = p.font();
    small.setPointSize(qMax(8, small.pointSize() - 2));
    p.setFont(small);
    for (int g = 0; g <= 4; ++g) {
        const int y = plot.bottom() - int(plot.height() * g / 4.0);
        p.setPen(QPen(kGrid, 1));
        p.drawLine(plot.left(), y, plot.right(), y);
        p.setPen(kMuted);
        p.drawText(QRect(0, y - 9, left - 6, 18), Qt::AlignRight | Qt::AlignVCenter,
                   QStringLiteral("%1h").arg(hoursLabel(int(top * g / 4.0))));
    }

    const double slot = double(plot.width()) / n;
    const double barW = qMin(46.0, slot * 0.6);
    for (int i = 0; i < n; ++i) {
        const int value = m_values.at(i);
        const double ratio = top > 0 ? value / top : 0.0;
        const int h = int(plot.height() * ratio);
        const double cx = plot.left() + slot * (i + 0.5);
        const QRectF bar(cx - barW / 2, plot.bottom() - h, barW, h);
        if (h > 0) {
            QLinearGradient grad(bar.topLeft(), bar.bottomLeft());
            grad.setColorAt(0, QColor(0x60, 0xa5, 0xfa));
            grad.setColorAt(1, QColor(0x25, 0x63, 0xeb));
            p.setPen(Qt::NoPen);
            p.setBrush(grad);
            p.drawRoundedRect(bar, 5, 5);
            p.setPen(kInk);
            p.drawText(QRectF(bar.left() - 16, bar.top() - 18, bar.width() + 32, 16),
                       Qt::AlignHCenter | Qt::AlignBottom, hoursLabel(value));
        }
        p.setPen(kMuted);
        p.drawText(QRectF(cx - slot / 2, plot.bottom() + 6, slot, 20),
                   Qt::AlignHCenter | Qt::AlignTop, m_labels.at(i));
    }
}

// ------------------------------------------------------------------ 饼图
QColor PieChartWidget::colorAt(int index)
{
    // 参考配图的多彩扇形（蓝 / 绿 / 紫 / 粉 / 橙 / 红 / 青 / 靛）
    static const QColor palette[] = {
        QColor(0x3b, 0x82, 0xf6), QColor(0x8b, 0xc3, 0x4a), QColor(0x9b, 0x59, 0xb6),
        QColor(0xec, 0x49, 0x99), QColor(0xf5, 0xa6, 0x23), QColor(0xef, 0x44, 0x44),
        QColor(0x14, 0xb8, 0xa6), QColor(0x63, 0x66, 0xf1), QColor(0xe9, 0x76, 0x06),
        QColor(0x06, 0xb6, 0xd4)
    };
    const int count = int(sizeof(palette) / sizeof(palette[0]));
    return palette[(index % count + count) % count];
}

QList<QColor> PieChartWidget::colors() const
{
    QList<QColor> result;
    for (int i = 0; i < m_data.size(); ++i)
        result.append(colorAt(i));
    return result;
}

PieChartWidget::PieChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(230);
}

QSize PieChartWidget::sizeHint() const
{
    return QSize(300, 240);
}

void PieChartWidget::setData(const QList<QPair<QString, int>>& data)
{
    m_data = data;
    update();
}

void PieChartWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), Qt::white);

    int total = 0;
    for (const auto& d : m_data)
        total += qMax(0, d.second);
    if (total <= 0 || m_data.isEmpty()) {
        p.setPen(kMuted);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无科目学习数据"));
        return;
    }

    const int side = qMin(width() - 20, height() - 20);
    QRectF pie((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    pie.adjust(6, 6, -6, -6);

    int startAngle = 90 * 16;   // 从 12 点方向开始
    QFont small = p.font();
    small.setPointSize(qMax(8, small.pointSize() - 2));
    p.setFont(small);
    for (int i = 0; i < m_data.size(); ++i) {
        const int value = qMax(0, m_data.at(i).second);
        if (value <= 0)
            continue;
        const int span = int(-360.0 * 16 * value / total);
        p.setBrush(colorAt(i));
        p.setPen(QPen(Qt::white, 2));
        p.drawPie(pie, startAngle, span);

        const double mid = (startAngle + span / 2.0) / 16.0 * kPi / 180.0;
        const double rx = pie.width() * 0.31, ry = pie.height() * 0.31;
        const QPointF label(pie.center().x() + rx * std::cos(mid),
                            pie.center().y() - ry * std::sin(mid));
        const int pct = int(100.0 * value / total + 0.5);
        p.setPen(Qt::white);
        p.drawText(QRectF(label.x() - 30, label.y() - 10, 60, 20),
                   Qt::AlignCenter, QStringLiteral("%1%").arg(pct));
        startAngle += span;
    }
    // 中心留白，形成环形，参考配图观感
    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    const double inner = pie.width() * 0.44;
    p.drawEllipse(QRectF(pie.center().x() - inner / 2, pie.center().y() - inner / 2,
                         inner, inner));
    p.setPen(kInk);
    QFont centerFont = p.font();
    centerFont.setBold(true);
    centerFont.setPointSize(centerFont.pointSize() + 2);
    p.setFont(centerFont);
    p.drawText(QRectF(pie.center().x() - inner / 2, pie.center().y() - inner / 2,
                      inner, inner),
               Qt::AlignCenter, hoursLabel(total) + QStringLiteral("h"));
}

// ------------------------------------------------------------------ 完成度网格
int CompletionGridWidget::completionLevel(double rate, bool hasPlan)
{
    if (!hasPlan)
        return -1;                          // Started（灰）
    if (rate >= 0.999)
        return 4;                           // Complete
    if (rate >= 0.6)
        return 3;                           // Partial（浅绿）
    if (rate >= 0.3)
        return 2;                           // 黄
    return 1;                               // 橙
}

QColor CompletionGridWidget::completionColor(double rate, bool hasPlan)
{
    // 参考配图：Started 灰 → 橙 → 黄 → 浅绿(Partial) → 深绿(Complete)
    static const QColor palette[] = {
        QColor(0xe5, 0xe7, 0xeb), QColor(0xf5, 0x9e, 0x0b), QColor(0xfa, 0xd7, 0x15),
        QColor(0xa3, 0xe6, 0x35), QColor(0x22, 0xc5, 0x5e)
    };
    const int level = completionLevel(rate, hasPlan);
    return palette[qBound(0, level < 0 ? 0 : level, 4)];
}

CompletionGridWidget::CompletionGridWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(210);
}

QSize CompletionGridWidget::sizeHint() const
{
    return QSize(420, 220);
}

void CompletionGridWidget::setData(const QList<QDate>& dates, const QList<double>& completion,
                                  QDate highlight)
{
    m_dates = dates;
    m_completion = completion;
    m_highlight = highlight;
    update();
}

void CompletionGridWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), Qt::white);

    const int n = qMin(m_dates.size(), m_completion.size());
    QFont small = p.font();
    small.setPointSize(qMax(8, small.pointSize() - 2));
    p.setFont(small);

    const int rows = qMax(1, int(std::ceil(n / 7.0)));
    const int headH = 24;
    const int legendH = 30;
    const double cw = (width() - 20) / 7.0;
    const double ch = qMin(60.0, double(height() - headH - legendH - 10) / rows);
    const QStringList headers = { QStringLiteral("日"), QStringLiteral("一"),
                                  QStringLiteral("二"), QStringLiteral("三"),
                                  QStringLiteral("四"), QStringLiteral("五"),
                                  QStringLiteral("六") };
    p.setPen(kMuted);
    for (int c = 0; c < 7; ++c)
        p.drawText(QRectF(10 + c * cw, 2, cw, headH), Qt::AlignCenter, headers.at(c));

    for (int i = 0; i < n; ++i) {
        const QDate date = m_dates.at(i);
        const int col = date.dayOfWeek() % 7;      // 周日=0 ... 周六=6
        const int row = i / 7;
        const double rate = m_completion.at(i);
        const bool hasPlan = rate >= 0;
        QRectF cell(10 + col * cw + 4, headH + row * ch + 3, cw - 8, ch - 6);
        const QColor color = completionColor(rate, hasPlan);
        p.setBrush(color);
        if (m_highlight.isValid() && date == m_highlight)
            p.setPen(QPen(QColor(0x11, 0x82, 0x33), 2));
        else
            p.setPen(Qt::NoPen);
        p.drawRoundedRect(cell, 9, 9);

        // 日期数字：深色格用白字，浅色格用深字
        const int level = completionLevel(rate, hasPlan);
        p.setPen(level >= 3 ? Qt::white : kInk);
        QFont numFont = p.font();
        numFont.setPointSize(qMax(10, numFont.pointSize() + 3));
        p.setFont(numFont);
        p.drawText(cell, Qt::AlignCenter, QString::number(date.day()));
        p.setFont(small);
        if (m_highlight.isValid() && date == m_highlight) {
            p.setBrush(kInk);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(cell.center().x(), cell.bottom() - 7), 2, 2);
        }
    }

    // 图例：Started → 橙 → 黄 → Partial → Complete（与配图 5 档一致）
    const double ly = height() - legendH + 4;
    const double sampleRates[] = { 0.0, 0.1, 0.45, 0.75, 1.0 };
    const QString legendText[] = { QStringLiteral("Started"), QStringLiteral("少量"),
                                   QStringLiteral("过半"), QStringLiteral("Partial"),
                                   QStringLiteral("Complete") };
    double lx = 12;
    for (int i = 0; i < 5; ++i) {
        const bool hasPlan = i != 0;
        p.setBrush(completionColor(sampleRates[i], hasPlan));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(lx, ly + 3, 14, 14), 4, 4);
        p.setPen(kMuted);
        p.drawText(QRectF(lx + 18, ly, 74, 20),
                   Qt::AlignLeft | Qt::AlignVCenter, legendText[i]);
        lx += 92;
    }
}

// ------------------------------------------------------------------ 活动热力图
QColor ActivityHeatmapWidget::heatColor(int minutes, int maxMinutes)
{
    // 参考配图：米白 → 橙 → 深橙（Less → More）
    static const QColor palette[] = {
        QColor(0xf3, 0xf4, 0xf6), QColor(0xfe, 0xd7, 0xaa), QColor(0xfb, 0x92, 0x3c),
        QColor(0xea, 0x58, 0x0c), QColor(0x9a, 0x34, 0x12)
    };
    if (minutes <= 0 || maxMinutes <= 0)
        return palette[0];
    const double r = double(minutes) / maxMinutes;
    if (r < 0.25) return palette[1];
    if (r < 0.5)  return palette[2];
    if (r < 0.8)  return palette[3];
    return palette[4];
}

ActivityHeatmapWidget::ActivityHeatmapWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(170);
}

QSize ActivityHeatmapWidget::sizeHint() const
{
    return QSize(560, 180);
}

void ActivityHeatmapWidget::setData(const QList<QDate>& dates, const QList<int>& minutes)
{
    m_dates = dates;
    m_minutes = minutes;
    update();
}

void ActivityHeatmapWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(0xfd, 0xf8, 0xf3));   // 参考配图的暖米色底

    const int n = qMin(m_dates.size(), m_minutes.size());
    if (n <= 0) {
        p.setPen(kMuted);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无活动记录"));
        return;
    }
    int maxMinutes = 0;
    for (int i = 0; i < n; ++i)
        maxMinutes = qMax(maxMinutes, m_minutes.at(i));

    // 按「周一起始的周」分列，7 行（周一..周日）
    const QDate firstMonday = m_dates.first().addDays(-(m_dates.first().dayOfWeek() - 1));
    const QDate last = m_dates.last();
    const int weeks = firstMonday.daysTo(last) / 7 + 1;
    const int left = 34, right = 10, topPad = 22, bottom = 26;
    const double cellW = (width() - left - right) / double(qMax(1, weeks));
    const double cellH = (height() - topPad - bottom) / 7.0;
    const double side = qMin(cellW, cellH) - 3;

    QFont small = p.font();
    small.setPointSize(qMax(7, small.pointSize() - 3));
    p.setFont(small);

    // 月份/周标签
    int lastMonth = -1;
    for (int w = 0; w < weeks; ++w) {
        const QDate d = firstMonday.addDays(w * 7);
        if (d.month() != lastMonth) {
            lastMonth = d.month();
            p.setPen(kMuted);
            p.drawText(QRectF(left + w * cellW, 2, cellW * 3, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       QStringLiteral("%1月").arg(d.month()));
        }
    }
    // 行标签（周一 / 周三 / 周五 / 周日）
    const int labelRows[] = { 1, 3, 5, 7 };
    const QString rowNames[] = { QStringLiteral("一"), QStringLiteral("三"),
                                 QStringLiteral("五"), QStringLiteral("日") };
    for (int i = 0; i < 4; ++i) {
        p.setPen(kMuted);
        p.drawText(QRectF(0, topPad + (labelRows[i] - 1) * cellH, left - 4, cellH),
                   Qt::AlignRight | Qt::AlignVCenter, rowNames[i]);
    }

    QHash<QString, int> minutesByDate;
    for (int i = 0; i < n; ++i)
        minutesByDate.insert(m_dates.at(i).toString(Qt::ISODate), m_minutes.at(i));
    for (int w = 0; w < weeks; ++w) {
        for (int d = 0; d < 7; ++d) {
            const QDate date = firstMonday.addDays(w * 7 + d);
            const int v = minutesByDate.value(date.toString(Qt::ISODate), 0);
            const QRectF cell(left + w * cellW + (cellW - side) / 2,
                              topPad + d * cellH + (cellH - side) / 2, side, side);
            p.setBrush(heatColor(v, maxMinutes));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(cell, 3, 3);
        }
    }

    // Less → More 图例
    const double ly = height() - bottom + 4;
    p.setPen(kMuted);
    p.drawText(QRectF(width() - 190, ly, 40, 18), Qt::AlignRight | Qt::AlignVCenter,
               QStringLiteral("Less"));
    for (int i = 0; i < 5; ++i) {
        const int sample = i == 0 ? 0 : int(maxMinutes * (0.2 + 0.2 * (i - 1)));
        p.setBrush(heatColor(sample, maxMinutes));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(width() - 144 + i * 18, ly + 2, 14, 14), 3, 3);
    }
    p.setPen(kMuted);
    p.drawText(QRectF(width() - 52, ly, 46, 18), Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("More"));
}
