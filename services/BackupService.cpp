#include "services/BackupService.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include "services/DataService.h"

BackupService::BackupService(DataService* dataService)
    : m_dataService(dataService)
{
}

bool BackupService::fail(QString* error, const QString& text)
{
    if (error)
        *error = text;
    return false;
}

QString BackupService::backupRoot() const
{
    if (!m_dataService)
        return QString();
    return m_dataService->dataDir() + QStringLiteral("/backups");
}

bool BackupService::copyDataFilesTo(const QString& destDir, int* copied, qint64* bytes,
                                   QString* error, QStringList* names)
{
    int count = 0;
    qint64 total = 0;
    if (!QDir().mkpath(destDir))
        return fail(error, QStringLiteral("无法创建目标目录：%1").arg(destDir));
    for (const QString& name : DataService::dataFileNames()) {
        if (!m_dataService)
            break;
        const QString src = m_dataService->dataDir() + QLatin1Char('/') + name;
        if (!QFile::exists(src))
            continue;
        const QString dst = destDir + QLatin1Char('/') + name;
        if (QFile::exists(dst))
            QFile::remove(dst);
        if (!QFile::copy(src, dst))
            return fail(error, QStringLiteral("复制 %1 失败").arg(name));
        ++count;
        total += QFileInfo(dst).size();
        if (names)
            names->append(name);
    }
    if (copied)
        *copied = count;
    if (bytes)
        *bytes = total;
    return true;
}

QList<BackupEntry> BackupService::backups() const
{
    QList<BackupEntry> result;
    const QString root = backupRoot();
    if (root.isEmpty())
        return result;
    const QDir dir(root);
    if (!dir.exists())
        return result;

    for (const QString& id : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString path = dir.filePath(id);
        BackupEntry e;
        e.id = id;
        e.path = path;
        e.reason = QStringLiteral("未知");
        e.createdAt = QDateTime::fromString(id.left(15), QStringLiteral("yyyyMMdd-HHmmss"));

        const QString manifestPath = path + QStringLiteral("/manifest.json");
        QFile mf(manifestPath);
        if (mf.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(mf.readAll());
            mf.close();
            if (doc.isObject()) {
                const QJsonObject obj = doc.object();
                e.reason = obj.value(QStringLiteral("reason")).toString(e.reason);
                const QDateTime t = QDateTime::fromString(
                    obj.value(QStringLiteral("created_at")).toString(), Qt::ISODate);
                if (t.isValid())
                    e.createdAt = t;
                const QJsonArray files = obj.value(QStringLiteral("files")).toArray();
                for (const QJsonValue& v : files) {
                    if (!v.isObject())
                        continue;
                    ++e.fileCount;
                    e.bytes += v.toObject().value(QStringLiteral("bytes")).toInt();
                }
            }
        }
        if (e.fileCount == 0) {
            // 兼容没有 manifest 的手工备份目录
            for (const QString& name : DataService::dataFileNames()) {
                const QFileInfo fi(path + QLatin1Char('/') + name);
                if (fi.exists()) {
                    ++e.fileCount;
                    e.bytes += fi.size();
                }
            }
        }
        if (!e.createdAt.isValid())
            e.createdAt = QFileInfo(path).lastModified();
        result.append(e);
    }
    std::sort(result.begin(), result.end(),
              [](const BackupEntry& a, const BackupEntry& b) {
                  return a.createdAt == b.createdAt ? a.id > b.id : a.createdAt > b.createdAt;
              });
    return result;
}

BackupEntry BackupService::latestBackup() const
{
    const QList<BackupEntry> list = backups();
    return list.isEmpty() ? BackupEntry() : list.first();
}

bool BackupService::createBackup(const QString& reason, QString* error, QString* newId)
{
    return createBackupImpl(reason, error, newId, true);
}

bool BackupService::createBackupImpl(const QString& reason, QString* error, QString* newId,
                                    bool doPrune)
{
    if (!m_dataService)
        return fail(error, QStringLiteral("数据服务未就绪"));
    const QString root = backupRoot();
    if (!QDir().mkpath(root))
        return fail(error, QStringLiteral("无法创建备份目录：%1").arg(root));

    const QDateTime now = QDateTime::currentDateTime();
    QString id = now.toString(QStringLiteral("yyyyMMdd-HHmmss"));
    int suffix = 1;
    while (QDir(root + QLatin1Char('/') + id).exists())
        id = now.toString(QStringLiteral("yyyyMMdd-HHmmss"))
             + QStringLiteral("-%1").arg(suffix++);
    const QString dest = root + QLatin1Char('/') + id;

    int copied = 0;
    qint64 total = 0;
    QStringList names;
    if (!copyDataFilesTo(dest, &copied, &total, error, &names))
        return false;

    QJsonArray files;
    for (const QString& name : names) {
        const QFileInfo fi(dest + QLatin1Char('/') + name);
        files.append(QJsonObject{
            {QStringLiteral("name"), name},
            {QStringLiteral("bytes"), fi.size()}
        });
    }
    const QJsonObject manifest{
        {QStringLiteral("app"), QStringLiteral("FocusFlow")},
        {QStringLiteral("id"), id},
        {QStringLiteral("created_at"), now.toString(Qt::ISODate)},
        {QStringLiteral("reason"), reason},
        {QStringLiteral("file_count"), copied},
        {QStringLiteral("files"), files}
    };
    QFile mf(dest + QStringLiteral("/manifest.json"));
    if (!mf.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return fail(error, QStringLiteral("无法写入备份清单"));
    mf.write(QJsonDocument(manifest).toJson(QJsonDocument::Indented));
    mf.close();

    if (newId)
        *newId = id;
    if (doPrune)
        prune();             // 保留份数策略统一生效；清理失败不影响本次备份
    return true;
}

bool BackupService::maybeAutoBackup(QString* error, bool* performed)
{
    if (performed)
        *performed = false;
    const AppPreferences p = preferences();
    if (!p.autoBackup)
        return true;                        // 用户关闭了自动备份
    const BackupEntry latest = latestBackup();
    if (latest.createdAt.isValid()
        && latest.createdAt.addSecs(qint64(p.backupIntervalHours) * 3600)
               > QDateTime::currentDateTime())
        return true;                        // 未到备份间隔
    QString id;
    if (!createBackup(QStringLiteral("自动备份"), error, &id))
        return false;
    if (performed)
        *performed = true;
    return true;
}

bool BackupService::restoreBackup(const QString& id, QString* error)
{
    if (!m_dataService)
        return fail(error, QStringLiteral("数据服务未就绪"));
    if (id.isEmpty())
        return fail(error, QStringLiteral("未指定备份"));
    const QString src = backupRoot() + QLatin1Char('/') + id;
    if (!QDir(src).exists())
        return fail(error, QStringLiteral("备份不存在：%1").arg(id));

    // 恢复前先把当前状态保护起来，避免误操作造成不可逆丢失。
    // 此处不能用 createBackup（它内部的 prune 可能恰好删掉本次要恢复的旧备份），
    // 改为不清理地创建安全备份，随后以保护目标备份的方式执行清理。
    QString safetyId;
    if (!createBackupImpl(QStringLiteral("恢复前自动备份"), error, &safetyId, false))
        return false;
    prune(nullptr, id);

    int restored = 0;
    for (const QString& name : DataService::dataFileNames()) {
        const QString from = src + QLatin1Char('/') + name;
        if (!QFile::exists(from))
            continue;                        // 备份里没有的文件保留当前数据
        const QString to = m_dataService->dataDir() + QLatin1Char('/') + name;
        if (QFile::exists(to) && !QFile::remove(to))
            return fail(error, QStringLiteral("无法覆盖 %1").arg(name));
        if (!QFile::copy(from, to))
            return fail(error, QStringLiteral("恢复 %1 失败").arg(name));
        ++restored;
    }
    if (restored == 0)
        return fail(error, QStringLiteral("该备份中没有可恢复的数据文件"));
    return true;
}

bool BackupService::exportTo(const QString& targetDir, QString* error, QString* createdPath)
{
    if (!m_dataService)
        return fail(error, QStringLiteral("数据服务未就绪"));
    if (targetDir.trimmed().isEmpty())
        return fail(error, QStringLiteral("未选择导出位置"));
    if (!QDir().mkpath(targetDir))
        return fail(error, QStringLiteral("无法创建导出位置：%1").arg(targetDir));

    const QDateTime now = QDateTime::currentDateTime();
    QString name = QStringLiteral("FocusFlow导出_") + now.toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QString dest = QDir(targetDir).filePath(name);
    int suffix = 1;
    while (QDir(dest).exists())
        dest = QDir(targetDir).filePath(name + QStringLiteral("-%1").arg(suffix++));

    int copied = 0;
    qint64 total = 0;
    QStringList names;
    if (!copyDataFilesTo(dest, &copied, &total, error, &names))
        return false;

    QJsonArray files;
    for (const QString& f : names)
        files.append(f);
    const QJsonObject info{
        {QStringLiteral("app"), QStringLiteral("FocusFlow")},
        {QStringLiteral("exported_at"), now.toString(Qt::ISODate)},
        {QStringLiteral("file_count"), copied},
        {QStringLiteral("files"), files},
        {QStringLiteral("note"), QStringLiteral("本地数据导出，全部为 JSON 文件，可直接复制回数据目录使用")}
    };
    QFile f(dest + QStringLiteral("/导出说明.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(info).toJson(QJsonDocument::Indented));
        f.close();
    }
    if (createdPath)
        *createdPath = dest;
    return true;
}

bool BackupService::prune(QString* error, const QString& protectId)
{
    const AppPreferences p = preferences();
    const QList<BackupEntry> list = backups();
    bool ok = true;
    int kept = 0;
    for (const BackupEntry& e : list) {
        if (e.id == protectId)
            continue;                    // 正在恢复/指定保护的备份不参与清理
        if (kept < p.keepBackups) {
            ++kept;
            continue;
        }
        QDir dir(e.path);
        if (!dir.removeRecursively()) {
            ok = false;
            if (error)
                *error = QStringLiteral("无法清理旧备份：%1").arg(e.id);
        }
    }
    return ok;
}

AppPreferences BackupService::preferences() const
{
    if (!m_dataService)
        return AppPreferences();
    const QJsonObject settings = m_dataService->loadObject(QStringLiteral("settings.json"));
    return AppPreferences::fromJson(settings.value(QStringLiteral("preferences")).toObject());
}

void BackupService::setPreferences(const AppPreferences& p)
{
    if (!m_dataService)
        return;
    QJsonObject settings = m_dataService->loadObject(QStringLiteral("settings.json"));
    settings.insert(QStringLiteral("preferences"), p.toJson());
    m_dataService->saveObject(QStringLiteral("settings.json"), settings);
}
