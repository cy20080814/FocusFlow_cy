#pragma once

#include <QWidget>

#include "models/Deadline.h"
#include "models/TimeSettings.h"

struct AppContext;
class QLabel;
class QTableWidget;
class QToolButton;
class QWidget;
class QHBoxLayout;

// 首页：DDL 管理是最醒目区域，位于课程表摘要与任务列表摘要上方（规划文档 4.2）
// 未完成 DDL 按距离截止日期排序并分色；已完成事项单独按完成日期归档，不显示在 DDL 区。
class DashboardWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardWidget(AppContext* context, QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;   // 切回首页时用最新数据刷新

private slots:
    void onAdd();
    void onEdit();
    void onDelete();
    void onMarkCompleted();
    void onRestore();

private:
    void buildUi();
    void refresh();
    void refreshDdlTable();
    void refreshCompletedTable();
    void refreshPlanner();
    void addPlanToPeriod(int periodIndex);
    void removePlanFromPeriod(int periodIndex, int planIndex);
    void editPlanningPeriod(int index);
    void deletePlanningPeriod(int index);
    void savePlanningPeriods(const QList<PlanningPeriod>& periods);
    QString selectedId(const QTableWidget* table) const;
    QString linkedTaskText(const Deadline& deadline) const;

    AppContext*  m_ctx = nullptr;
    QTableWidget* m_ddlTable = nullptr;
    QTableWidget* m_completedTable = nullptr;
    QWidget*      m_plannerColumns = nullptr;
    QHBoxLayout*  m_plannerLayout = nullptr;
    QLabel*      m_ddlStat = nullptr;
    QToolButton* m_completedToggle = nullptr;
    QWidget*     m_completedContent = nullptr;
};
