// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/AppPaths.h"
#include "core/PluginManager.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.contains("--child")) {
        AppPaths paths(args.at(2), args.at(2) + "/cache");
        PluginManager manager(&paths);
        const bool loaded = !manager.entryUrl("startup_fixture").isEmpty();
        if (!args.contains("--before-ready"))
            manager.startupComplete();
        return loaded ? 10 : 0;
    }
    QTemporaryDir tmp;
    if (!tmp.isValid() || args.size() != 2)
        return 1;
    AppPaths paths(tmp.path(), tmp.filePath("cache"));
    QFile save(QDir(paths.saves()).filePath("sentinel"));
    if (!save.open(QIODevice::WriteOnly) || save.write("preserved") != 9)
        return 6;
    save.close();
    const QDir dir(paths.plugins());
    const QString name = QFileInfo(args.at(1)).fileName();
    QFile source(args.at(1));
    if (!source.copy(dir.filePath(name)) || !source.open(QIODevice::ReadOnly))
        return 2;
    const auto hash = QCryptographicHash::hash(source.readAll(), QCryptographicHash::Sha256).toHex();
    const QJsonObject entry{{"file", name}, {"sha256", QString::fromLatin1(hash)},
                            {"reviewed", true}, {"publisher_verified", true}};
    QFile trust(dir.filePath("trusted-native.json"));
    const auto data = QJsonDocument(QJsonObject{{"plugins", QJsonArray{entry}}}).toJson();
    if (!trust.open(QIODevice::WriteOnly) || trust.write(data) != data.size())
        return 3;
    trust.close();
    const auto launch = [&](QStringList flags, bool interrupt, int expected) {
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment();
        env.remove("LMG_TEST_INTERRUPT_NATIVE");
        if (interrupt)
            env.insert("LMG_TEST_INTERRUPT_NATIVE", "1");
        process.setProcessEnvironment(env);
        process.start(app.applicationFilePath(), QStringList{"--child", tmp.path()} + flags);
        if (!process.waitForFinished(10000) || process.exitStatus() != QProcess::NormalExit
            || process.exitCode() != expected)
            qFatal("Expected %d, got %d: %s", expected, process.exitCode(), process.readAllStandardError().constData());
    };
    launch({}, true, 71);
    QFile marker(tmp.filePath("native-startup.json"));
    if (!marker.open(QIODevice::ReadOnly)
        || QJsonDocument::fromJson(marker.readAll()).object().value("file").toString() != name)
        return 5;
    marker.close();
    launch({}, true, 0);
    launch({}, false, 0);
    launch({"--safe-mode", "--retry-native-plugins"}, true, 0);
    launch({"--retry-native-plugins"}, false, 10);
    launch({"--before-ready"}, false, 10);
    launch({}, false, 0);
    launch({"--retry-native-plugins"}, false, 10);
    launch({}, false, 10);
    launch({"--safe-mode"}, true, 0);
#ifdef Q_OS_UNIX
    if (!QFile::link(save.fileName(), marker.fileName()))
        return 9;
    launch({"--retry-native-plugins"}, true, 0);
    if (QFileInfo(marker).isSymLink() && !marker.remove())
        return 10;
#endif
    if (!QDir().mkdir(marker.fileName()))
        return 7;
    launch({"--retry-native-plugins"}, true, 0);
    if (!save.open(QIODevice::ReadOnly) || save.readAll() != "preserved")
        return 8;
    if (!trust.open(QIODevice::ReadOnly) || trust.readAll() != data || !dir.exists(name))
        return 4;
    qInfo("Native startup recovery passed");
}
