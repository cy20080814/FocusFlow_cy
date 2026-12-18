#pragma once

#include <QDialog>

#include "models/Task.h"

class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;

// 学习任务添加 / 编辑对话框（规划文档 3.1 / 3.2）
// 预计耗时细分为「最小预计时间 / 最大预计时间」；
// 四象限由重要程度、紧急程度两个独立选项决定，系统自动归类并实时提示。
class TaskEditDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TaskEditDialog(const Task& task = Task(), QWidget* parent = nullptr);

    Task task() const;
    bool deleteRequested() const { return m_deleteRequested; }

protected:
    void accept() override;

private:
    void buildUi();
    void updateQuadrantHint();

    Task            m_task;
    bool            m_deleteRequested = false;
    QLineEdit*      m_nameEdit = nullptr;
    QPlainTextEdit* m_descriptionEdit = nullptr;
    QCheckBox*      m_hasDeadlineCheck = nullptr;
    QDateTimeEdit*  m_deadlineEdit = nullptr;
    QCheckBox*      m_hasAvailableFromCheck = nullptr;
    QDateTimeEdit*  m_availableFromEdit = nullptr;
    QSpinBox*       m_minDurationSpin = nullptr;
    QSpinBox*       m_maxDurationSpin = nullptr;
    QCheckBox*      m_importantCheck = nullptr;
    QCheckBox*      m_urgentCheck = nullptr;
    QComboBox*      m_statusCombo = nullptr;
    QComboBox*      m_categoryCombo = nullptr;
    QSpinBox*       m_completedSpin = nullptr;
    QLabel*         m_quadrantHint = nullptr;
};
