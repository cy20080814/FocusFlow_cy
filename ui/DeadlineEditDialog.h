#pragma once

#include <QDialog>

#include "models/Deadline.h"

struct AppContext;
class QCheckBox;
class QDateEdit;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QTimeEdit;

// DDL 添加 / 编辑对话框（规划文档 4.1 / 4.3）
// 名称、截止日期、截止时间、关联已有学习任务（可多选）、独立 DDL、完成状态。
// 一个任务只能关联一个 DDL：已被其它 DDL 占用的任务在此不可勾选。
class DeadlineEditDialog : public QDialog
{
    Q_OBJECT
public:
    explicit DeadlineEditDialog(AppContext* context,
                                const Deadline& deadline = Deadline(),
                                QWidget* parent = nullptr);

    Deadline deadline() const;
    bool deleteRequested() const { return m_deleteRequested; }

protected:
    void accept() override;

private:
    void buildUi();
    void loadTasks();

    AppContext*      m_ctx = nullptr;
    Deadline         m_deadline;
    bool             m_deleteRequested = false;
    QLineEdit*       m_nameEdit = nullptr;
    QDateEdit*       m_dateEdit = nullptr;
    QTimeEdit*       m_timeEdit = nullptr;
    QListWidget*     m_taskList = nullptr;
    QCheckBox*       m_schedulingCheck = nullptr;
    QPlainTextEdit*  m_noteEdit = nullptr;
    QCheckBox*       m_completedCheck = nullptr;
};
