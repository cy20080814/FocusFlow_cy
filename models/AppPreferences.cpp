#include "models/AppPreferences.h"

#include <QtGlobal>

bool AppPreferences::isValid() const
{
    return backupIntervalHours >= 1 && backupIntervalHours <= 720
        && keepBackups >= 1 && keepBackups <= 100;
}

QJsonObject AppPreferences::toJson() const
{
    return QJsonObject{
        {QStringLiteral("auto_backup"), autoBackup},
        {QStringLiteral("backup_interval_hours"), backupIntervalHours},
        {QStringLiteral("keep_backups"), keepBackups}
    };
}

AppPreferences AppPreferences::fromJson(const QJsonObject& obj)
{
    AppPreferences p;
    if (obj.contains(QStringLiteral("auto_backup")))
        p.autoBackup = obj.value(QStringLiteral("auto_backup")).toBool(true);
    if (obj.contains(QStringLiteral("backup_interval_hours")))
        p.backupIntervalHours = obj.value(QStringLiteral("backup_interval_hours")).toInt(24);
    if (obj.contains(QStringLiteral("keep_backups")))
        p.keepBackups = obj.value(QStringLiteral("keep_backups")).toInt(7);
    // 非法值归一到默认，避免损坏配置导致备份逻辑失效
    if (p.backupIntervalHours < 1 || p.backupIntervalHours > 720)
        p.backupIntervalHours = 24;
    if (p.keepBackups < 1 || p.keepBackups > 100)
        p.keepBackups = 7;
    return p;
}
