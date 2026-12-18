#pragma once

#include <QDialog>
#include <QList>

#include "models/RoutineTask.h"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTimeEdit;
class QDateTimeEdit;
class QGroupBox;
class QTableWidget;

// 常驻任务添加 / 编辑对话框（规划文档 2.2「常驻任务管理」）
// 采用周期性重复机制：每天，或每周指定星期（文档九.1）
class RoutineTaskEditDialog : public QDialog
{
    Q_OBJECT
public:
    explicit RoutineTaskEditDialog(const RoutineTask& task = RoutineTask(), QWidget* parent = nullptr);

    RoutineTask task() const;
    bool deleteRequested() const { return m_deleteRequested; }

protected:
    void accept() override;

private:
    void buildUi();
    void updateModeUi();

    RoutineTask     m_task;
    bool            m_deleteRequested = false;
    QLineEdit*      m_nameEdit = nullptr;
    QComboBox*      m_modeCombo = nullptr;
    QGroupBox*      m_fixedPanel = nullptr;
    QGroupBox*      m_flexiblePanel = nullptr;
    QGroupBox*      m_structuredPanel = nullptr;
    QTableWidget*   m_subtaskTable = nullptr;
    QTimeEdit*      m_startEdit = nullptr;
    QTimeEdit*      m_endEdit = nullptr;
    QSpinBox*       m_durationSpin = nullptr;
    QSpinBox*       m_weeklyFrequencySpin = nullptr;
    QComboBox*      m_repeatCombo = nullptr;
    QComboBox*      m_typeCombo = nullptr;
    QComboBox*      m_categoryCombo = nullptr;
    QList<QCheckBox*> m_dayChecks;
    QCheckBox*      m_enabledCheck = nullptr;
    QCheckBox*      m_importantCheck = nullptr;
    QCheckBox*      m_urgentCheck = nullptr;
    QCheckBox*      m_deadlineCheck = nullptr;
    QDateTimeEdit*  m_deadlineEdit = nullptr;
    QPlainTextEdit* m_noteEdit = nullptr;
};
