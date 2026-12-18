#pragma once

#include <QDate>
#include <QDialog>

#include "models/StudyRecord.h"

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTimeEdit;

// 模块六 6.1：实际执行记录编辑对话框
// 三种用途：编辑计划任务的实际完成情况 / 添加临时完成的任务 / 记录计划外活动。
class RecordEditDialog : public QDialog
{
public:
    enum class Mode { Edit, TemporaryTask, OffPlanActivity, TodoTask };

    explicit RecordEditDialog(QDate date, QWidget* parent = nullptr);

    void setMode(Mode mode);
    void setRecord(const StudyRecord& record);
    void setSubjects(const QStringList& subjects);
    Mode mode() const { return m_mode; }
    StudyRecord record() const;
    bool deleted() const { return m_deleted; }

public:
    void accept() override;               // 重写 QDialog 虚函数，校验后再接受

private:
    void rebuildLabels();
    void updateActualDuration();
    void onDeleteClicked();

    QFormLayout* m_form = nullptr;

    Mode         m_mode = Mode::Edit;
    QDate        m_date;
    StudyRecord  m_original;
    bool         m_deleted = false;

    QLabel*       m_plannedLabel = nullptr;
    QLabel*       m_contentLabel = nullptr;
    QLabel*       m_dateLabel = nullptr;
    QLabel*       m_durationLabel = nullptr;
    QLabel*       m_timeLabel = nullptr;
    QWidget*      m_timeContainer = nullptr;
    QLineEdit*    m_titleEdit = nullptr;      // 临时任务 / 计划外活动的名称
    QPlainTextEdit* m_contentEdit = nullptr; // 实际完成情况
    QTimeEdit*    m_startEdit = nullptr;
    QTimeEdit*    m_endEdit = nullptr;
    QComboBox*    m_statusCombo = nullptr;
    QSpinBox*     m_durationSpin = nullptr;
    QComboBox*    m_subjectCombo = nullptr;
    QLineEdit*    m_noteEdit = nullptr;
    QPushButton*  m_deleteButton = nullptr;
};
