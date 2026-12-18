#include "ui/DeadlineEditDialog.h"

#include <QCheckBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimeEdit>
#include <QVBoxLayout>

#include "managers/DeadlineManager.h"
#include "managers/TaskManager.h"
#include "services/AppContext.h"

DeadlineEditDialog::DeadlineEditDialog(AppContext* context, const Deadline& deadline, QWidget* parent)
    : QDialog(parent)
    , m_ctx(context)
    , m_deadline(deadline)
{
    setWindowTitle(m_deadline.id().isEmpty()
                       ? QStringLiteral("添加 DDL 截止事项")
                       : QStringLiteral("编辑 DDL 截止事项"));
    setMinimumWidth(480);
    buildUi();
    loadTasks();
}

void DeadlineEditDialog::buildUi()
{
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(10);

    m_nameEdit = new QLineEdit(m_deadline.title(), this);
    m_nameEdit->setPlaceholderText(QStringLiteral("例如：高数作业 / C++ 实验报告 / 期末考试"));
    form->addRow(QStringLiteral("事项名称 *"), m_nameEdit);

    auto* dueRow = new QHBoxLayout();
    const QDateTime initialDue = m_deadline.due().isValid()
                                     ? m_deadline.due()
                                     : QDateTime(QDate::currentDate().addDays(3), QTime(18, 0));
    m_dateEdit = new QDateEdit(initialDue.date(), this);
    m_dateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_dateEdit->setCalendarPopup(true);
    m_timeEdit = new QTimeEdit(initialDue.time(), this);
    m_timeEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    dueRow->addWidget(m_dateEdit, 1);
    dueRow->addWidget(m_timeEdit);
    form->addRow(QStringLiteral("截止日期 / 时间 *"), dueRow);

    m_taskList = new QListWidget(this);
    m_taskList->setMaximumHeight(140);
    form->addRow(QStringLiteral("关联学习任务"), m_taskList);

    auto* linkHint = new QLabel(
        QStringLiteral("可关联多个任务；每个任务只能属于一个 DDL。已关联其它 DDL 的任务不可勾选。"), this);
    linkHint->setObjectName(QStringLiteral("hint"));
    linkHint->setWordWrap(true);
    form->addRow(QString(), linkHint);

    m_schedulingCheck = new QCheckBox(QStringLiteral("需要安排学习时间"), this);
    m_schedulingCheck->setChecked(m_deadline.needsScheduling());
    form->addRow(QStringLiteral("排程属性"), m_schedulingCheck);
    auto* independentHint = new QLabel(
        QStringLiteral("不勾选即为「独立 DDL」：只提醒截止时间，不需要安排学习时间；"
                       "不关联任何任务时同样按独立事项处理。"), this);
    independentHint->setObjectName(QStringLiteral("hint"));
    independentHint->setWordWrap(true);
    form->addRow(QString(), independentHint);

    m_noteEdit = new QPlainTextEdit(m_deadline.note(), this);
    m_noteEdit->setMaximumHeight(56);
    m_noteEdit->setPlaceholderText(QStringLiteral("可选：备注"));
    form->addRow(QStringLiteral("备注"), m_noteEdit);

    m_completedCheck = new QCheckBox(QStringLiteral("标记为已完成（进入已完成区）"), this);
    m_completedCheck->setChecked(m_deadline.completed());
    form->addRow(QStringLiteral("完成状态"), m_completedCheck);

    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    if (!m_deadline.id().isEmpty()) {
        auto* deleteButton = buttons->addButton(QStringLiteral("删除 DDL"), QDialogButtonBox::DestructiveRole);
        connect(deleteButton, &QPushButton::clicked, this, [this]() {
            m_deleteRequested = true;
            QDialog::accept();
        });
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

void DeadlineEditDialog::loadTasks()
{
    m_taskList->clear();
    if (!m_ctx || !m_ctx->taskManager)
        return;
    DeadlineManager* dm = m_ctx->deadlineManager;
    for (const Task& t : m_ctx->taskManager->sortedByPriority()) {
        auto* item = new QListWidgetItem(
            QStringLiteral("%1%2").arg(t.name(),
                t.subject().isEmpty() ? QString() : QStringLiteral("（%1）").arg(t.subject())),
            m_taskList);
        item->setData(Qt::UserRole, t.id());
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(m_deadline.taskIds().contains(t.id()) ? Qt::Checked : Qt::Unchecked);

        const QString owner = dm ? dm->deadlineIdForTask(t.id(), m_deadline.id()) : QString();
        if (!owner.isEmpty()) {
            item->setText(item->text() + QStringLiteral("  [已关联其它 DDL]"));
            item->setCheckState(Qt::Unchecked);
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
            item->setForeground(QColor(QStringLiteral("#9ca3af")));
        }
    }
}

void DeadlineEditDialog::accept()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("请填写事项名称。"));
        m_nameEdit->setFocus();
        return;
    }
    QDialog::accept();
}

Deadline DeadlineEditDialog::deadline() const
{
    Deadline d = m_deadline;
    d.setTitle(m_nameEdit->text().trimmed());
    d.setDue(QDateTime(m_dateEdit->date(), m_timeEdit->time()));
    QStringList ids;
    for (int i = 0; i < m_taskList->count(); ++i) {
        QListWidgetItem* item = m_taskList->item(i);
        if (item->checkState() == Qt::Checked)
            ids.append(item->data(Qt::UserRole).toString());
    }
    d.setTaskIds(ids);
    d.setNeedsScheduling(m_schedulingCheck->isChecked());
    d.setNote(m_noteEdit->toPlainText().trimmed());

    const bool completed = m_completedCheck->isChecked();
    if (completed && !m_deadline.completed())
        d.setCompletedAt(QDateTime::currentDateTime());
    else if (!completed)
        d.setCompletedAt(QDateTime());
    d.setCompleted(completed);
    return d;
}
