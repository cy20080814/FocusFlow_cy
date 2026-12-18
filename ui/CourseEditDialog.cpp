#include "ui/CourseEditDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace {
struct ColorOption {
    const char* name;
    const char* value;
};
const ColorOption kColors[] = {
    { "自动",       "" },
    { "蓝色",   "#3b82f6" },
    { "绿色",   "#10b981" },
    { "橙色",   "#f59e0b" },
    { "紫色",   "#8b5cf6" },
    { "粉色",   "#ec4899" },
    { "青色",   "#06b6d4" },
    { "黄绿",   "#84cc16" },
    { "橘红",   "#f97316" }
};
const char* const kWeekNames[7] = { "周一", "周二", "周三", "周四", "周五", "周六", "周日" };
}

CourseEditDialog::CourseEditDialog(const Course& course, QWidget* parent)
    : QDialog(parent)
    , m_course(course)
{
    setWindowTitle(m_course.id().isEmpty() ? QStringLiteral("添加课程") : QStringLiteral("编辑课程"));
    setMinimumWidth(380);
    buildUi();
}

void CourseEditDialog::buildUi()
{
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setSpacing(12);

    m_nameEdit = new QLineEdit(m_course.name(), this);
    m_nameEdit->setPlaceholderText(QStringLiteral("例如：高等数学"));
    form->addRow(QStringLiteral("课程名称 *"), m_nameEdit);

    m_dayCombo = new QComboBox(this);
    for (int d = 0; d < 7; ++d)
        m_dayCombo->addItem(QString::fromUtf8(kWeekNames[d]));
    m_dayCombo->setCurrentIndex(qBound(0, m_course.dayOfWeek() - 1, 6));
    form->addRow(QStringLiteral("上课星期 *"), m_dayCombo);

    m_startEdit = new QTimeEdit(m_course.startTime().isValid() ? m_course.startTime() : QTime(8, 0), this);
    m_endEdit   = new QTimeEdit(m_course.endTime().isValid() ? m_course.endTime() : QTime(9, 40), this);
    m_startEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    m_endEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    form->addRow(QStringLiteral("开始时间 *"), m_startEdit);
    form->addRow(QStringLiteral("结束时间 *"), m_endEdit);

    m_locationEdit = new QLineEdit(m_course.location(), this);
    m_locationEdit->setPlaceholderText(QStringLiteral("可选，例如：教三 301"));
    form->addRow(QStringLiteral("上课地点"), m_locationEdit);

    m_noteEdit = new QPlainTextEdit(m_course.note(), this);
    m_noteEdit->setPlaceholderText(QStringLiteral("可选，例如：任课教师、课程说明"));
    m_noteEdit->setMaximumHeight(80);
    form->addRow(QStringLiteral("备注"), m_noteEdit);

    m_colorCombo = new QComboBox(this);
    for (const ColorOption& option : kColors)
        m_colorCombo->addItem(QString::fromUtf8(option.name), QString::fromUtf8(option.value));
    const int colorIndex = m_colorCombo->findData(m_course.color());
    m_colorCombo->setCurrentIndex(colorIndex >= 0 ? colorIndex : 0);
    form->addRow(QStringLiteral("课程颜色"), m_colorCombo);

    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    if (!m_course.id().isEmpty()) {
        auto* deleteButton = buttons->addButton(QStringLiteral("删除课程"), QDialogButtonBox::DestructiveRole);
        connect(deleteButton, &QPushButton::clicked, this, [this]() {
            m_deleteRequested = true;
            QDialog::accept();
        });
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

void CourseEditDialog::accept()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("数据不完整"), QStringLiteral("请填写课程名称。"));
        m_nameEdit->setFocus();
        return;
    }
    if (m_startEdit->time() >= m_endEdit->time()) {
        QMessageBox::warning(this, QStringLiteral("时间不合法"), QStringLiteral("结束时间必须晚于开始时间。"));
        m_endEdit->setFocus();
        return;
    }
    QDialog::accept();
}

Course CourseEditDialog::course() const
{
    Course c = m_course;
    c.setName(m_nameEdit->text().trimmed());
    c.setDayOfWeek(m_dayCombo->currentIndex() + 1);
    c.setStartTime(m_startEdit->time());
    c.setEndTime(m_endEdit->time());
    c.setLocation(m_locationEdit->text().trimmed());
    c.setNote(m_noteEdit->toPlainText().trimmed());
    c.setColor(m_colorCombo->currentData().toString());
    return c;
}
