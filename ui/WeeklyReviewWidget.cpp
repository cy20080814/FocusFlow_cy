#include "ui/WeeklyReviewWidget.h"

#include <algorithm>

#include <QCalendarWidget>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "managers/StudyRecordManager.h"
#include "models/StudyRecord.h"
#include "services/AppContext.h"

QDate WeeklyReviewWidget::mondayOf(QDate date)
{
    const QDate d = date.isValid() ? date : QDate::currentDate();
    return d.addDays(-(d.dayOfWeek() - 1));
}

WeeklyReviewWidget::WeeklyReviewWidget(AppContext* ctx, QWidget* parent)
    : QWidget(parent), m_ctx(ctx), m_weekStart(mondayOf(QDate::currentDate())),
      m_selectedDate(QDate::currentDate())
{
    buildUi();
    refresh();
}

void WeeklyReviewWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 24);
    root->setSpacing(14);

    auto* titleRow = new QHBoxLayout();
    auto* title = new QLabel(QStringLiteral("每周复盘 Weekly Review"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    auto* previous = new QPushButton(QStringLiteral("◀ 上一周"), this);
    previous->setObjectName(QStringLiteral("prevWeekButton"));
    auto* current = new QPushButton(QStringLiteral("本周"), this);
    current->setObjectName(QStringLiteral("thisWeekButton"));
    auto* next = new QPushButton(QStringLiteral("下一周 ▶"), this);
    next->setObjectName(QStringLiteral("nextWeekButton"));
    titleRow->addWidget(previous);
    titleRow->addWidget(current);
    titleRow->addWidget(next);
    root->addLayout(titleRow);

    m_rangeLabel = new QLabel(this);
    m_rangeLabel->setObjectName(QStringLiteral("weekRangeLabel"));
    root->addWidget(m_rangeLabel);

    auto* body = new QHBoxLayout();
    body->setSpacing(14);
    auto* calendarCard = new QFrame(this);
    calendarCard->setObjectName(QStringLiteral("card"));
    auto* calendarLayout = new QVBoxLayout(calendarCard);
    calendarLayout->setContentsMargins(14, 12, 14, 14);
    auto* calendarTitle = new QLabel(QStringLiteral("选择日期"), calendarCard);
    calendarTitle->setObjectName(QStringLiteral("cardTitle"));
    m_calendar = new QCalendarWidget(calendarCard);
    m_calendar->setObjectName(QStringLiteral("weeklyCalendar"));
    m_calendar->setFirstDayOfWeek(Qt::Monday);
    m_calendar->setGridVisible(false);
    m_calendar->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    calendarLayout->addWidget(calendarTitle);
    calendarLayout->addWidget(m_calendar, 1);
    body->addWidget(calendarCard, 1);

    auto* dayCard = new QFrame(this);
    dayCard->setObjectName(QStringLiteral("card"));
    auto* dayLayout = new QVBoxLayout(dayCard);
    dayLayout->setContentsMargins(14, 12, 14, 14);
    dayLayout->setSpacing(9);
    m_dayHeading = new QLabel(dayCard);
    m_dayHeading->setObjectName(QStringLiteral("cardTitle"));
    dayLayout->addWidget(m_dayHeading);
    m_doneTable = new QTableWidget(0, 3, dayCard);
    m_doneTable->setObjectName(QStringLiteral("weeklyDoneTable"));
    m_doneTable->setHorizontalHeaderLabels({QStringLiteral("完成时间"), QStringLiteral("任务"), QStringLiteral("实际完成情况")});
    m_doneTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_doneTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_doneTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_doneTable->setEditTriggers(QTableWidget::NoEditTriggers);
    m_doneTable->setSelectionMode(QTableWidget::NoSelection);
    m_doneTable->verticalHeader()->setVisible(false);
    m_doneTable->setShowGrid(false);
    dayLayout->addWidget(m_doneTable, 1);
    auto* summaryTitle = new QLabel(QStringLiteral("当日简短总结"), dayCard);
    summaryTitle->setObjectName(QStringLiteral("cardTitle"));
    m_summaryLabel = new QLabel(dayCard);
    m_summaryLabel->setObjectName(QStringLiteral("weeklyDaySummary"));
    m_summaryLabel->setWordWrap(true);
    m_summaryLabel->setMinimumHeight(46);
    dayLayout->addWidget(summaryTitle);
    dayLayout->addWidget(m_summaryLabel);
    body->addWidget(dayCard, 2);
    root->addLayout(body, 1);

    auto* highlightCard = new QFrame(this);
    highlightCard->setObjectName(QStringLiteral("weeklyHighlightCard"));
    auto* highlightLayout = new QVBoxLayout(highlightCard);
    highlightLayout->setContentsMargins(16, 12, 16, 14);
    highlightLayout->setSpacing(8);
    auto* highlightTitle = new QLabel(QStringLiteral("本周小确幸"), highlightCard);
    highlightTitle->setObjectName(QStringLiteral("cardTitle"));
    auto* help = new QLabel(QStringLiteral("每件事单独一行，按本周归档；之后切换到对应周就能回看。"), highlightCard);
    help->setObjectName(QStringLiteral("hint"));
    m_highlightEdit = new QPlainTextEdit(highlightCard);
    m_highlightEdit->setObjectName(QStringLiteral("weeklyHighlightEdit"));
    m_highlightEdit->setPlaceholderText(QStringLiteral("例如：和朋友吃了顿喜欢的饭\n终于弄懂了一个难点\n今天有认真休息……"));
    m_highlightEdit->setFixedHeight(92);
    auto* saveRow = new QHBoxLayout();
    auto* save = new QPushButton(QStringLiteral("保存本周小确幸"), highlightCard);
    save->setObjectName(QStringLiteral("saveNoteButton"));
    m_saveStatus = new QLabel(highlightCard);
    m_saveStatus->setObjectName(QStringLiteral("noteStatus"));
    saveRow->addWidget(save);
    saveRow->addWidget(m_saveStatus);
    saveRow->addStretch(1);
    highlightLayout->addWidget(highlightTitle);
    highlightLayout->addWidget(help);
    highlightLayout->addWidget(m_highlightEdit);
    highlightLayout->addLayout(saveRow);
    root->addWidget(highlightCard);

    connect(previous, &QPushButton::clicked, this, [this] { setWeekStart(m_weekStart.addDays(-7)); });
    connect(next, &QPushButton::clicked, this, [this] { setWeekStart(m_weekStart.addDays(7)); });
    connect(current, &QPushButton::clicked, this, [this] { setWeekStart(QDate::currentDate()); });
    connect(m_calendar, &QCalendarWidget::clicked, this, [this](QDate date) {
        m_selectedDate = date;
        m_weekStart = mondayOf(date);
        refresh();
    });
    connect(save, &QPushButton::clicked, this, [this] { saveHighlight(); });
    connect(m_highlightEdit, &QPlainTextEdit::textChanged, this, [this] {
        if (m_ctx && m_ctx->studyRecordManager)
            m_ctx->studyRecordManager->setWeeklyHighlight(m_weekStart, m_highlightEdit->toPlainText());
    });
}

void WeeklyReviewWidget::setWeekStart(QDate date)
{
    if (!date.isValid()) return;
    m_weekStart = mondayOf(date);
    m_selectedDate = m_weekStart;
    refresh();
}

void WeeklyReviewWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void WeeklyReviewWidget::refresh()
{
    if (m_selectedDate < m_weekStart || m_selectedDate > m_weekStart.addDays(6))
        m_selectedDate = m_weekStart;
    m_calendar->setSelectedDate(m_selectedDate);
    m_rangeLabel->setText(QStringLiteral("%1 ~ %2  |  第 %3 周")
        .arg(m_weekStart.toString(QStringLiteral("yyyy-MM-dd")))
        .arg(m_weekStart.addDays(6).toString(QStringLiteral("yyyy-MM-dd")))
        .arg(m_weekStart.weekNumber()));
    if (m_ctx && m_ctx->studyRecordManager)
        m_highlightEdit->setPlainText(m_ctx->studyRecordManager->weeklyHighlight(m_weekStart));
    else
        m_highlightEdit->clear();
    m_saveStatus->clear();
    refreshSelectedDay();
}

void WeeklyReviewWidget::refreshSelectedDay()
{
    m_dayHeading->setText(m_selectedDate.toString(QStringLiteral("M月d日 dddd")) + QStringLiteral(" · Done"));
    m_doneTable->setRowCount(0);
    if (m_ctx && m_ctx->studyRecordManager) {
        QList<StudyRecord> records = m_ctx->studyRecordManager->onDate(m_selectedDate);
        records.erase(std::remove_if(records.begin(), records.end(), [](const StudyRecord& record) {
            return !record.isCompleted();
        }), records.end());
        std::sort(records.begin(), records.end(), [](const StudyRecord& a, const StudyRecord& b) {
            return a.startTime() < b.startTime();
        });
        m_doneTable->setRowCount(records.size());
        for (int row = 0; row < records.size(); ++row) {
            const StudyRecord& record = records.at(row);
            const QString time = record.startTime().isValid() ? record.startTime().toString(QStringLiteral("HH:mm")) : QStringLiteral("—");
            const QStringList cells = {time, record.plannedTask(), record.actualContent()};
            for (int col = 0; col < cells.size(); ++col)
                m_doneTable->setItem(row, col, new QTableWidgetItem(cells.at(col).isEmpty() ? QStringLiteral("—") : cells.at(col)));
        }
        const QString note = m_ctx->studyRecordManager->dailyNote(m_selectedDate).trimmed();
        m_summaryLabel->setText(note.isEmpty() ? QStringLiteral("这一天还没有简短总结。") : note);
    } else {
        m_summaryLabel->setText(QStringLiteral("暂无复盘记录。"));
    }
    if (m_doneTable->rowCount() == 0)
        m_doneTable->setRowCount(1), m_doneTable->setItem(0, 0, new QTableWidgetItem(QStringLiteral("暂无完成事项")));
}

void WeeklyReviewWidget::saveHighlight()
{
    if (!m_ctx || !m_ctx->studyRecordManager) return;
    m_ctx->studyRecordManager->setWeeklyHighlight(m_weekStart, m_highlightEdit->toPlainText());
    m_saveStatus->setText(QStringLiteral("已保存"));
}

QString WeeklyReviewWidget::summaryText() const
{
    return m_summaryLabel ? m_summaryLabel->text() : QString();
}
