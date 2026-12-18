#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

// 模块七 7.3「数据校验」：单个数据文件的检查结果，供设置页与启动异常提示使用
struct DataFileInfo
{
    QString   fileName;
    QString   description;
    bool      exists = false;
    bool      valid = false;          // 文件不存在时视为正常（首次启动）
    qint64    bytes = 0;
    QDateTime modified;
    int       itemCount = 0;          // 数组元素数 / 记录条数 / 配置项数
    QString   error;                  // 解析或结构错误（valid=false 时）
};

// 核心服务层：本地 JSON 数据持久化（规划文档 7.1 / 7.2 / 7.3）
// V0.1 框架阶段实现最基础的目录创建与 JSON 文件读写；
// TODO(V0.5)：数据校验、异常处理、本地备份、数据恢复、数据导出。
class DataService
{
public:
    explicit DataService(QString dataDir);

    QString dataDir() const { return m_dataDir; }
    bool ensureDataDir() const;

    QJsonArray  loadArray(const QString &fileName) const;
    bool        saveArray(const QString &fileName, const QJsonArray &array) const;
    QJsonObject loadObject(const QString &fileName) const;
    bool        saveObject(const QString &fileName, const QJsonObject &object) const;

    // 规划文档 7.2 约定的数据文件清单
    static QStringList dataFileNames();
    static QString fileDescription(const QString& fileName);

    // 模块七 7.3：校验全部数据文件的 JSON 结构与合法性，不修改任何数据
    QList<DataFileInfo> inspectFiles() const;

    QString lastError() const { return m_lastError; }

private:
    QString filePath(const QString &fileName) const;

    QString m_dataDir;
    mutable QString m_lastError;
};
