#pragma once

#include <QColor>
#include <QDate>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QWidget>

// 模块六 6.2 三种可视化 + 活动热力图（参考文档模块六配图）
// 纯 QPainter 自绘，不引入 Qt6::Charts；只接收已汇总好的数据，不访问 Manager / JSON。

// 1) 每日学习时长柱状图：观察一周学习时间的变化
class BarChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit BarChartWidget(QWidget* parent = nullptr);
    void setData(const QStringList& labels, const QList<int>& minutes);
    QStringList labels() const { return m_labels; }
    QList<int> values() const { return m_values; }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QStringList m_labels;
    QList<int>  m_values;
};

// 2) 各科目时间占比图（饼图，配色供明细表复用）
class PieChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit PieChartWidget(QWidget* parent = nullptr);
    void setData(const QList<QPair<QString, int>>& data);
    QList<QPair<QString, int>> data() const { return m_data; }
    QList<QColor> colors() const;
    static QColor colorAt(int index);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<QPair<QString, int>> m_data;
};

// 3) 每日任务完成情况：按周排布的 5 档完成度着色网格
//    参考配图 Started(灰) → 橙 → 黄 → 浅绿(Partial) → 深绿(Complete)
class CompletionGridWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CompletionGridWidget(QWidget* parent = nullptr);
    void setData(const QList<QDate>& dates, const QList<double>& completion,
                 QDate highlight = QDate());
    static QColor completionColor(double rate, bool hasPlan);
    static int completionLevel(double rate, bool hasPlan);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<QDate>  m_dates;
    QList<double> m_completion;
    QDate         m_highlight;
};

// 4) 活动热力图：最近若干周每日学习强度（Less → More 橙色深浅）
class ActivityHeatmapWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ActivityHeatmapWidget(QWidget* parent = nullptr);
    void setData(const QList<QDate>& dates, const QList<int>& minutes);
    static QColor heatColor(int minutes, int maxMinutes);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<QDate> m_dates;
    QList<int>   m_minutes;
};
