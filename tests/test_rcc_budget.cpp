// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/RccPackageInspector.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>

static void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
        qFatal("cannot create budget fixture");
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (argc != 2 || !dir.isValid()) return 1;
    const auto compiler = app.arguments().at(1);
    writeFile(dir.filePath("Main.qml"), "import QtQuick\nItem {}");
    writeFile(dir.filePath("manifest.json"), R"({"id":"budget_test","entry":"Main.qml","version":"1.0.0"})");
    const QString output = dir.filePath("test.rcc");
    const auto inspect = [&](const QByteArray &assets) {
        writeFile(dir.filePath("test.qrc"),
            "<RCC><qresource prefix=\"/\"><file>Main.qml</file><file>manifest.json</file>"
            + assets + "</qresource></RCC>");
        QProcess process;
        process.setWorkingDirectory(dir.path());
        process.start(compiler, {"--binary", "--compress-algo", "zlib", "--compress", "1",
                                 "test.qrc", "-o", "test.rcc"});
        if (!process.waitForFinished() || process.exitStatus() != QProcess::NormalExit || process.exitCode())
            qFatal("rcc failed: %s", process.readAllStandardError().constData());
        if (QFileInfo(output).size() >= 1024 * 1024) qFatal("fixture was not compressed");
        return RccPackageInspector::inspect(output);
    };
    writeFile(dir.filePath("data"), QByteArray(4 * 1024 * 1024 + 1, 'x'));
    if (!inspect("<file alias=\"asset.bin\">data</file>").valid) qFatal("ordinary binary rejected");
    if (!inspect("<file alias=\"large.js\">data</file>").error.contains("resource size"))
        qFatal("oversized script accepted");
    QByteArray assets;
    for (int i = 0; i < 32; ++i)
        assets += "<file alias=\"asset" + QByteArray::number(i) + ".bin\">data</file>";
    if (!inspect(assets).error.contains("aggregate")) qFatal("aggregate expansion exceeded");
    if (!inspect("<file alias=\"" + QByteArray("a/").repeated(33) + "x.bin\">data</file>").error.contains("nested"))
        qFatal("excessive nesting accepted");
    QFile oversized(dir.filePath("large.rcc"));
    if (!oversized.open(QIODevice::WriteOnly) || !oversized.resize(64 * 1024 * 1024 + 1)) return 2;
    oversized.close();
    if (!RccPackageInspector::inspect(oversized.fileName()).error.contains("64 MiB"))
        qFatal("size limit not applied before registration");
    qInfo("PASS: RCC compressed size, expanded file and aggregate budgets, nesting");
}
