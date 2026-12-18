#include "ui/TaskEditDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
const char* const kStatusNames[4] = { "待办", "进行中", "已完成", "已取消" };
const char* const kQuadrantNames[4] = {
    "第一象限 P1 · 立即处理", "第二象限 P2 · 计划处理",
    "第三象限 P3 · 尽快处理或简化", "第四象限 P4 · 延后处理"
};
const char* const kQuadrantColors[4] = { "#dc2626", "#2563eb", "#d97706", "#6b7280" };
}

TaskEditDialog::TaskEditDialog(const Task& task, QWidget* parent)
    : QDialog(parent)
    , m_task(task)
{
    setWindowTitle(m_task.id().isEmpty() ? QStringLiteral("添加待办任务") : QStringLiteral("编辑待办任务"));
    setMinimumWidth(440);
    buildUi();
    updateQuadrantHint();
}

void TaskEditDialog::buildUi()
{
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(10);

    m_nameEdit = new QLineEdit(m_task.name(), this);
    m_nameEdit->setPlaceholderText(QStringLiteral("例如：高数第七章习题"));
    form->addRow(QStringLiteral("任务名称 *"), m_nameEdit);

    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->addItems({QStringLiteral("学习"), QStringLiteral("生活")});
    m_categoryCombo->setCurrentIndex(static_cast<int>(m_task.category()));
    form->addRow(QStringLiteral("任务分类"), m_categoryCombo);

    m_descriptionEdit = new QPlainTextEdit(m_task.description(), this);
    m_descriptionEdit->setMaximumHeight(64);
    m_descriptionEdit->setPlaceholderText(QStringLiteral("可选：任务描述"));
    form->addRow(QStringLiteral("任务描述"), m_descriptionEdit);

    auto* deadlineRow = new QHBoxLayout();
    m_hasDeadlineCheck = new QCheckBox(QStringLiteral("设置截止时间"), this);
    m_hasDeadlineCheck->setChecked(m_task.deadline().isValid());
    m_deadlineEdit = new QDateTimeEdit(m_task.deadline().isValid()
                                          ? m_task.deadline()
                                          : QDateTime::currentDateTime().addDays(3), this);
    m_deadlineEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm"));
    m_deadlineEdit->setCalendarPopup(true);
    m_deadlineEdit->setEnabled(m_hasDeadlineCheck->isChecked());
    deadlineRow->addWidget(m_hasDeadlineCheck);
    deadlineRow->addWidget(m_deadlineEdit, 1);
    form->addRow(QStringLiteral("截止时间"), deadlineRow);
    connect(m_hasDeadlineCheck, &QCheckBox::toggled, m_deadlineEdit, &QWidget::setEnabled);

    auto* availableFromRow = new QHBoxLayout();
    m_hasAvailableFromCheck = new QCheckBox(QStringLiteral("设置可开始时间"), this);
    m_hasAvailableFromCheck->setChecked(m_task.availableFrom().isValid());
    m_availableFromEdit = new QDateTimeEdit(m_task.availableFrom().isValid()
                                                 ? m_task.availableFrom()
                                                 : QDateTime::currentDateTime(), this);
    m_availableFromEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm"));
    m_availableFromEdit->setCalendarPopup(true);
    m_availableFromEdit->setEnabled(m_hasAvailableFromCheck->isChecked());
    availableFromRow->addWidget(m_hasAvailableFromCheck);
    availableFromRow->addWidget(m_availableFromEdit, 1);
    form->addRow(QStringLiteral("最早可开始"), availableFromRow);
    connect(m_hasAvailableFromCheck, &QCheckBox::toggled,
            m_availableFromEdit, &QWidget::setEnabled);

    // 预计耗时区间（模块三需求变更）：最小 / 最大预计时间，单位分钟
    auto* durationRow = new QHBoxLayout();
    m_minDurationSpin = new QSpinBox(this);
    m_maxDurationSpin = new QSpinBox(this);
    for (QSpinBox* spin : { m_minDurationSpin, m_maxDurationSpin }) {
        spin->setRange(5, 1440);
        spin->setSingleStep(5);
        spin->setSuffix(QStringLiteral(" 分钟"));
    }
    m_minDurationSpin->setValue(m_task.minEstimatedDuration() > 0 ? m_task.minEstimatedDuration() : 30);
    m_maxDurationSpin->setValue(m_task.maxEstimatedDuration() > 0 ? m_task.maxEstimatedDuration() : 60);
    durationRow->addWidget(new QLabel(QStringLiteral("最小"), this));
    durationRow->addWidget(m_minDurationSpin, 1);
    durationRow->addSpacing(10);
    durationRow->addWidget(new QLabel(QStringLiteral("最大"), this));
    durationRow->addWidget(m_maxDurationSpin, 1);
    form->addRow(QStringLiteral("预计耗时 *"), durationRow);

    auto* matrixRow = new QHBoxLayout();
    m_importantCheck = new QCheckBox(QStringLiteral("重要"), this);
    m_urgentCheck = new QCheckBox(QStringLiteral("紧急"), this);
    m_importantCheck->setChecked(m_task.isImportant());
    m_urgentCheck->setChecked(m_task.isUrgent());
    matrixRow->addWidget(m_importantCheck);
    matrixRow->addWidget(m_urgentCheck);
    matrixRow->addStretch(1);
    form->addRow(QStringLiteral("重要性 / 紧急性 *"), matrixRow);

    m_quadrantHint = new QLabel(this);
    m_quadrantHint->setObjectName(QStringLiteral("quadrantHint"));
    form->addRow(QStringLiteral("系统归类"), m_quadrantHint);
    connect(m_importantCheck, &QCheckBox::toggled, this, [this]() { updateQuadrantHint(); });
    connect(m_urgentCheck, &QCheckBox::toggled, this, [this]() { updateQuadrantHint(); });

    m_statusCombo = new QComboBox(this);
    for (int i = 0; i < 4; ++i)
        m_statusCombo->addItem(QString::fromUtf8(kStatusNames[i]));
    m_statusCombo->setCurrentIndex(qBound(0, static_cast<int>(m_task.status()), 3));
    form->addRow(QStringLiteral("任务状态"), m_statusCombo);

    m_completedSpin = new QSpinBox(this);
    m_completedSpin->setRange(0, 100000);
    m_completedSpin->setSingleStep(5);
    m_completedSpin->setSuffix(QStringLiteral(" 分钟"));
    m_completedSpin->setValue(m_task.completedDuration());
    form->addRow(QStringLiteral("实际投入时间"), m_completedSpin);

    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    if (!m_task.id().isEmpty()) {
        auto* deleteButton = buttons->addButton(QStringLiteral("删除任务"), QDialogButtonBox::DestructiveRole);
        connect(deleteButton, &QPushButton::clicked, this, [this]() {
            m_deleteRequested = true;
            QDialog::accept();
        });
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

void TaskEditDialog::updateQuadrantHint()
{
    const bool important = m_importantCheck->isChecked();
    const bool urgent = m_urgentCheck->isChecked();
    int index = 3;
    if (important && urgent)        index = 0;
    else if (important && !urgent)  index = 1;
    else if (!important && urgent)  index = 2;
    const QString color = QString::fromUtf8(kQuadrantColors[index]);
    m_quadrantHint->setText(QString::fromUtf8(kQuadrantNames[index]));
    m_quadrantHint->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(color));
}

void TaskEditDialog::accept()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("请填写任务名称。"));
        m_nameEdit->setFocus();
        return;
    }
    if (m_minDurationSpin->value() > m_maxDurationSpin->value()) {
        QMessageBox::warning(this, QStringLiteral("耗时区间不合法"),
                             QStringLiteral("最小预计时间不能大于最大预计时间。"));
        m_maxDurationSpin->setFocus();
        return;
    }
    QDialog::accept();
}

Task TaskEditDialog::task() const
{
    Task t = m_task;
    t.setName(m_nameEdit->text().trimmed());
    t.setCategory(static_cast<TaskCategory>(m_categoryCombo->currentIndex()));
    t.setDescription(m_descriptionEdit->toPlainText().trimmed());
    t.setDeadline(m_hasDeadlineCheck->isChecked() ? m_deadlineEdit->dateTime() : QDateTime());
    t.setAvailableFrom(m_hasAvailableFromCheck->isChecked() ? m_availableFromEdit->dateTime() : QDateTime());
    t.setMinEstimatedDuration(m_minDurationSpin->value());
    t.setMaxEstimatedDuration(m_maxDurationSpin->value());
    t.setImportant(m_importantCheck->isChecked());
    t.setUrgent(m_urgentCheck->isChecked());
    t.setStatus(static_cast<TaskStatus>(m_statusCombo->currentIndex()));
    t.setCompletedDuration(m_completedSpin->value());
    return t;
}
