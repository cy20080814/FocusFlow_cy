#include "ui/RoutineTaskEditDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimeEdit>
#include <QDateTimeEdit>
#include <QDateTime>
#include <QTableWidget>
#include <QHeaderView>
#include <QUuid>
#include <QVBoxLayout>

namespace {
const char* const kWeekNames[7] = { "一", "二", "三", "四", "五", "六", "日" };
const char* const kTypeNames[5] = { "学习", "休息", "生活", "运动", "其他" };
}

RoutineTaskEditDialog::RoutineTaskEditDialog(const RoutineTask& task, QWidget* parent)
    : QDialog(parent)
    , m_task(task)
{
    setWindowTitle(m_task.id().isEmpty() ? QStringLiteral("添加常驻任务") : QStringLiteral("编辑常驻任务"));
    setMinimumWidth(420);
    buildUi();
}

void RoutineTaskEditDialog::buildUi()
{
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(10);

    m_nameEdit = new QLineEdit(m_task.name(), this);
    m_nameEdit->setPlaceholderText(QStringLiteral("例如：午餐、午休 / 周一三五运动"));
    form->addRow(QStringLiteral("任务名称 *"), m_nameEdit);

    m_modeCombo = new QComboBox(this);
    m_modeCombo->addItem(QStringLiteral("固定时间"));
    m_modeCombo->addItem(QStringLiteral("弹性安排（每周目标次数）"));
    m_modeCombo->addItem(QStringLiteral("结构任务（分支小任务）"));
    m_modeCombo->setCurrentIndex(m_task.isStructured() ? 2 : (m_task.fixedTime() ? 0 : 1));
    form->addRow(QStringLiteral("安排方式"), m_modeCombo);

    m_fixedPanel = new QGroupBox(QStringLiteral("固定时间设置"), this);
    auto* fixedForm = new QFormLayout(m_fixedPanel);
    m_startEdit = new QTimeEdit(m_task.startTime().isValid() ? m_task.startTime() : QTime(12, 0), this);
    m_endEdit   = new QTimeEdit(m_task.endTime().isValid() ? m_task.endTime() : QTime(13, 0), this);
    m_startEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    m_endEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    fixedForm->addRow(QStringLiteral("开始时间 *"), m_startEdit);
    fixedForm->addRow(QStringLiteral("结束时间 *"), m_endEdit);

    m_repeatCombo = new QComboBox(this);
    m_repeatCombo->addItem(QStringLiteral("每天"));
    m_repeatCombo->addItem(QStringLiteral("每周指定星期"));
    m_repeatCombo->setCurrentIndex(m_task.repeatType() == RepeatType::Weekly ? 1 : 0);
    fixedForm->addRow(QStringLiteral("重复周期 *"), m_repeatCombo);

    auto* daysRow = new QHBoxLayout();
    daysRow->setSpacing(4);
    for (int d = 0; d < 7; ++d) {
        auto* check = new QCheckBox(QString::fromUtf8(kWeekNames[d]), this);
        check->setChecked(m_task.weekDays().contains(d + 1));
        m_dayChecks.append(check);
        daysRow->addWidget(check);
    }
    daysRow->addStretch(1);
    fixedForm->addRow(QStringLiteral("指定星期"), daysRow);
    const auto syncDays = [this]() {
        const bool weekly = m_repeatCombo->currentIndex() == 1;
        for (QCheckBox* check : m_dayChecks)
            check->setEnabled(weekly);
    };
    syncDays();
    connect(m_repeatCombo, &QComboBox::currentIndexChanged, this, syncDays);
    form->addRow(m_fixedPanel);

    m_flexiblePanel = new QGroupBox(QStringLiteral("弹性安排设置"), this);
    auto* flexibleForm = new QFormLayout(m_flexiblePanel);
    m_durationSpin = new QSpinBox(m_flexiblePanel);
    m_durationSpin->setRange(5, 1440);
    m_durationSpin->setSingleStep(5);
    m_durationSpin->setSuffix(QStringLiteral(" 分钟/次"));
    m_durationSpin->setValue(m_task.durationMinutes());
    m_weeklyFrequencySpin = new QSpinBox(m_flexiblePanel);
    m_weeklyFrequencySpin->setRange(1, 7);
    m_weeklyFrequencySpin->setSuffix(QStringLiteral(" 次/周"));
    m_weeklyFrequencySpin->setValue(m_task.weeklyFrequency());
    flexibleForm->addRow(QStringLiteral("每次时长"), m_durationSpin);
    flexibleForm->addRow(QStringLiteral("每周目标"), m_weeklyFrequencySpin);
    form->addRow(m_flexiblePanel);

    m_structuredPanel = new QGroupBox(QStringLiteral("分支小任务（可独立加入每日复盘）"), this);
    auto* structuredLayout = new QVBoxLayout(m_structuredPanel);
    m_subtaskTable = new QTableWidget(0, 2, m_structuredPanel);
    m_subtaskTable->setHorizontalHeaderLabels({QStringLiteral("分支名称"), QStringLiteral("时长（分钟）")});
    m_subtaskTable->horizontalHeader()->setStretchLastSection(false);
    m_subtaskTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_subtaskTable->setMinimumHeight(130);
    for (const RoutineSubtask& subtask : m_task.subtasks()) {
        const int row = m_subtaskTable->rowCount(); m_subtaskTable->insertRow(row);
        auto* name = new QTableWidgetItem(subtask.name); name->setData(Qt::UserRole, subtask.id);
        m_subtaskTable->setItem(row, 0, name);
        auto* duration = new QTableWidgetItem(QString::number(subtask.durationMinutes)); m_subtaskTable->setItem(row, 1, duration);
    }
    structuredLayout->addWidget(m_subtaskTable);
    auto* subtaskButtons = new QHBoxLayout();
    auto* addSubtask = new QPushButton(QStringLiteral("添加分支"), m_structuredPanel);
    auto* removeSubtask = new QPushButton(QStringLiteral("删除选中分支"), m_structuredPanel);
    subtaskButtons->addWidget(addSubtask); subtaskButtons->addWidget(removeSubtask); subtaskButtons->addStretch();
    structuredLayout->addLayout(subtaskButtons);
    connect(addSubtask, &QPushButton::clicked, this, [this] {
        const int row = m_subtaskTable->rowCount(); m_subtaskTable->insertRow(row);
        auto* name = new QTableWidgetItem(); name->setData(Qt::UserRole, QUuid::createUuid().toString(QUuid::WithoutBraces));
        m_subtaskTable->setItem(row, 0, name); m_subtaskTable->setItem(row, 1, new QTableWidgetItem(QStringLiteral("30")));
    });
    connect(removeSubtask, &QPushButton::clicked, this, [this] { const int row = m_subtaskTable->currentRow(); if (row >= 0) m_subtaskTable->removeRow(row); });
    form->addRow(m_structuredPanel);
    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, [this] { updateModeUi(); });
    updateModeUi();

    m_typeCombo = new QComboBox(this);
    for (int i = 0; i < 5; ++i)
        m_typeCombo->addItem(QString::fromUtf8(kTypeNames[i]));
    m_typeCombo->setCurrentIndex(qBound(0, static_cast<int>(m_task.type()), 4));
    form->addRow(QStringLiteral("任务类型"), m_typeCombo);

    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->addItems({QStringLiteral("学习"), QStringLiteral("生活")});
    m_categoryCombo->setCurrentIndex(static_cast<int>(m_task.category()));
    form->addRow(QStringLiteral("待办分区"), m_categoryCombo);

    m_noteEdit = new QPlainTextEdit(m_task.note(), this);
    m_noteEdit->setMaximumHeight(64);
    m_noteEdit->setPlaceholderText(QStringLiteral("可选备注"));
    form->addRow(QStringLiteral("备注"), m_noteEdit);

    m_importantCheck = new QCheckBox(QStringLiteral("重要"), this);
    m_urgentCheck = new QCheckBox(QStringLiteral("紧急"), this);
    m_importantCheck->setChecked(m_task.isImportant());
    m_urgentCheck->setChecked(m_task.isUrgent());
    auto* quadrantRow = new QHBoxLayout();
    quadrantRow->addWidget(m_importantCheck); quadrantRow->addWidget(m_urgentCheck); quadrantRow->addStretch();
    form->addRow(QStringLiteral("四象限"), quadrantRow);

    m_deadlineCheck = new QCheckBox(QStringLiteral("设置截止时间"), this);
    m_deadlineCheck->setChecked(m_task.deadline().isValid());
    m_deadlineEdit = new QDateTimeEdit(m_task.deadline().isValid() ? m_task.deadline() : QDateTime::currentDateTime().addDays(7), this);
    m_deadlineEdit->setCalendarPopup(true);
    m_deadlineEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm"));
    auto* deadlineRow = new QHBoxLayout();
    deadlineRow->addWidget(m_deadlineCheck);
    deadlineRow->addWidget(m_deadlineEdit, 1);
    form->addRow(QStringLiteral("结构任务截止"), deadlineRow);
    connect(m_deadlineCheck, &QCheckBox::toggled, m_deadlineEdit, &QDateTimeEdit::setEnabled);
    m_deadlineEdit->setEnabled(m_deadlineCheck->isChecked());
    updateModeUi();

    m_enabledCheck = new QCheckBox(QStringLiteral("启用（显示在任务总览和每日复盘）"), this);
    m_enabledCheck->setChecked(m_task.enabled());
    form->addRow(QString(), m_enabledCheck);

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

void RoutineTaskEditDialog::updateModeUi()
{
    const int mode = m_modeCombo->currentIndex();
    const bool fixed = mode == 0;
    m_fixedPanel->setVisible(fixed);
    m_flexiblePanel->setVisible(mode == 1);
    m_structuredPanel->setVisible(mode == 2);
    if (m_deadlineCheck) m_deadlineCheck->setVisible(mode == 2);
    if (m_deadlineEdit) m_deadlineEdit->setVisible(mode == 2);
}

void RoutineTaskEditDialog::accept()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("请填写任务名称。"));
        m_nameEdit->setFocus();
        return;
    }
    if (m_modeCombo->currentIndex() == 0 && m_startEdit->time() >= m_endEdit->time()) {
        QMessageBox::warning(this, QStringLiteral("时间不合法"), QStringLiteral("结束时间必须晚于开始时间。"));
        m_endEdit->setFocus();
        return;
    }
    if (m_modeCombo->currentIndex() == 0 && m_repeatCombo->currentIndex() == 1) {
        bool any = false;
        for (QCheckBox* check : m_dayChecks)
            any = any || check->isChecked();
        if (!any) {
            QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("每周重复请至少勾选一个星期。"));
            return;
        }
    }
    if (m_modeCombo->currentIndex() == 2) {
        if (m_subtaskTable->rowCount() == 0) { QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("请至少添加一个分支小任务。")); return; }
        for (int row = 0; row < m_subtaskTable->rowCount(); ++row) {
            bool ok = false; const int duration = m_subtaskTable->item(row, 1) ? m_subtaskTable->item(row, 1)->text().toInt(&ok) : 0;
            if (!m_subtaskTable->item(row, 0) || m_subtaskTable->item(row, 0)->text().trimmed().isEmpty() || !ok || duration < 5 || duration > 1440) {
                QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("每个分支都需要名称，时长须为 5–1440 分钟。")); return;
            }
        }
    }
    QDialog::accept();
}

RoutineTask RoutineTaskEditDialog::task() const
{
    RoutineTask t = m_task;
    t.setName(m_nameEdit->text().trimmed());
    const int mode = m_modeCombo->currentIndex();
    t.setFixedTime(mode == 0);
    t.setStructured(mode == 2);
    t.setStartTime(m_startEdit->time());
    t.setEndTime(m_endEdit->time());
    t.setRepeatType(m_repeatCombo->currentIndex() == 1 ? RepeatType::Weekly : RepeatType::Daily);
    QList<int> days;
    for (int d = 0; d < m_dayChecks.size(); ++d) {
        if (m_dayChecks.at(d)->isChecked())
            days.append(d + 1);
    }
    t.setWeekDays(days);
    t.setType(static_cast<RoutineType>(m_typeCombo->currentIndex()));
    t.setCategory(static_cast<TaskCategory>(m_categoryCombo->currentIndex()));
    t.setDurationMinutes(m_durationSpin->value());
    t.setWeeklyFrequency(m_weeklyFrequencySpin->value());
    QList<RoutineSubtask> subtasks;
    if (mode == 2) for (int row = 0; row < m_subtaskTable->rowCount(); ++row) {
        RoutineSubtask subtask; const auto* name = m_subtaskTable->item(row, 0);
        subtask.id = name ? name->data(Qt::UserRole).toString() : QString();
        if (subtask.id.isEmpty()) subtask.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        subtask.name = name ? name->text().trimmed() : QString();
        subtask.durationMinutes = m_subtaskTable->item(row, 1)->text().toInt(); subtasks.append(subtask);
    }
    t.setSubtasks(subtasks);
    t.setNote(m_noteEdit->toPlainText().trimmed());
    t.setEnabled(m_enabledCheck->isChecked());
    t.setImportant(m_importantCheck->isChecked());
    t.setUrgent(m_urgentCheck->isChecked());
    t.setDeadline(m_deadlineCheck->isChecked() ? m_deadlineEdit->dateTime() : QDateTime());
    return t;
}
