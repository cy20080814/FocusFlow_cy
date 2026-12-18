#pragma once

#include <QWidget>

struct AppContext;
class QTableWidget;

class RoutineTaskWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RoutineTaskWidget(AppContext* context, QWidget* parent = nullptr);
    void refresh();

private:
    QString selectedId() const;
    void fillTable();
    void onAdd();
    void onEdit();
    void onDelete();

    AppContext* m_ctx = nullptr;
    QTableWidget* m_table = nullptr;
};
