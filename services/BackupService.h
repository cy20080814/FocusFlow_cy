#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include "models/AppPreferences.h"

class DataService;

// 模块七 7.3：一次本地备份（<dataDir>/backups/<yyyyMMdd-HHmmss>/）
struct BackupEntry
{
    QString   id;                 // 目录名，同时作为备份标识
    QString   path;               // 备份目录绝对路径
    QDateTime createdAt;
    QString   reason;             // 自动备份 / 手动备份 / 恢复前自动备份
    int       fileCount = 0;
    qint64    bytes = 0;
};

// 核心服务层：本地备份、数据恢复与数据导出
// 只负责把 DataService 管理的 7 个 JSON 文件复制到本地目录/指定位置，
// 不解析业务数据、不修改 Manager 内存状态、不依赖云端。
class BackupService
{
public:
    explicit BackupService(DataService* dataService = nullptr);

    QString backupRoot() const;
    QList<BackupEntry> backups() const;      // 按备份时间倒序
    BackupEntry latestBackup() const;

    // 立即备份：复制 7 个数据文件并写 manifest.json，返回新备份 id（写入 newId）
    bool createBackup(const QString& reason, QString* error = nullptr,
                      QString* newId = nullptr);
    // 定期备份：按 preferences 判断是否需要，performed 表示是否真的产生备份
    bool maybeAutoBackup(QString* error = nullptr, bool* performed = nullptr);
    // 数据恢复：先把当前数据做安全备份，再用指定备份覆盖数据目录
    bool restoreBackup(const QString& id, QString* error = nullptr);
    // 数据导出：在指定位置创建 FocusFlow导出_<时间戳>/ 并复制全部数据文件
    bool exportTo(const QString& targetDir, QString* error = nullptr,
                  QString* createdPath = nullptr);
    // 按保留份数清理最旧备份；protectId 指定的备份永不删除（恢复流程需要）
    bool prune(QString* error = nullptr, const QString& protectId = QString());

    AppPreferences preferences() const;
    void setPreferences(const AppPreferences& p);

    DataService* dataService() const { return m_dataService; }

private:
    static bool fail(QString* error, const QString& text);
    bool createBackupImpl(const QString& reason, QString* error, QString* newId,
                          bool doPrune);
    bool copyDataFilesTo(const QString& destDir, int* copied, qint64* bytes,
                         QString* error, QStringList* names = nullptr);

    DataService* m_dataService = nullptr;
};
