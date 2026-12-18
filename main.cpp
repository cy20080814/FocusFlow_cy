#include <QApplication>
#include <QDir>

#include "ui/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("FocusFlow"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("FocusFlow"));

    // 本地数据目录（规划文档 7.4：不依赖云端，全部数据保存在本地）
    const QString dataDir = QApplication::applicationDirPath() + QStringLiteral("/data");
    QDir().mkpath(dataDir);

    MainWindow window(dataDir);
    window.show();
    return app.exec();
}
