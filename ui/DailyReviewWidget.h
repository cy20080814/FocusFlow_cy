#pragma once

#include <QDate>
#include <QList>
#include <QWidget>

#include "ui/RecordEditDialog.h"

struct AppContext;
class QDateEdit;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QShowEvent;

// 模块六 6.1：每日复盘
// 按一天时间轴展示「时间 | 计划任务 | 实际完成情况 | 状态」，
// 支持修改实际完成状态、记录实际学习时长、添加临时完成的任务、记录计划外活动、
// 填写每日简短总结。核心原则：区分「计划做了什么」和「实际做了什么」。
class DailyReviewWidget : public QWidget
{
public:
    explicit DailyReviewWidget(AppContext* ctx, QWidget* parent = nullptr);

    QDate currentDate() const { return m_date; }
    void setDate(QDate date);
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void buildUi();
    void refreshStats();
    void refreshTable();
    void loadNote();
    QStringList subjectOptions() const;
    void editSelected(QTableWidget* table);
    void addConfiguredTask(bool markCompleted);
    void addRecord(RecordEditDialog::Mode mode);
    void removeSelected(QTableWidget* table);
    void saveNote();
    QString selectedRecordId(const QTableWidget* table) const;

    AppContext* m_ctx = nullptr;
    QDate m_date;

    QDateEdit*     m_dateEdit = nullptr;
    QTableWidget*  m_todoTable = nullptr;
    QTableWidget*  m_doneTable = nullptr;
    QPlainTextEdit* m_noteEdit = nullptr;
    QProgressBar*  m_progressBar = nullptr;
    QLabel*        m_statsText = nullptr;
    QLabel*        m_noteStatus = nullptr;
    QLabel*        m_freeTimeLabel = nullptr;
    QList<QLabel*> m_statValues;
};
