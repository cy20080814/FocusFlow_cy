#include "ui/SettingsWidget.h"

#include <QCheckBox>
#include <QColor>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "managers/CourseManager.h"
#include "managers/DeadlineManager.h"
#include "managers/RoutineTaskManager.h"
#include "managers/ScheduleManager.h"
#include "managers/StudyRecordManager.h"
#include "managers/TaskManager.h"
#include "models/TimeSettings.h"
#include "services/AppContext.h"
#include "services/BackupService.h"
#include "services/DataService.h"

namespace {

QString sizeText(qint64 bytes)
{
    if (bytes <= 0)
        return QStringLiteral("—");
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
}

QFrame* makeCard(const QString& heading, QWidget* parent)
{
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("settingsCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(16, 10, 16, 12);
    lay->setSpacing(8);
    auto* title = new QLabel(heading, card);
    title->setObjectName(QStringLiteral("cardTitle"));
    lay->addWidget(title);
    return card;
}

} // namespace

SettingsWidget::SettingsWidget(AppContext* ctx, QWidget* parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    buildUi();
    refresh();
}

void SettingsWidget::buildUi()
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("settingsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    // QScrollArea 的 viewport 与内容页是两个独立控件；全局透明 QWidget
    // 在 Windows 深色模式下会露出系统黑底，因此两层都明确指定浅色背景。
    scroll->viewport()->setAutoFillBackground(true);
    scroll->viewport()->setStyleSheet(QStringLiteral("background-color: #f3f6f7;"));
    auto* content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("settingsContent"));
    content->setAutoFillBackground(true);
    content->setStyleSheet(QStringLiteral("background-color: #f3f6f7;"));
    auto* root = new QVBoxLayout(content);
    root->setContentsMargins(24, 20, 24, 24);
    root->setSpacing(12);

    auto* titleRow = new QHBoxLayout();
    auto* title = new QLabel(QStringLiteral("设置 Settings · 本地数据管理"), content);
    title->setObjectName(QStringLiteral("pageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    auto* validateBtn = new QPushButton(QStringLiteral("校验数据"), content);
    validateBtn->setObjectName(QStringLiteral("validateDataButton"));
    auto* refreshBtn = new QPushButton(QStringLiteral("刷新"), content);
    refreshBtn->setObjectName(QStringLiteral("refreshDataButton"));
    titleRow->addWidget(validateBtn);
    titleRow->addWidget(refreshBtn);
    root->addLayout(titleRow);

    auto* intro = new QLabel(
        QStringLiteral("所有数据保存在本地 JSON 文件，无需注册、登录、联网或云端数据库；关闭软件后数据不会丢失。"),
        content);
    intro->setObjectName(QStringLiteral("hint"));
    intro->setWordWrap(true);
    root->addWidget(intro);

    // ---------------- 软件偏好
    auto* prefCard = makeCard(QStringLiteral("软件偏好（settings.json）"), content);
    auto* prefLay = prefCard->layout();
    auto* prefRow = new QHBoxLayout();
    m_autoBackupCheck = new QCheckBox(QStringLiteral("启动时定期自动备份"), prefCard);
    m_autoBackupCheck->setObjectName(QStringLiteral("autoBackupCheck"));
    auto* intervalLabel = new QLabel(QStringLiteral("备份间隔（小时）"), prefCard);
    m_intervalSpin = new QSpinBox(prefCard);
    m_intervalSpin->setObjectName(QStringLiteral("backupIntervalSpin"));
    m_intervalSpin->setRange(1, 720);
    m_intervalSpin->setValue(24);
    auto* keepLabel = new QLabel(QStringLiteral("保留备份份数"), prefCard);
    m_keepSpin = new QSpinBox(prefCard);
    m_keepSpin->setObjectName(QStringLiteral("keepBackupsSpin"));
    m_keepSpin->setRange(1, 100);
    m_keepSpin->setValue(7);
    auto* savePrefBtn = new QPushButton(QStringLiteral("保存偏好"), prefCard);
    savePrefBtn->setObjectName(QStringLiteral("savePreferencesButton"));
    prefRow->addWidget(m_autoBackupCheck);
    prefRow->addWidget(intervalLabel);
    prefRow->addWidget(m_intervalSpin);
    prefRow->addWidget(keepLabel);
    prefRow->addWidget(m_keepSpin);
    prefRow->addWidget(savePrefBtn);
    prefRow->addStretch(1);
    prefLay->addItem(prefRow);
    auto* prefHint = new QLabel(
        QStringLiteral("每日时间框架（起始/结束时间、时间段、休息段）在「时间管理 → 时间框架」页设置。"),
        prefCard);
    prefHint->setObjectName(QStringLiteral("hint"));
    prefLay->addWidget(prefHint);
    root->addWidget(prefCard);

    // ---------------- 数据文件状态表
    auto* fileCard = makeCard(QStringLiteral("本地数据文件与校验状态"), content);
    m_fileTable = new QTableWidget(fileCard);
    m_fileTable->setObjectName(QStringLiteral("dataFileTable"));
    m_fileTable->setColumnCount(6);
    m_fileTable->setHorizontalHeaderLabels({ QStringLiteral("数据文件"), QStringLiteral("保存内容"),
                                             QStringLiteral("状态"), QStringLiteral("记录数"),
                                             QStringLiteral("大小"), QStringLiteral("修改时间") });
    m_fileTable->setEditTriggers(QTableWidget::NoEditTriggers);
    m_fileTable->setSelectionBehavior(QTableWidget::SelectRows);
    m_fileTable->verticalHeader()->setVisible(false);
    m_fileTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_fileTable->setMinimumHeight(270);   // 7 个数据文件一屏可见，避免纵向滚动条挤占列宽
    fileCard->layout()->addWidget(m_fileTable);
    root->addWidget(fileCard);

    // ---------------- 数据操作按钮
    auto* opRow = new QHBoxLayout();
    auto* backupBtn = new QPushButton(QStringLiteral("立即备份"), content);
    backupBtn->setObjectName(QStringLiteral("createBackupButton"));
    m_restoreButton = new QPushButton(QStringLiteral("恢复选中备份"), content);
    m_restoreButton->setObjectName(QStringLiteral("restoreBackupButton"));
    auto* exportBtn = new QPushButton(QStringLiteral("导出到指定位置"), content);
    exportBtn->setObjectName(QStringLiteral("exportDataButton"));
    opRow->addWidget(backupBtn);
    opRow->addWidget(m_restoreButton);
    opRow->addWidget(exportBtn);
    opRow->addStretch(1);
    m_statusLabel = new QLabel(content);
    m_statusLabel->setObjectName(QStringLiteral("settingsStatusLabel"));
    m_statusLabel->setWordWrap(true);
    opRow->addWidget(m_statusLabel, 1);
    root->addLayout(opRow);

    // ---------------- 备份列表
    auto* backupCard = makeCard(QStringLiteral("本地备份（数据目录 /backups/）"), content);
    m_backupTable = new QTableWidget(backupCard);
    m_backupTable->setObjectName(QStringLiteral("backupTable"));
    m_backupTable->setColumnCount(5);
    m_backupTable->setHorizontalHeaderLabels({ QStringLiteral("备份时间"), QStringLiteral("类型"),
                                               QStringLiteral("文件数"), QStringLiteral("大小"),
                                               QStringLiteral("备份标识") });
    m_backupTable->setEditTriggers(QTableWidget::NoEditTriggers);
    m_backupTable->setSelectionBehavior(QTableWidget::SelectRows);
    m_backupTable->setSelectionMode(QTableWidget::SingleSelection);
    m_backupTable->verticalHeader()->setVisible(false);
    m_backupTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_backupTable->setMinimumHeight(160);
    backupCard->layout()->addWidget(m_backupTable);
    root->addWidget(backupCard);

    m_summaryLabel = new QLabel(content);
    m_summaryLabel->setObjectName(QStringLiteral("settingsSummaryLabel"));
    m_summaryLabel->setWordWrap(true);
    root->addWidget(m_summaryLabel);

    auto* note = new QLabel(
        QStringLiteral("数据校验会在启动时自动执行；发现文件损坏时会提示，可在此从本地备份恢复。"),
        content);
    note->setObjectName(QStringLiteral("hint"));
    note->setWordWrap(true);
    root->addWidget(note);

    scroll->setWidget(content);
    outer->addWidget(scroll);

    connect(validateBtn, &QPushButton::clicked, this, [this] { validateData(); });
    connect(refreshBtn, &QPushButton::clicked, this, [this] { refresh(); });
    connect(savePrefBtn, &QPushButton::clicked, this, [this] { savePreferences(); });
    connect(backupBtn, &QPushButton::clicked, this, [this] { createBackup(); });
    connect(m_restoreButton, &QPushButton::clicked, this, [this] { restoreSelected(); });
    connect(exportBtn, &QPushButton::clicked, this, [this] { exportData(); });
}

int SettingsWidget::dataFileRowCount() const
{
    return m_fileTable ? m_fileTable->rowCount() : 0;
}

int SettingsWidget::backupRowCount() const
{
    return m_backupTable ? m_backupTable->rowCount() : 0;
}

void SettingsWidget::setStatus(const QString& text, bool ok)
{
    if (!m_statusLabel)
        return;
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(ok ? QStringLiteral("color:#059669;")
                                    : QStringLiteral("color:#b91c1c;"));
}

void SettingsWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void SettingsWidget::refresh()
{
    loadPreferences();
    refreshFiles();
    refreshBackups();
    refreshSummary();
}

void SettingsWidget::loadPreferences()
{
    const AppPreferences p = (m_ctx && m_ctx->backupService)
                                 ? m_ctx->backupService->preferences() : AppPreferences();
    m_autoBackupCheck->setChecked(p.autoBackup);
    m_intervalSpin->setValue(p.backupIntervalHours);
    m_keepSpin->setValue(p.keepBackups);
}

void SettingsWidget::refreshFiles()
{
    const QList<DataFileInfo> files = (m_ctx && m_ctx->dataService)
                                         ? m_ctx->dataService->inspectFiles()
                                         : QList<DataFileInfo>();
    m_fileTable->setRowCount(files.size());
    for (int i = 0; i < files.size(); ++i) {
        const DataFileInfo& f = files.at(i);
        QString status;
        if (!f.exists)
            status = QStringLiteral("尚未创建");
        else if (!f.valid)
            status = QStringLiteral("损坏：%1").arg(f.error);
        else
            status = QStringLiteral("正常");
        const QStringList cells = {
            f.fileName, f.description, status,
            f.itemCount > 0 ? QString::number(f.itemCount) : QStringLiteral("—"),
            sizeText(f.bytes),
            f.modified.isValid() ? f.modified.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                 : QStringLiteral("—")
        };
        for (int c = 0; c < cells.size(); ++c) {
            auto* item = new QTableWidgetItem(cells.at(c));
            if (c == 2) {
                if (f.exists && !f.valid)
                    item->setForeground(QColor(0xb9, 0x1c, 0x1c));
                else if (f.valid && f.exists)
                    item->setForeground(QColor(0x05, 0x96, 0x69));
            }
            m_fileTable->setItem(i, c, item);
        }
    }
    m_fileTable->resizeColumnsToContents();
    m_fileTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

void SettingsWidget::refreshBackups()
{
    const QList<BackupEntry> list = (m_ctx && m_ctx->backupService)
                                       ? m_ctx->backupService->backups()
                                       : QList<BackupEntry>();
    m_backupTable->setRowCount(list.size());
    for (int i = 0; i < list.size(); ++i) {
        const BackupEntry& b = list.at(i);
        const QStringList cells = {
            b.createdAt.isValid() ? b.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
                                  : QStringLiteral("—"),
            b.reason,
            QString::number(b.fileCount),
            sizeText(b.bytes),
            b.id
        };
        for (int c = 0; c < cells.size(); ++c) {
            auto* item = new QTableWidgetItem(cells.at(c));
            if (c == 4)
                item->setData(Qt::UserRole, b.id);
            m_backupTable->setItem(i, c, item);
        }
    }
    m_backupTable->resizeColumnsToContents();
    m_backupTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    if (m_restoreButton)
        m_restoreButton->setEnabled(!list.isEmpty());
}

void SettingsWidget::refreshSummary()
{
    int normal = 0, broken = 0, missing = 0;
    for (int row = 0; row < m_fileTable->rowCount(); ++row) {
        const QString status = m_fileTable->item(row, 2)->text();
        if (status.startsWith(QStringLiteral("损坏"))) ++broken;
        else if (status == QStringLiteral("尚未创建")) ++missing;
        else ++normal;
    }
    const QString dir = (m_ctx && m_ctx->dataService)
                            ? m_ctx->dataService->dataDir() : QString();
    m_summaryLabel->setText(
        QStringLiteral("共 %1 个数据文件：%2 个正常、%3 个待创建、%4 个异常；本地备份 %5 份。数据目录：%6")
            .arg(m_fileTable->rowCount())
            .arg(normal).arg(missing).arg(broken)
            .arg(m_backupTable->rowCount())
            .arg(dir));
}

void SettingsWidget::savePreferences()
{
    if (!m_ctx || !m_ctx->backupService)
        return;
    AppPreferences p;
    p.autoBackup = m_autoBackupCheck->isChecked();
    p.backupIntervalHours = m_intervalSpin->value();
    p.keepBackups = m_keepSpin->value();
    if (!p.isValid()) {
        setStatus(QStringLiteral("偏好取值不合法"), false);
        return;
    }
    m_ctx->backupService->setPreferences(p);
    if (m_ctx->timeSettings)
        m_ctx->timeSettings->setPreferences(p);
    setStatus(QStringLiteral("软件偏好已保存"));
    refreshSummary();
}

void SettingsWidget::createBackup()
{
    if (!m_ctx || !m_ctx->backupService) {
        setStatus(QStringLiteral("备份服务未就绪"), false);
        return;
    }
    QString err, id;
    if (!m_ctx->backupService->createBackup(QStringLiteral("手动备份"), &err, &id)) {
        setStatus(QStringLiteral("备份失败：%1").arg(err), false);
        return;
    }
    setStatus(QStringLiteral("已创建备份 %1").arg(id));
    refreshBackups();
    refreshSummary();
}

QString SettingsWidget::selectedBackupId() const
{
    const int row = m_backupTable->currentRow();
    if (row < 0 || row >= m_backupTable->rowCount())
        return QString();
    return m_backupTable->item(row, 4)->data(Qt::UserRole).toString();
}

void SettingsWidget::reloadManagers()
{
    if (!m_ctx)
        return;
    if (m_ctx->courseManager)        m_ctx->courseManager->load();
    if (m_ctx->routineTaskManager)   m_ctx->routineTaskManager->load();
    if (m_ctx->taskManager)          m_ctx->taskManager->load();
    if (m_ctx->deadlineManager)      m_ctx->deadlineManager->load();
    if (m_ctx->scheduleManager)      m_ctx->scheduleManager->load();
    if (m_ctx->studyRecordManager)   m_ctx->studyRecordManager->load();
    if (m_ctx->timeSettings && m_ctx->dataService) {
        *m_ctx->timeSettings = TimeSettings::fromJson(
            m_ctx->dataService->loadObject(QStringLiteral("settings.json")));
    }
}

void SettingsWidget::restoreSelected()
{
    if (!m_ctx || !m_ctx->backupService)
        return;
    const QString id = selectedBackupId();
    if (id.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("未选中备份"),
                                 QStringLiteral("请先在备份列表中选中一行。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("恢复数据"),
                              QStringLiteral("确定用备份 %1 覆盖当前数据吗？\n恢复前会自动为当前数据创建一次安全备份。").arg(id),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    QString err;
    if (!m_ctx->backupService->restoreBackup(id, &err)) {
        setStatus(QStringLiteral("恢复失败：%1").arg(err), false);
        return;
    }
    reloadManagers();
    refresh();
    setStatus(QStringLiteral("已从备份 %1 恢复数据").arg(id));
}

void SettingsWidget::exportData()
{
    if (!m_ctx || !m_ctx->backupService)
        return;
    QFileDialog dialog(this, QStringLiteral("选择导出位置"),
                       m_ctx->dataService ? m_ctx->dataService->dataDir() : QString());
    dialog.setOption(QFileDialog::DontUseNativeDialog, true);
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly, true);
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return;
    const QString dir = dialog.selectedFiles().first();
    QString err, path;
    if (!m_ctx->backupService->exportTo(dir, &err, &path)) {
        setStatus(QStringLiteral("导出失败：%1").arg(err), false);
        return;
    }
    setStatus(QStringLiteral("已导出到 %1").arg(path));
    refreshSummary();
}

void SettingsWidget::validateData()
{
    refreshFiles();
    refreshSummary();
    int broken = 0;
    QStringList names;
    for (int row = 0; row < m_fileTable->rowCount(); ++row) {
        if (m_fileTable->item(row, 2)->text().startsWith(QStringLiteral("损坏"))) {
            ++broken;
            names.append(m_fileTable->item(row, 0)->text());
        }
    }
    if (broken == 0) {
        setStatus(QStringLiteral("数据校验通过，未发现损坏文件"));
        return;
    }
    setStatus(QStringLiteral("发现 %1 个损坏文件").arg(broken), false);
    QMessageBox::warning(this, QStringLiteral("本地数据文件异常"),
                         QStringLiteral("以下数据文件无法正常读取：\n%1\n\n建议到「本地备份」选择一份备份恢复，或手动修复 JSON 文件。")
                             .arg(names.join(QStringLiteral("\n"))));
}
