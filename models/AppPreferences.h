#pragma once

#include <QJsonObject>

// 软件偏好（规划文档 7.2：settings.json 保存「用户时间设置和软件偏好」）
// 模块七：本地备份/恢复的策略配置，与时间框架同存于 settings.json 的 preferences 键。
struct AppPreferences
{
    bool autoBackup = true;             // 启动/定期自动备份
    int  backupIntervalHours = 24;      // 自动备份间隔（小时）
    int  keepBackups = 7;               // 本地备份保留份数

    bool isValid() const;
    QJsonObject toJson() const;
    static AppPreferences fromJson(const QJsonObject& obj);
};
