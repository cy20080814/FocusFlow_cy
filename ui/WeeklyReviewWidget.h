#pragma once

#include <QDate>
#include <QWidget>

struct AppContext;
class QCalendarWidget;
class QLabel;
class QPlainTextEdit;
class QShowEvent;
class QTableWidget;

class WeeklyReviewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit WeeklyReviewWidget(AppContext* ctx, QWidget* parent = nullptr);
    QDate weekStart() const { return m_weekStart; }
    void setWeekStart(QDate date);
    void refresh();
    QString summaryText() const;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void buildUi();
    void refreshSelectedDay();
    void saveHighlight();
    static QDate mondayOf(QDate date);

    AppContext* m_ctx = nullptr;
    QDate m_weekStart;
    QDate m_selectedDate;
    QCalendarWidget* m_calendar = nullptr;
    QLabel* m_rangeLabel = nullptr;
    QLabel* m_dayHeading = nullptr;
    QTableWidget* m_doneTable = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QPlainTextEdit* m_highlightEdit = nullptr;
    QLabel* m_saveStatus = nullptr;
};
