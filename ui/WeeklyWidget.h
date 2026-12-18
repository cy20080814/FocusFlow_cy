#pragma once

#include <QDate>
#include <QTime>
#include <QWidget>

struct AppContext;
class QLabel;
class QScrollArea;
class QShowEvent;
class WeeklyScheduleView;

// 周计划页面（规划文档 4.1 / 模块一 + 模块二 2.3）
// 顶部：切换周次 + 添加课程；主体：周课程表视图；
// 点击课程块查看/修改/删除，点击空白区域快速添加；淡绿色底纹为空闲时间。
class WeeklyWidget : public QWidget
{
    Q_OBJECT
public:
    explicit WeeklyWidget(AppContext* context, QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;   // 页面显示时用最新数据刷新

private slots:
    void onAddCourse(int dayOfWeek = 0, QTime time = QTime());
    void onCourseClicked(const QString& courseId);
    void onPrevWeek();
    void onNextWeek();
    void onThisWeek();

private:
    void buildUi();
    void refresh();
    void refreshFreeSlots();
    void updateWeekLabel();
    static QDate mondayOf(QDate date);

    AppContext*         m_ctx = nullptr;
    WeeklyScheduleView* m_view = nullptr;
    QScrollArea*        m_scroll = nullptr;
    QLabel*             m_weekLabel = nullptr;
    QLabel*             m_infoLabel = nullptr;
    QDate               m_weekStart;
};
