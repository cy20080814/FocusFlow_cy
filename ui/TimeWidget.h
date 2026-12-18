#pragma once

#include <QWidget>

struct AppContext;
class QTabWidget;

// 时间管理页面（规划文档 4.1 / 模块二）
// 两个分页：时间框架（自定义时间段）、常驻任务
class TimeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TimeWidget(AppContext* context, QWidget* parent = nullptr);

private:
    void buildUi();

    AppContext* m_context = nullptr;
    QTabWidget* m_tabs = nullptr;
};
