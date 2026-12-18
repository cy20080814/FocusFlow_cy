#pragma once

#include <QWidget>

struct AppContext;
class QCheckBox;
class QLabel;
class QPushButton;
class QShowEvent;
class QSpinBox;
class QTableWidget;
class QColor;

// 模块七：设置页 = 软件偏好 + 本地数据管理（规划文档 4.1「时间设置、数据管理」）
// 展示 7 个 JSON 文件的校验状态，提供立即备份、备份恢复、数据导出、数据校验与自动备份偏好。
class SettingsWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsWidget(AppContext* ctx, QWidget* parent = nullptr);

    void refresh();
    int dataFileRowCount() const;
    int backupRowCount() const;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void buildUi();
    void loadPreferences();
    void refreshFiles();
    void refreshBackups();
    void refreshSummary();
    void savePreferences();
    void createBackup();
    void restoreSelected();
    void exportData();
    void validateData();
    void reloadManagers();
    QString selectedBackupId() const;
    void setStatus(const QString& text, bool ok = true);

    AppContext* m_ctx = nullptr;

    QCheckBox*    m_autoBackupCheck = nullptr;
    QSpinBox*     m_intervalSpin = nullptr;
    QSpinBox*     m_keepSpin = nullptr;
    QTableWidget* m_fileTable = nullptr;
    QTableWidget* m_backupTable = nullptr;
    QLabel*       m_statusLabel = nullptr;
    QLabel*       m_summaryLabel = nullptr;
    QPushButton*  m_restoreButton = nullptr;
};
