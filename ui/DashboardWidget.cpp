#include "ui/DashboardWidget.h"

#include <algorithm>

#include <QAbstractItemView>
#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QInputDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QTimeEdit>
#include <QLineEdit>
#include <QToolButton>
#include <QStyle>
#include <QPainter>
#include <QPen>
#include <QIcon>
#include <QShowEvent>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QUuid>

#include "managers/CourseManager.h"
#include "managers/DeadlineManager.h"
#include "managers/TaskManager.h"
#include "managers/RoutineTaskManager.h"
#include "managers/ScheduleManager.h"
#include "models/TimeSettings.h"
#include "services/AppContext.h"
#include "services/DataService.h"
#include "ui/DeadlineEditDialog.h"

namespace {
QIcon lineIcon(const QString& kind)
{
    QPixmap pixmap(20, 20);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(QStringLiteral("#64748b")), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (kind == QStringLiteral("calendar")) {
        p.drawRoundedRect(3, 4, 14, 13, 2, 2); p.drawLine(3, 8, 17, 8);
        p.drawLine(7, 2, 7, 6); p.drawLine(13, 2, 13, 6);
        p.drawPoint(7, 11); p.drawPoint(11, 11); p.drawPoint(7, 14); p.drawPoint(11, 14);
    } else if (kind == QStringLiteral("task")) {
        p.drawRoundedRect(3, 3, 14, 14, 2, 2); p.drawLine(6, 8, 8, 10); p.drawLine(8, 10, 12, 6);
        p.drawLine(6, 13, 14, 13);
    } else if (kind == QStringLiteral("edit")) {
        p.drawLine(5, 15, 6, 11); p.drawLine(6, 11, 14, 3); p.drawLine(14, 3, 17, 6);
        p.drawLine(17, 6, 9, 14); p.drawLine(9, 14, 5, 15); p.drawLine(4, 18, 17, 18);
    } else if (kind == QStringLiteral("delete")) {
        p.drawLine(4, 6, 16, 6); p.drawLine(7, 6, 8, 17); p.drawLine(13, 6, 12, 17);
        p.drawLine(6, 6, 7, 3); p.drawLine(7, 3, 13, 3); p.drawLine(13, 3, 14, 6);
        p.drawLine(7, 17, 13, 17);
    } else if (kind == QStringLiteral("done")) {
        p.drawEllipse(3, 3, 14, 14); p.drawLine(6, 10, 9, 13); p.drawLine(9, 13, 14, 7);
    } else if (kind == QStringLiteral("add")) {
        p.drawEllipse(3, 3, 14, 14); p.drawLine(10, 6, 10, 14); p.drawLine(6, 10, 14, 10);
    } else {
        p.drawEllipse(4, 4, 12, 12); p.drawLine(10, 6, 10, 10); p.drawLine(10, 10, 13, 12);
    }
    p.end();
    return QIcon(pixmap);
}

// 规划文档 4.2 展示规则：已逾期红 / 24h 内橙红 / 3 天内橙 / 3 天以上普通 / 已完成灰绿
const char* const kUrgencyColors[5] = { "#dc2626", "#ea580c", "#d97706", "#1f2937", "#059669" };
const char* const kUrgencyBackgrounds[5] = { "#fef2f2", "#fff1ee", "#fffbeb", "#ffffff", "#f0fdf4" };
const char* const kQuadrantNames[4] = { "P1", "P2", "P3", "P4" };
const char* const kStatusNames[4] = { "待办", "进行中", "已完成", "已取消" };

QColor urgencyColor(DeadlineUrgency u)
{
    return QColor(QString::fromUtf8(kUrgencyColors[qBound(0, static_cast<int>(u), 4)]));
}

QColor urgencyBackground(DeadlineUrgency u)
{
    return QColor(QString::fromUtf8(kUrgencyBackgrounds[qBound(0, static_cast<int>(u), 4)]));
}

QString durationRangeText(const Task& t)
{
    if (t.minEstimatedDuration() == t.maxEstimatedDuration())
        return QStringLiteral("%1 分钟").arg(t.minEstimatedDuration());
    return QStringLiteral("%1–%2 分钟").arg(t.minEstimatedDuration()).arg(t.maxEstimatedDuration());
}

QString quadrantText(Quadrant q)
{
    return QString::fromUtf8(kQuadrantNames[qBound(0, static_cast<int>(q) - 1, 3)]);
}

QString statusText(TaskStatus s)
{
    return QString::fromUtf8(kStatusNames[qBound(0, static_cast<int>(s), 3)]);
}

struct DdlColorPair { QColor foreground; QColor background; };

DdlColorPair ddlColorForRemaining(qint64 seconds)
{
    constexpr qint64 day = 24 * 60 * 60;
    if (seconds < 0) return {QColor(QStringLiteral("#a9444b")), QColor(QStringLiteral("#f9e9eb"))};
    if (seconds <= day) return {QColor(QStringLiteral("#c6534a")), QColor(QStringLiteral("#fff0ed"))};
    if (seconds <= 3 * day) return {QColor(QStringLiteral("#c56b35")), QColor(QStringLiteral("#fff2e8"))};
    if (seconds <= 5 * day) return {QColor(QStringLiteral("#a8792c")), QColor(QStringLiteral("#fff8e9"))};
    if (seconds <= 7 * day) return {QColor(QStringLiteral("#527b80")), QColor(QStringLiteral("#edf5f4"))};
    return {QColor(QStringLiteral("#334155")), QColor(QStringLiteral("#ffffff"))};
}

void configureTable(QTableWidget* table, const QStringList& headers)
{
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(36);
    table->setShowGrid(false);
}

void fillRow(QTableWidget* table, int row, const QStringList& texts,
             const QColor& background, const QString& id = QString())
{
    for (int col = 0; col < texts.size(); ++col) {
        auto* item = new QTableWidgetItem(texts.at(col));
        item->setBackground(background);
        if (col == 0 && !id.isEmpty())
            item->setData(Qt::UserRole, id);
        table->setItem(row, col, item);
    }
}

class PlannerPeriodDialog : public QDialog
{
public:
    explicit PlannerPeriodDialog(const PlanningPeriod& period, QWidget* parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(QStringLiteral("设置规划时期"));
        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout();
        const QDate today = QDate::currentDate();
        m_start = new QDateEdit(period.startDate.isValid() ? period.startDate : today, this);
        m_end = new QDateEdit(period.endDate.isValid() ? period.endDate : today.addDays(6), this);
        m_start->setCalendarPopup(true); m_end->setCalendarPopup(true);
        m_start->setDisplayFormat(QStringLiteral("yyyy-MM-dd")); m_end->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        form->addRow(QStringLiteral("开始日期"), m_start);
        form->addRow(QStringLiteral("结束日期"), m_end);
        layout->addLayout(form);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            if (m_start->date() > m_end->date()) {
                QMessageBox::warning(this, QStringLiteral("规划时期无效"), QStringLiteral("结束日期不能早于开始日期。"));
                return;
            }
            QDialog::accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttons);
    }

    PlanningPeriod period() const { PlanningPeriod value; value.startDate = m_start->date(); value.endDate = m_end->date(); return value; }

private:
    QDateEdit* m_start = nullptr;
    QDateEdit* m_end = nullptr;
};
} // namespace

DashboardWidget::DashboardWidget(AppContext* context, QWidget* parent)
    : QWidget(parent)
    , m_ctx(context)
{
    buildUi();
    refresh();
}

void DashboardWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void DashboardWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 16);
    root->setSpacing(12);

    auto* pageTitle = new QLabel(QStringLiteral("首页 Dashboard"), this);
    pageTitle->setObjectName(QStringLiteral("pageTitle"));
    root->addWidget(pageTitle);

    // ===== 1. 首页最醒目区域：DDL 管理（放在课程表与任务列表上方） =====
    auto* ddlPanel = new QFrame(this);
    ddlPanel->setObjectName(QStringLiteral("ddlPanel"));
    auto* ddlLayout = new QVBoxLayout(ddlPanel);
    ddlLayout->setContentsMargins(16, 14, 16, 14);
    ddlLayout->setSpacing(10);

    auto* ddlHeader = new QHBoxLayout();
    auto* ddlIcon = new QLabel(ddlPanel);
    ddlIcon->setPixmap(lineIcon(QStringLiteral("calendar")).pixmap(18, 18));
    auto* ddlTitle = new QLabel(QStringLiteral("近期截止事项（DDL）"), ddlPanel);
    ddlTitle->setObjectName(QStringLiteral("ddlTitle"));
    m_ddlStat = new QLabel(ddlPanel);
    m_ddlStat->setObjectName(QStringLiteral("ddlStat"));
    ddlHeader->addWidget(ddlIcon);
    ddlHeader->addWidget(ddlTitle);
    ddlHeader->addSpacing(12);
    ddlHeader->addWidget(m_ddlStat);
    ddlHeader->addStretch(1);
    auto* addButton = new QPushButton(QStringLiteral("+ 添加 DDL"), ddlPanel);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    auto* editButton = new QPushButton(QStringLiteral("编辑"), ddlPanel);
    auto* deleteButton = new QPushButton(QStringLiteral("删除"), ddlPanel);
    auto* completeButton = new QPushButton(QStringLiteral("标记完成"), ddlPanel);
    addButton->setIcon(lineIcon(QStringLiteral("add")));
    editButton->setIcon(lineIcon(QStringLiteral("edit")));
    deleteButton->setIcon(lineIcon(QStringLiteral("delete")));
    completeButton->setIcon(lineIcon(QStringLiteral("done")));
    ddlHeader->addWidget(addButton);
    ddlHeader->addWidget(editButton);
    ddlHeader->addWidget(deleteButton);
    ddlHeader->addWidget(completeButton);
    ddlLayout->addLayout(ddlHeader);

    m_ddlTable = new QTableWidget(0, 5, ddlPanel);
    m_ddlTable->setObjectName(QStringLiteral("ddlTable"));
    configureTable(m_ddlTable, { QStringLiteral("事项"), QStringLiteral("截止时间"),
                                 QStringLiteral("剩余时间"), QStringLiteral("状态"),
                                 QStringLiteral("关联任务") });
    ddlLayout->addWidget(m_ddlTable);

    auto* ruleHint = new QLabel(
        QStringLiteral("按剩余时间渐进提醒：7–5 天青绿 / 5–3 天金色 / 3–1 天橙色 / 24 小时内珊瑚色 / 已逾期深红；"
                       "已完成事项移入下方已完成区，不再显示在 DDL 区。"), ddlPanel);
    ruleHint->setObjectName(QStringLiteral("hint"));
    ruleHint->setWordWrap(true);
    ddlLayout->addWidget(ruleHint);

    // 已完成事项折叠收纳在 DDL 卡片内，默认收起。
    m_completedToggle = new QToolButton(ddlPanel);
    m_completedToggle->setObjectName(QStringLiteral("completedToggle"));
    m_completedToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_completedToggle->setText(QStringLiteral("已完成事项"));
    m_completedToggle->setCheckable(true);
    m_completedToggle->setChecked(false);
    m_completedToggle->setArrowType(Qt::RightArrow);
    m_completedToggle->setIcon(lineIcon(QStringLiteral("done")));
    ddlLayout->addWidget(m_completedToggle, 0, Qt::AlignLeft);

    m_completedContent = new QWidget(ddlPanel);
    auto* doneLayout = new QVBoxLayout(m_completedContent);
    doneLayout->setContentsMargins(0, 0, 0, 0);
    doneLayout->setSpacing(8);
    auto* doneHeader = new QHBoxLayout();
    doneHeader->addStretch(1);
    auto* restoreButton = new QPushButton(QStringLiteral("恢复为待完成"), m_completedContent);
    restoreButton->setIcon(lineIcon(QStringLiteral("task")));
    doneHeader->addWidget(restoreButton);
    doneLayout->addLayout(doneHeader);

    m_completedTable = new QTableWidget(0, 4, m_completedContent);
    m_completedTable->setObjectName(QStringLiteral("completedTable"));
    configureTable(m_completedTable, { QStringLiteral("事项"), QStringLiteral("完成日期"),
                                       QStringLiteral("截止时间"), QStringLiteral("关联任务") });
    doneLayout->addWidget(m_completedTable);
    m_completedContent->hide();
    ddlLayout->addWidget(m_completedContent);
    root->addWidget(ddlPanel);
    connect(m_completedToggle, &QToolButton::toggled, this, [this](bool open) {
        m_completedToggle->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
        m_completedContent->setVisible(open);
    });

    // 首页规划区：按日期时期分组任务，不展开成每天的具体钟点表。
    auto* plannerPanel = new QFrame(this);
    plannerPanel->setObjectName(QStringLiteral("card"));
    auto* plannerRoot = new QVBoxLayout(plannerPanel);
    plannerRoot->setContentsMargins(14, 12, 14, 12);
    plannerRoot->setSpacing(10);
    auto* plannerHeader = new QHBoxLayout();
    auto* plannerIcon = new QLabel(plannerPanel);
    plannerIcon->setPixmap(lineIcon(QStringLiteral("calendar")).pixmap(18, 18));
    auto* plannerTitle = new QLabel(QStringLiteral("时期规划"), plannerPanel);
    plannerTitle->setObjectName(QStringLiteral("cardTitle"));
    plannerHeader->addWidget(plannerIcon);
    plannerHeader->addWidget(plannerTitle);
    plannerHeader->addStretch(1);
    auto* addSegmentButton = new QPushButton(QStringLiteral("+ 添加规划时期"), plannerPanel);
    addSegmentButton->setIcon(lineIcon(QStringLiteral("add")));
    plannerHeader->addWidget(addSegmentButton);
    plannerRoot->addLayout(plannerHeader);
    auto* plannerScroll = new QScrollArea(plannerPanel);
    plannerScroll->setWidgetResizable(true);
    plannerScroll->setFrameShape(QFrame::NoFrame);
    plannerScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_plannerColumns = new QWidget(plannerScroll);
    m_plannerLayout = new QHBoxLayout(m_plannerColumns);
    m_plannerLayout->setContentsMargins(0, 0, 0, 0);
    m_plannerLayout->setSpacing(12);
    plannerScroll->setWidget(m_plannerColumns);
    plannerRoot->addWidget(plannerScroll, 1);
    root->addWidget(plannerPanel, 1);
    connect(addSegmentButton, &QPushButton::clicked, this, [this] {
        if (!m_ctx || !m_ctx->timeSettings) return;
        auto periods = m_ctx->timeSettings->planningPeriods();
        PlanningPeriod suggested;
        suggested.startDate = periods.isEmpty() ? QDate::currentDate() : periods.last().endDate.addDays(1);
        suggested.endDate = suggested.startDate.addDays(6);
        PlannerPeriodDialog dialog(suggested, this);
        if (dialog.exec() != QDialog::Accepted) return;
        periods.append(dialog.period());
        std::sort(periods.begin(), periods.end(), [](const PlanningPeriod& a, const PlanningPeriod& b) { return a.startDate < b.startDate; });
        savePlanningPeriods(periods);
    });

    connect(addButton, &QPushButton::clicked, this, &DashboardWidget::onAdd);
    connect(editButton, &QPushButton::clicked, this, &DashboardWidget::onEdit);
    connect(deleteButton, &QPushButton::clicked, this, &DashboardWidget::onDelete);
    connect(completeButton, &QPushButton::clicked, this, &DashboardWidget::onMarkCompleted);
    connect(restoreButton, &QPushButton::clicked, this, &DashboardWidget::onRestore);
    connect(m_ddlTable, &QTableWidget::doubleClicked, this, [this]() { onEdit(); });
}

QString DashboardWidget::selectedId(const QTableWidget* table) const
{
    const int row = table->currentRow();
    if (row < 0 || !table->item(row, 0))
        return QString();
    return table->item(row, 0)->data(Qt::UserRole).toString();
}

QString DashboardWidget::linkedTaskText(const Deadline& deadline) const
{
    QStringList names;
    if (m_ctx && m_ctx->taskManager) {
        for (const QString& id : deadline.taskIds()) {
            const Task t = m_ctx->taskManager->findById(id);
            if (!t.id().isEmpty())
                names.append(t.name());
        }
    }
    if (names.isEmpty())
        return QStringLiteral("独立 DDL");
    return names.join(QStringLiteral("、"));
}

void DashboardWidget::refresh()
{
    refreshDdlTable();
    refreshCompletedTable();
    refreshPlanner();
}

void DashboardWidget::refreshDdlTable()
{
    const QList<Deadline> list = (m_ctx && m_ctx->deadlineManager)
                                     ? m_ctx->deadlineManager->activeDeadlines()
                                     : QList<Deadline>();
    m_ddlTable->setRowCount(list.size());
    int counts[5] = { 0, 0, 0, 0, 0 };
    for (int i = 0; i < list.size(); ++i) {
        const Deadline& d = list.at(i);
        const DeadlineUrgency u = d.urgency();
        counts[static_cast<int>(u)]++;
        const DdlColorPair tierColor = ddlColorForRemaining(d.secondsRemaining());
        fillRow(m_ddlTable, i,
                { d.title(),
                  d.due().toString(QStringLiteral("MM月dd日 HH:mm")),
                  d.remainingText(), d.statusText(), linkedTaskText(d) },
                tierColor.background, d.id());
        for (int column = 0; column < 4; ++column)
            m_ddlTable->item(i, column)->setForeground(tierColor.foreground);
    }
    m_ddlStat->setText(QStringLiteral("未完成 %1 项  |  已逾期 %2  |  24 小时内 %3  |  3 天内 %4")
                           .arg(list.size())
                           .arg(counts[static_cast<int>(DeadlineUrgency::Overdue)])
                           .arg(counts[static_cast<int>(DeadlineUrgency::Within24Hours)])
                           .arg(counts[static_cast<int>(DeadlineUrgency::Within3Days)]));
}

void DashboardWidget::refreshCompletedTable()
{
    const QList<Deadline> list = (m_ctx && m_ctx->deadlineManager)
                                     ? m_ctx->deadlineManager->completedDeadlines()
                                     : QList<Deadline>();
    m_completedTable->setRowCount(list.size());
    m_completedToggle->setText(QStringLiteral("已完成事项（%1）").arg(list.size()));
    for (int i = 0; i < list.size(); ++i) {
        const Deadline& d = list.at(i);
        fillRow(m_completedTable, i,
                { d.title(),
                  d.completedAt().isValid()
                      ? d.completedAt().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                      : QStringLiteral("—"),
                  d.due().toString(QStringLiteral("MM月dd日 HH:mm")),
                  linkedTaskText(d) },
                urgencyBackground(DeadlineUrgency::Completed), d.id());
        m_completedTable->item(i, 0)->setForeground(urgencyColor(DeadlineUrgency::Completed));
    }
}

void DashboardWidget::refreshPlanner()
{
    if (!m_plannerLayout || !m_ctx || !m_ctx->timeSettings)
        return;
    while (QLayoutItem* item = m_plannerLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    const QDate today = QDate::currentDate();
    const auto periods = m_ctx->timeSettings->planningPeriods();
    if (periods.isEmpty()) {
        auto* empty = new QLabel(QStringLiteral("还没有规划时期，添加一个日期范围开始规划。"), m_plannerColumns);
        empty->setObjectName(QStringLiteral("hint"));
        m_plannerLayout->addWidget(empty);
        m_plannerLayout->addStretch(1);
        return;
    }
    for (int index = 0; index < periods.size(); ++index) {
        const PlanningPeriod period = periods.at(index);
        auto* card = new QFrame(m_plannerColumns);
        card->setMinimumWidth(250);
        card->setMaximumWidth(360);
        card->setStyleSheet(QStringLiteral("QFrame { background:#f1f6f5; border:0; border-radius:10px; }"));
        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(12, 12, 12, 12);
        cardLayout->setSpacing(8);
        auto* header = new QHBoxLayout();
        QString periodTitle;
        if (period.startDate <= today && today <= period.endDate)
            periodTitle = QStringLiteral("现在–%1").arg(period.endDate.toString(QStringLiteral("M.dd")));
        else
            periodTitle = QStringLiteral("%1–%2").arg(period.startDate.toString(QStringLiteral("M.dd")), period.endDate.toString(QStringLiteral("M.dd")));
        auto* label = new QLabel(periodTitle, card);
        label->setObjectName(QStringLiteral("cardTitle"));
        header->addWidget(label);
        header->addStretch(1);
        auto* edit = new QToolButton(card); edit->setIcon(lineIcon(QStringLiteral("edit"))); edit->setToolTip(QStringLiteral("编辑时间段"));
        auto* remove = new QToolButton(card); remove->setIcon(lineIcon(QStringLiteral("delete"))); remove->setToolTip(QStringLiteral("删除时间段"));
        header->addWidget(edit); header->addWidget(remove);
        cardLayout->addLayout(header);
        auto* range = new QLabel(QStringLiteral("%1 至 %2").arg(period.startDate.toString(QStringLiteral("yyyy-MM-dd")), period.endDate.toString(QStringLiteral("yyyy-MM-dd"))), card);
        range->setObjectName(QStringLiteral("hint"));
        cardLayout->addWidget(range);
        if (period.plans.isEmpty()) {
            auto* empty = new QLabel(QStringLiteral("添加你为这段时期设定的学习方向或生活重点"), card);
            empty->setObjectName(QStringLiteral("hint"));
            empty->setWordWrap(true);
            cardLayout->addWidget(empty);
        }
        for (int planIndex = 0; planIndex < period.plans.size(); ++planIndex) {
            auto* planCard = new QFrame(card);
            planCard->setStyleSheet(QStringLiteral("QFrame { background:#ffffff; border:0; border-radius:7px; }"));
            auto* planLayout = new QHBoxLayout(planCard);
            planLayout->setContentsMargins(9, 7, 7, 7);
            auto* planLabel = new QLabel(period.plans.at(planIndex), planCard);
            planLabel->setWordWrap(true);
            auto* removePlan = new QToolButton(planCard);
            removePlan->setIcon(lineIcon(QStringLiteral("delete")));
            removePlan->setToolTip(QStringLiteral("删除这条规划内容"));
            planLayout->addWidget(planLabel, 1);
            planLayout->addWidget(removePlan);
            cardLayout->addWidget(planCard);
            connect(removePlan, &QToolButton::clicked, this, [this, index, planIndex] { removePlanFromPeriod(index, planIndex); });
        }
        auto* addPlan = new QPushButton(QStringLiteral("+ 添加规划内容"), card);
        addPlan->setObjectName(QStringLiteral("primaryButton"));
        cardLayout->addWidget(addPlan);
        cardLayout->addStretch(1);
        connect(edit, &QToolButton::clicked, this, [this, index] { editPlanningPeriod(index); });
        connect(remove, &QToolButton::clicked, this, [this, index] { deletePlanningPeriod(index); });
        connect(addPlan, &QPushButton::clicked, this, [this, index] { addPlanToPeriod(index); });
        m_plannerLayout->addWidget(card, 1, Qt::AlignTop);
    }
    m_plannerLayout->addStretch(1);
}

void DashboardWidget::savePlanningPeriods(const QList<PlanningPeriod>& periods)
{
    if (!m_ctx || !m_ctx->timeSettings || !m_ctx->dataService) return;
    TimeSettings updated = *m_ctx->timeSettings;
    updated.setPlanningPeriods(periods);
    if (!updated.isValid()) {
        QMessageBox::warning(this, QStringLiteral("无法保存规划时期"), QStringLiteral("日期范围不能倒置或彼此重叠。"));
        return;
    }
    *m_ctx->timeSettings = updated;
    m_ctx->dataService->saveObject(QStringLiteral("settings.json"), updated.toJson());
    refreshPlanner();
}

void DashboardWidget::editPlanningPeriod(int index)
{
    if (!m_ctx || !m_ctx->timeSettings || index < 0 || index >= m_ctx->timeSettings->planningPeriods().size()) return;
    const auto current = m_ctx->timeSettings->planningPeriods();
    PlannerPeriodDialog dialog(current.at(index), this);
    if (dialog.exec() != QDialog::Accepted) return;
    auto updated = current;
    PlanningPeriod candidate = dialog.period();
    candidate.plans = current.at(index).plans;
    for (int i = 0; i < current.size(); ++i) {
        if (i != index && candidate.startDate <= current.at(i).endDate && current.at(i).startDate <= candidate.endDate) {
            QMessageBox::warning(this, QStringLiteral("时期重叠"), QStringLiteral("请设置不重叠的日期范围。")); return;
        }
    }
    updated[index] = candidate;
    std::sort(updated.begin(), updated.end(), [](const PlanningPeriod& a, const PlanningPeriod& b) { return a.startDate < b.startDate; });
    savePlanningPeriods(updated);
}

void DashboardWidget::deletePlanningPeriod(int index)
{
    if (!m_ctx || !m_ctx->timeSettings) return;
    auto periods = m_ctx->timeSettings->planningPeriods();
    if (index < 0 || index >= periods.size()) return;
    if (QMessageBox::question(this, QStringLiteral("删除规划时期"), QStringLiteral("删除此时期分组？任务本身不会删除。"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    periods.removeAt(index);
    savePlanningPeriods(periods);
}

void DashboardWidget::addPlanToPeriod(int periodIndex)
{
    if (!m_ctx || !m_ctx->timeSettings) return;
    auto periods = m_ctx->timeSettings->planningPeriods();
    if (periodIndex < 0 || periodIndex >= periods.size()) return;
    bool accepted = false;
    const QString plan = QInputDialog::getMultiLineText(
        this, QStringLiteral("添加规划内容"),
        QStringLiteral("输入这段时期的学习大方向或阶段重点："), QString(), &accepted).trimmed();
    if (!accepted) return;
    if (plan.isEmpty()) return;
    periods[periodIndex].plans.append(plan);
    savePlanningPeriods(periods);
}

void DashboardWidget::removePlanFromPeriod(int periodIndex, int planIndex)
{
    if (!m_ctx || !m_ctx->timeSettings) return;
    auto periods = m_ctx->timeSettings->planningPeriods();
    if (periodIndex < 0 || periodIndex >= periods.size()
        || planIndex < 0 || planIndex >= periods[periodIndex].plans.size()) return;
    periods[periodIndex].plans.removeAt(planIndex);
    savePlanningPeriods(periods);
}

void DashboardWidget::onAdd()
{
    if (!m_ctx || !m_ctx->deadlineManager)
        return;
    DeadlineEditDialog dialog(m_ctx, Deadline(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!m_ctx->deadlineManager->add(dialog.deadline())) {
        QMessageBox::warning(this, QStringLiteral("无法添加 DDL"),
                             QStringLiteral("请检查事项名称、截止时间，以及所选任务是否已被其它 DDL 关联。"));
        return;
    }
    refresh();
}

void DashboardWidget::onEdit()
{
    const QString id = selectedId(m_ddlTable);
    if (id.isEmpty() || !m_ctx || !m_ctx->deadlineManager)
        return;
    DeadlineEditDialog dialog(m_ctx, m_ctx->deadlineManager->findById(id), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (dialog.deleteRequested()) {
        onDelete();
        return;
    }
    if (!m_ctx->deadlineManager->update(dialog.deadline())) {
        QMessageBox::warning(this, QStringLiteral("无法保存 DDL"),
                             QStringLiteral("数据不合法，或所选任务已关联其它 DDL。"));
        return;
    }
    refresh();
}

void DashboardWidget::onDelete()
{
    const QString id = selectedId(m_ddlTable);
    if (id.isEmpty() || !m_ctx || !m_ctx->deadlineManager)
        return;
    const Deadline d = m_ctx->deadlineManager->findById(id);
    const auto answer = QMessageBox::question(this, QStringLiteral("删除 DDL"),
        QStringLiteral("确定删除「%1」吗？关联任务不会删除，仅解除关联。").arg(d.title()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;
    m_ctx->deadlineManager->remove(id);
    refresh();
}

void DashboardWidget::onMarkCompleted()
{
    const QString id = selectedId(m_ddlTable);
    if (id.isEmpty() || !m_ctx || !m_ctx->deadlineManager)
        return;
    m_ctx->deadlineManager->markCompleted(id, true);
    refresh();
}

void DashboardWidget::onRestore()
{
    const QString id = selectedId(m_completedTable);
    if (id.isEmpty() || !m_ctx || !m_ctx->deadlineManager)
        return;
    m_ctx->deadlineManager->markCompleted(id, false);
    refresh();
}
