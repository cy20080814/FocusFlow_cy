#pragma once

#include <QWidget>
#include <QSet>

#include "models/Task.h"

struct AppContext;
class QComboBox;
class QLabel;
class QShowEvent;
class QTableWidget;
class QGroupBox;
class QSplitter;
class QToolButton;

// 任务管理页面（规划文档 4.1 / 模块三：任务增删改查 + 四象限分类）
class TaskWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TaskWidget(AppContext* context, QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;   // 切回页面时用最新数据刷新

private slots:
    void onAdd();
    void onEdit();
    void onDelete();
    void onDetails();
    void onMarkCompleted();
    void onFiltersChanged();

private:
    void buildUi();
    void refresh();
    void refreshOverview();
    void reloadSubjectFilter();
    QList<Task> visibleTasks() const;
    QList<Task> visibleTasks(bool completedGroup) const;
    QString selectedId() const;

    AppContext*  m_ctx = nullptr;
    QTableWidget* m_table = nullptr;
    QTableWidget* m_completedTable = nullptr;
    QToolButton* m_completedToggle = nullptr;
    QTableWidget* m_selectedTable = nullptr;
    QSplitter*   m_overviewSplitter = nullptr;
    QGroupBox*   m_overviewGroups[2] = { nullptr, nullptr };
    QTableWidget* m_overviewTables[2] = { nullptr, nullptr };
    QSet<QString> m_expandedStructureIds;
    QComboBox*   m_overviewSort = nullptr;
    QComboBox*   m_subjectFilter = nullptr;
    QComboBox*   m_quadrantFilter = nullptr;
    QComboBox*   m_statusFilter = nullptr;
    QComboBox*   m_sortCombo = nullptr;
    QLabel*      m_summary = nullptr;
};
