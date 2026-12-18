#pragma once

#include <QDialog>
#include <QTime>

#include "models/Course.h"

class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTimeEdit;

// 课程添加 / 编辑对话框（规划文档 1.1「课程信息管理」）
// 字段：名称、上课星期、起止时间、地点（可选）、备注（可选）、课程颜色（可选）
class CourseEditDialog : public QDialog
{
    Q_OBJECT
public:
    // 传入的课程 id 为空表示新增；非空表示编辑（此时提供删除按钮）
    explicit CourseEditDialog(const Course& course = Course(), QWidget* parent = nullptr);

    Course course() const;                  // 组装后的课程（id 保持不变）
    bool deleteRequested() const { return m_deleteRequested; }

protected:
    void accept() override;                // 保存前做数据校验

private:
    void buildUi();

    Course          m_course;
    bool            m_deleteRequested = false;
    QLineEdit*      m_nameEdit = nullptr;
    QComboBox*      m_dayCombo = nullptr;
    QTimeEdit*      m_startEdit = nullptr;
    QTimeEdit*      m_endEdit = nullptr;
    QLineEdit*      m_locationEdit = nullptr;
    QPlainTextEdit* m_noteEdit = nullptr;
    QComboBox*      m_colorCombo = nullptr;
};
