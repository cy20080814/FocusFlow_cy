#include "services/DataService.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

DataService::DataService(QString dataDir)
    : m_dataDir(std::move(dataDir))
{
    ensureDataDir();
}

QString DataService::filePath(const QString &fileName) const
{
    return m_dataDir + QLatin1Char('/') + fileName;
}

bool DataService::ensureDataDir() const
{
    QDir dir(m_dataDir);
    if (dir.exists() || dir.mkpath(QStringLiteral(".")))
        return true;
    m_lastError = QStringLiteral("无法创建数据目录: %1").arg(m_dataDir);
    return false;
}

QJsonArray DataService::loadArray(const QString &fileName) const
{
    QFile file(filePath(fileName));
    if (!file.exists())
        return QJsonArray();                       // 首次启动，尚无数据文件
    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = QStringLiteral("无法读取: %1").arg(file.fileName());
        return QJsonArray();
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isArray()) {
        m_lastError = QStringLiteral("数据文件损坏: %1 (%2)").arg(file.fileName(), error.errorString());
        return QJsonArray();
    }
    return doc.array();
}

bool DataService::saveArray(const QString &fileName, const QJsonArray &array) const
{
    if (!ensureDataDir())
        return false;
    QFile file(filePath(fileName));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_lastError = QStringLiteral("无法写入: %1").arg(file.fileName());
        return false;
    }
    file.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
    return true;
}

QJsonObject DataService::loadObject(const QString &fileName) const
{
    QFile file(filePath(fileName));
    if (!file.exists())
        return QJsonObject();
    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = QStringLiteral("无法读取: %1").arg(file.fileName());
        return QJsonObject();
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        m_lastError = QStringLiteral("数据文件损坏: %1 (%2)").arg(file.fileName(), error.errorString());
        return QJsonObject();
    }
    return doc.object();
}

bool DataService::saveObject(const QString &fileName, const QJsonObject &object) const
{
    if (!ensureDataDir())
        return false;
    QFile file(filePath(fileName));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_lastError = QStringLiteral("无法写入: %1").arg(file.fileName());
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return true;
}

QStringList DataService::dataFileNames()
{
    return {
        QStringLiteral("courses.json"),
        QStringLiteral("routine_tasks.json"),
        QStringLiteral("tasks.json"),
        QStringLiteral("deadlines.json"),
        QStringLiteral("schedule.json"),
        QStringLiteral("study_records.json"),
        QStringLiteral("settings.json")
    };
}

QString DataService::fileDescription(const QString& fileName)
{
    if (fileName == QStringLiteral("courses.json"))        return QStringLiteral("所有课程信息");
    if (fileName == QStringLiteral("routine_tasks.json"))  return QStringLiteral("常驻任务");
    if (fileName == QStringLiteral("tasks.json"))          return QStringLiteral("普通学习任务");
    if (fileName == QStringLiteral("deadlines.json"))      return QStringLiteral("DDL 信息");
    if (fileName == QStringLiteral("schedule.json"))       return QStringLiteral("已保存日程安排");
    if (fileName == QStringLiteral("study_records.json"))  return QStringLiteral("实际学习记录");
    if (fileName == QStringLiteral("settings.json"))       return QStringLiteral("用户时间设置和软件偏好");
    return QString();
}

QList<DataFileInfo> DataService::inspectFiles() const
{
    QList<DataFileInfo> result;
    for (const QString& name : dataFileNames()) {
        DataFileInfo info;
        info.fileName = name;
        info.description = fileDescription(name);
        const QFileInfo fi(filePath(name));
        info.exists = fi.exists();
        if (!info.exists) {
            info.valid = true;              // 首次启动尚无此文件，属于正常状态
            result.append(info);
            continue;
        }
        info.bytes = fi.size();
        info.modified = fi.lastModified();

        QFile file(filePath(name));
        if (!file.open(QIODevice::ReadOnly)) {
            info.error = QStringLiteral("无法读取文件");
            result.append(info);
            continue;
        }
        const QByteArray data = file.readAll();
        file.close();

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            info.error = QStringLiteral("JSON 解析失败：%1").arg(parseError.errorString());
            result.append(info);
            continue;
        }

        const bool isSettings = name == QStringLiteral("settings.json");
        const bool isRecords  = name == QStringLiteral("study_records.json");
        const QJsonArray asArray = doc.isArray() ? doc.array() : QJsonArray();
        const QJsonObject asObject = doc.isObject() ? doc.object() : QJsonObject();

        // 顶层类型校验：settings 只能是对象；study_records 兼容旧版纯数组；其余只能是数组
        if (isSettings && !doc.isObject()) {
            info.error = QStringLiteral("结构错误：settings.json 应为 JSON 对象");
            result.append(info);
            continue;
        }
        if (isRecords && !doc.isObject() && !doc.isArray()) {
            info.error = QStringLiteral("结构错误：study_records.json 应为对象或数组");
            result.append(info);
            continue;
        }
        if (!isSettings && !isRecords && !doc.isArray()) {
            info.error = QStringLiteral("结构错误：应为 JSON 数组");
            result.append(info);
            continue;
        }

        if (doc.isArray()) {
            for (int i = 0; i < asArray.size(); ++i) {
                if (!asArray.at(i).isObject()) {
                    info.error = QStringLiteral("第 %1 项不是 JSON 对象").arg(i + 1);
                    break;
                }
                if (asArray.at(i).toObject().isEmpty()) {
                    info.error = QStringLiteral("第 %1 项为空对象").arg(i + 1);
                    break;
                }
            }
            if (!info.error.isEmpty()) {
                result.append(info);
                continue;
            }
            info.itemCount = asArray.size();
        } else {
            if (isRecords) {
                if (asObject.contains(QStringLiteral("records"))
                    && !asObject.value(QStringLiteral("records")).isArray()) {
                    info.error = QStringLiteral("结构错误：records 应为数组");
                    result.append(info);
                    continue;
                }
                if (asObject.contains(QStringLiteral("daily_notes"))
                    && !asObject.value(QStringLiteral("daily_notes")).isObject()) {
                    info.error = QStringLiteral("结构错误：daily_notes 应为对象");
                    result.append(info);
                    continue;
                }
                info.itemCount = asObject.value(QStringLiteral("records")).toArray().size();
            } else {
                if (asObject.contains(QStringLiteral("blocks"))
                    && !asObject.value(QStringLiteral("blocks")).isArray()) {
                    info.error = QStringLiteral("结构错误：blocks 应为数组");
                    result.append(info);
                    continue;
                }
                info.itemCount = asObject.size();
            }
        }
        info.valid = true;
        result.append(info);
    }
    return result;
}
