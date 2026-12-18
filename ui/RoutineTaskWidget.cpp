#include "ui/RoutineTaskWidget.h"

#include <QAbstractItemView>
#include <QColor>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "managers/RoutineTaskManager.h"
#include "services/AppContext.h"
#include "ui/RoutineTaskEditDialog.h"

namespace {
const char* const kWeekShort[7] = { "一", "二", "三", "四", "五", "六", "日" };
const char* const kTypeNames[5] = { "学习", "休息", "生活", "运动", "其他" };
const char* const kQuadrantNames[4] = { "第一象限", "第二象限", "第三象限", "第四象限" };
const char* const kQuadrantColors[4] = { "#dc2626", "#2563eb", "#d97706", "#6b7280" };
const char* const kQuadrantBackgrounds[4] = { "#fef2f2", "#eff6ff", "#fffbeb", "#f3f4f6" };

int quadrantIndex(const RoutineTask& task)
{
    return task.isImportant() ? (task.isUrgent() ? 0 : 1)
                              : (task.isUrgent() ? 2 : 3);
}

QString repeatText(const RoutineTask& task)
{
    if (task.isStructured()) return QStringLiteral("结构任务");
    if (!task.fixedTime()) return QStringLiteral("弹性安排");
    if (task.repeatType() == RepeatType::Daily) return QStringLiteral("每天");
    QString days;
    for (int d = 1; d <= 7; ++d)
        if (task.weekDays().contains(d)) days += QString::fromUtf8(kWeekShort[d - 1]) + QStringLiteral("、");
    if (!days.isEmpty()) days.chop(1);
    return QStringLiteral("每周 %1").arg(days);
}
}

RoutineTaskWidget::RoutineTaskWidget(AppContext* context, QWidget* parent)
    : QWidget(parent), m_ctx(context)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(10);
    auto* hint = new QLabel(QStringLiteral("常驻任务可设为固定时间、每周目标次数，或由多个分支组成的结构任务。"), this);
    hint->setObjectName(QStringLiteral("hint"));
    root->addWidget(hint);
    m_table = new QTableWidget(0, 7, this);
    m_table->setObjectName(QStringLiteral("taskListTable"));
    m_table->setHorizontalHeaderLabels({ QStringLiteral("名称"), QStringLiteral("四象限"), QStringLiteral("时间 / 分支"), QStringLiteral("安排方式"), QStringLiteral("类型"), QStringLiteral("状态"), QStringLiteral("备注") });
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    root->addWidget(m_table, 1);
    auto* buttons = new QHBoxLayout();
    auto* addButton = new QPushButton(QStringLiteral("+ 添加常驻任务"), this);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    auto* editButton = new QPushButton(QStringLiteral("编辑"), this);
    auto* deleteButton = new QPushButton(QStringLiteral("删除"), this);
    buttons->addWidget(addButton); buttons->addWidget(editButton); buttons->addWidget(deleteButton); buttons->addStretch();
    root->addLayout(buttons);
    connect(addButton, &QPushButton::clicked, this, &RoutineTaskWidget::onAdd);
    connect(editButton, &QPushButton::clicked, this, &RoutineTaskWidget::onEdit);
    connect(deleteButton, &QPushButton::clicked, this, &RoutineTaskWidget::onDelete);
    connect(m_table, &QTableWidget::doubleClicked, this, [this] { onEdit(); });
    refresh();
}

void RoutineTaskWidget::refresh() { fillTable(); }

QString RoutineTaskWidget::selectedId() const
{
    const int row = m_table->currentRow();
    return row >= 0 && m_table->item(row, 0) ? m_table->item(row, 0)->data(Qt::UserRole).toString() : QString();
}

void RoutineTaskWidget::fillTable()
{
    if (!m_ctx || !m_ctx->routineTaskManager) { m_table->setRowCount(0); return; }
    const QList<RoutineTask> tasks = m_ctx->routineTaskManager->all();
    m_table->setRowCount(tasks.size());
    for (int i = 0; i < tasks.size(); ++i) {
        const RoutineTask& t = tasks.at(i);
        const int quadrant = quadrantIndex(t);
        auto* name = new QTableWidgetItem(t.name()); name->setData(Qt::UserRole, t.id()); m_table->setItem(i, 0, name);
        auto* quadrantItem = new QTableWidgetItem(QString::fromUtf8(kQuadrantNames[quadrant]));
        quadrantItem->setForeground(QColor(QString::fromUtf8(kQuadrantColors[quadrant])));
        quadrantItem->setBackground(QColor(QString::fromUtf8(kQuadrantBackgrounds[quadrant])));
        m_table->setItem(i, 1, quadrantItem);
        const QString timing = t.isStructured() ? QStringLiteral("%1 个分支").arg(t.subtasks().size())
            : (t.fixedTime() ? t.startTime().toString(QStringLiteral("HH:mm")) + QStringLiteral("—") + t.endTime().toString(QStringLiteral("HH:mm"))
                             : QStringLiteral("%1 分钟/次").arg(t.durationMinutes()));
        m_table->setItem(i, 2, new QTableWidgetItem(timing));
        m_table->setItem(i, 3, new QTableWidgetItem(t.fixedTime() ? repeatText(t) : (t.isStructured() ? repeatText(t) : QStringLiteral("每周 %1 次").arg(t.weeklyFrequency()))));
        m_table->setItem(i, 4, new QTableWidgetItem(QString::fromUtf8(kTypeNames[qBound(0, static_cast<int>(t.type()), 4)])));
        auto* state = new QTableWidgetItem(t.enabled() ? QStringLiteral("启用") : QStringLiteral("停用"));
        state->setForeground(t.enabled() ? QColor(QStringLiteral("#059669")) : QColor(QStringLiteral("#9ca3af")));
        m_table->setItem(i, 5, state); m_table->setItem(i, 6, new QTableWidgetItem(t.note()));
    }
}

void RoutineTaskWidget::onAdd()
{
    if (!m_ctx || !m_ctx->routineTaskManager) return;
    RoutineTaskEditDialog dialog(RoutineTask(), this);
    if (dialog.exec() == QDialog::Accepted) {
        if (!m_ctx->routineTaskManager->add(dialog.task())) QMessageBox::warning(this, QStringLiteral("无法添加"), QStringLiteral("请检查任务设置。"));
        refresh();
    }
}

void RoutineTaskWidget::onEdit()
{
    const QString id = selectedId(); if (id.isEmpty() || !m_ctx || !m_ctx->routineTaskManager) return;
    RoutineTaskEditDialog dialog(m_ctx->routineTaskManager->findById(id), this);
    if (dialog.exec() != QDialog::Accepted) return;
    if (dialog.deleteRequested()) { onDelete(); return; }
    if (!m_ctx->routineTaskManager->update(dialog.task())) QMessageBox::warning(this, QStringLiteral("无法保存"), QStringLiteral("任务数据不合法。"));
    refresh();
}

void RoutineTaskWidget::onDelete()
{
    const QString id = selectedId(); if (id.isEmpty() || !m_ctx || !m_ctx->routineTaskManager) return;
    const RoutineTask task = m_ctx->routineTaskManager->findById(id);
    if (QMessageBox::question(this, QStringLiteral("删除常驻任务"), QStringLiteral("确定删除「%1」吗？").arg(task.name()), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
        m_ctx->routineTaskManager->remove(id);
    refresh();
}
