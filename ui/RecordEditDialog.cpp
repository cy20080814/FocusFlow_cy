#include "ui/RecordEditDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimeEdit>
#include <QVBoxLayout>

RecordEditDialog::RecordEditDialog(QDate date, QWidget* parent)
    : QDialog(parent)
    , m_date(date)
{
    setWindowTitle(QStringLiteral("实际执行记录"));
    setMinimumWidth(420);
    auto* root = new QVBoxLayout(this);
    m_form = new QFormLayout();
    auto* form = m_form;
    form->setSpacing(10);

    m_dateLabel = new QLabel(date.toString(QStringLiteral("yyyy-MM-dd")), this);
    form->addRow(QStringLiteral("日期"), m_dateLabel);

    m_plannedLabel = new QLabel(this);
    m_plannedLabel->setWordWrap(true);
    form->addRow(QStringLiteral("计划任务"), m_plannedLabel);

    m_titleEdit = new QLineEdit(this);
    m_titleEdit->setObjectName(QStringLiteral("recordTitleEdit"));
    m_titleEdit->setPlaceholderText(QStringLiteral("输入任务或活动名称"));
    form->addRow(QStringLiteral("名称"), m_titleEdit);

    m_contentLabel = new QLabel(QStringLiteral("实际完成情况"), this);
    m_contentEdit = new QPlainTextEdit(this);
    m_contentEdit->setObjectName(QStringLiteral("recordContentEdit"));
    m_contentEdit->setFixedHeight(64);
    m_contentEdit->setPlaceholderText(QStringLiteral("实际做了什么"));
    form->addRow(m_contentLabel, m_contentEdit);

    auto* timeRow = new QHBoxLayout();
    m_startEdit = new QTimeEdit(QTime::currentTime(), this);
    m_startEdit->setObjectName(QStringLiteral("recordStartEdit"));
    m_endEdit = new QTimeEdit(QTime::currentTime().addSecs(3600), this);
    m_endEdit->setObjectName(QStringLiteral("recordEndEdit"));
    for (QTimeEdit* edit : { m_startEdit, m_endEdit })
        edit->setDisplayFormat(QStringLiteral("HH:mm"));
    timeRow->addWidget(m_startEdit);
    timeRow->addWidget(new QLabel(QStringLiteral("—"), this));
    timeRow->addWidget(m_endEdit);
    m_timeContainer = new QWidget(this);
    m_timeContainer->setLayout(timeRow);
    m_timeLabel = new QLabel(QStringLiteral("时间"), this);
    form->addRow(m_timeLabel, m_timeContainer);

    m_statusCombo = new QComboBox(this);
    m_statusCombo->setObjectName(QStringLiteral("recordStatusCombo"));
    m_statusCombo->addItem(StudyRecord::statusText(RecordStatus::Completed));
    m_statusCombo->addItem(StudyRecord::statusText(RecordStatus::PartiallyCompleted));
    m_statusCombo->addItem(StudyRecord::statusText(RecordStatus::NotStarted));
    form->addRow(QStringLiteral("状态"), m_statusCombo);

    m_durationSpin = new QSpinBox(this);
    m_durationSpin->setObjectName(QStringLiteral("recordDurationSpin"));
    m_durationSpin->setRange(0, 1440);
    m_durationSpin->setSingleStep(5);
    m_durationSpin->setSuffix(QStringLiteral(" 分钟"));
    m_durationSpin->setReadOnly(true);
    m_durationSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_durationLabel = new QLabel(QStringLiteral("实际学习时长（自动计算）"), this);
    form->addRow(m_durationLabel, m_durationSpin);

    m_subjectCombo = new QComboBox(this);
    m_subjectCombo->setObjectName(QStringLiteral("recordSubjectCombo"));
    m_subjectCombo->setEditable(true);
    m_subjectCombo->addItem(QString());
    form->addRow(QStringLiteral("科目"), m_subjectCombo);

    m_noteEdit = new QLineEdit(this);
    m_noteEdit->setObjectName(QStringLiteral("recordNoteEdit"));
    m_noteEdit->setPlaceholderText(QStringLiteral("备注（可选）"));
    form->addRow(QStringLiteral("备注"), m_noteEdit);

    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_deleteButton = new QPushButton(QStringLiteral("删除记录"), this);
    m_deleteButton->setObjectName(QStringLiteral("recordDeleteButton"));
    buttons->addButton(m_deleteButton, QDialogButtonBox::DestructiveRole);
    root->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_deleteButton, &QPushButton::clicked, this, &RecordEditDialog::onDeleteClicked);
    connect(m_startEdit, &QTimeEdit::timeChanged, this, [this] { updateActualDuration(); });
    connect(m_endEdit, &QTimeEdit::timeChanged, this, [this] { updateActualDuration(); });

    updateActualDuration();
    rebuildLabels();
}

void RecordEditDialog::updateActualDuration()
{
    if (!m_startEdit || !m_endEdit || !m_durationSpin)
        return;
    const QTime start = m_startEdit->time();
    const QTime end = m_endEdit->time();
    // 非跨日记录按结束减开始计算；结束不晚于开始时显示 0，并由 accept() 提示修正。
    m_durationSpin->setValue(end > start ? start.secsTo(end) / 60 : 0);
}

void RecordEditDialog::setSubjects(const QStringList& subjects)
{
    const QString current = m_subjectCombo->currentText();
    m_subjectCombo->clear();
    m_subjectCombo->addItem(QString());
    for (const QString& s : subjects)
        if (!s.trimmed().isEmpty() && m_subjectCombo->findText(s) < 0)
            m_subjectCombo->addItem(s);
    if (!current.isEmpty() && m_subjectCombo->findText(current) >= 0)
        m_subjectCombo->setCurrentText(current);
}

void RecordEditDialog::setMode(Mode mode)
{
    m_mode = mode;
    rebuildLabels();
}

void RecordEditDialog::rebuildLabels()
{
    const bool edit = m_mode == Mode::Edit;
    m_plannedLabel->setVisible(edit);
    m_titleEdit->setVisible(!edit);
    if (QWidget* l = m_form->labelForField(m_plannedLabel))
        l->setVisible(edit);
    if (QWidget* l = m_form->labelForField(m_titleEdit))
        l->setVisible(!edit);
    const bool todo = m_mode == Mode::TodoTask;
    m_durationSpin->setReadOnly(!todo);
    m_durationSpin->setButtonSymbols(todo ? QAbstractSpinBox::UpDownArrows
                                         : QAbstractSpinBox::NoButtons);
    m_contentLabel->setVisible(!todo);
    m_contentEdit->setVisible(!todo);
    if (QWidget* l = m_form->labelForField(m_contentEdit)) l->setVisible(!todo);
    m_timeLabel->setVisible(!todo);
    m_timeContainer->setVisible(!todo);
    m_durationLabel->setText(todo ? QStringLiteral("预计时长") : QStringLiteral("实际学习时长（自动计算）"));
    switch (m_mode) {
    case Mode::Edit:
        setWindowTitle(QStringLiteral("编辑实际完成情况"));
        m_contentLabel->setText(QStringLiteral("实际完成情况"));
        m_contentEdit->setPlaceholderText(QStringLiteral("实际做了什么（可留空表示未开始）"));
        break;
    case Mode::TemporaryTask:
        setWindowTitle(QStringLiteral("添加临时完成的任务"));
        m_contentLabel->setText(QStringLiteral("完成情况"));
        m_contentEdit->setPlaceholderText(QStringLiteral("具体完成了什么"));
        break;
    case Mode::OffPlanActivity:
        setWindowTitle(QStringLiteral("记录计划外活动"));
        m_contentLabel->setText(QStringLiteral("活动内容"));
        m_contentEdit->setPlaceholderText(QStringLiteral("计划外做了什么"));
        break;
    case Mode::TodoTask:
        setWindowTitle(QStringLiteral("添加待办任务"));
        m_contentLabel->setText(QStringLiteral("实际完成情况"));
        break;
    }
    m_deleteButton->setVisible(edit && !m_original.id().isEmpty());
}

void RecordEditDialog::setRecord(const StudyRecord& record)
{
    m_original = record;
    m_plannedLabel->setText(record.plannedTask().isEmpty()
                                ? QStringLiteral("（无计划任务）") : record.plannedTask());
    m_contentEdit->setPlainText(record.actualContent());
    if (record.startTime().isValid())
        m_startEdit->setTime(record.startTime());
    if (record.endTime().isValid())
        m_endEdit->setTime(record.endTime());
    m_statusCombo->setCurrentIndex(static_cast<int>(record.status()));
    updateActualDuration();
    if (!record.subject().isEmpty()) {
        if (m_subjectCombo->findText(record.subject()) < 0)
            m_subjectCombo->addItem(record.subject());
        m_subjectCombo->setCurrentText(record.subject());
    }
    m_noteEdit->setText(record.note());
    rebuildLabels();
}

StudyRecord RecordEditDialog::record() const
{
    StudyRecord r = m_original;
    r.setDate(m_date);
    r.setStartTime(m_startEdit->time());
    r.setEndTime(m_endEdit->time());
    r.setActualContent(m_contentEdit->toPlainText().trimmed());
    r.setStatus(static_cast<RecordStatus>(m_statusCombo->currentIndex()));
    r.setActualDuration(m_durationSpin->value());
    r.setSubject(m_subjectCombo->currentText().trimmed());
    r.setNote(m_noteEdit->text().trimmed());
    if (m_mode == Mode::TodoTask) {
        r.setPlannedTask(m_titleEdit->text().trimmed());
        r.setActualContent(QString());
        r.setStartTime(QTime());
        r.setEndTime(QTime());
        r.setPlannedDuration(m_durationSpin->value());
        r.setActualDuration(0);
        r.setOrigin(RecordOrigin::Planned);
        r.setScheduleId(QString());
        r.setTaskId(QString());
        r.setRoutineTaskId(QString());
        r.setRoutineSubtaskId(QString());
        r.setStatus(RecordStatus::NotStarted);
        return r;
    }
    if (m_mode != Mode::Edit) {
        const QString name = m_titleEdit->text().trimmed();
        // 临时任务 / 计划外活动：名称写入 planned_task 便于时间轴展示，
        // 同时保证「计划做了什么」与「实际做了什么」都可追溯
        r.setPlannedTask(QString());
        r.setActualContent(name.isEmpty() ? r.actualContent()
                                          : (r.actualContent().isEmpty()
                                                 ? name
                                                 : name + QStringLiteral("：") + r.actualContent()));
        r.setOrigin(m_mode == Mode::TemporaryTask ? RecordOrigin::TemporaryTask
                                                  : RecordOrigin::OffPlanActivity);
        r.setPlannedDuration(0);
        r.setScheduleId(QString());
        r.setTaskId(QString());
        r.setStatus(m_mode == Mode::TemporaryTask
                        ? static_cast<RecordStatus>(m_statusCombo->currentIndex())
                        : RecordStatus::Completed);
    }
    return r;
}

void RecordEditDialog::accept()
{
    if (m_mode != Mode::Edit && m_titleEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("缺少名称"),
                             QStringLiteral("请填写任务或活动名称。"));
        return;
    }
    if (m_mode != Mode::TodoTask && m_startEdit->time() >= m_endEdit->time()) {
        QMessageBox::warning(this, QStringLiteral("时间不合法"),
                             QStringLiteral("结束时间必须晚于开始时间。"));
        return;
    }
    QDialog::accept();
}

void RecordEditDialog::onDeleteClicked()
{
    if (QMessageBox::question(this, QStringLiteral("删除记录"),
                              QStringLiteral("确定删除这条实际执行记录吗？"),
                              QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
        m_deleted = true;
        QDialog::accept();      // 关闭对话框并交由外层处理删除
    }
}
