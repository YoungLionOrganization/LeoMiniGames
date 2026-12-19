// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once

#include <QFileInfo>
#include <QProcessEnvironment>

namespace LinuxPackage {
// Display hints only. Never execute commands or derive URLs from environment values.
inline QString detect(const QString &exe, const QProcessEnvironment &env,
                      const QString &systemRoot = {})
{
    const QString suffix = QStringLiteral("/usr/bin/LeoMiniGames");
    if (exe == systemRoot + QStringLiteral("/app/bin/LeoMiniGames")
        && env.value(QStringLiteral("FLATPAK_ID")) == QStringLiteral("xyz.younglion.leominigames"))
        return QStringLiteral("Flatpak");
    if (!exe.endsWith(suffix))
        return QString{};
    const QString root = exe.chopped(suffix.size());
    if (root == systemRoot) {
        const QString prefix = root + QStringLiteral("/usr/share/leominigames/format-");
        QString result;
        for (const auto &format : {QStringLiteral("deb"), QStringLiteral("rpm"), QStringLiteral("arch")}) {
            const QFileInfo marker(prefix + format);
            if (!marker.isFile() || marker.isSymLink())
                continue;
            if (!result.isEmpty())
                return QString{};
            result = format == QStringLiteral("arch") ? QStringLiteral("pacman (.pkg.tar.zst)")
                                                     : QStringLiteral(".") + format;
        }
        return result;
    }
    if (env.value(QStringLiteral("SNAP_NAME")) == QStringLiteral("leominigames")
        && env.value(QStringLiteral("SNAP")) == root)
        return QStringLiteral("Snap");
    if (!QFileInfo(root + QStringLiteral("/AppRun")).isFile()
        || !QFileInfo(root + QStringLiteral("/usr/share/applications/leominigames.desktop")).isFile())
        return QString{};
    if (env.value(QStringLiteral("APPDIR")) == root
        && env.value(QStringLiteral("APPIMAGE")).startsWith(QLatin1Char('/')))
        return QStringLiteral("AppImage");
    return QFileInfo(root + QStringLiteral("/uninstall.sh")).isFile()
        ? QStringLiteral("Setup.run") : QStringLiteral("AppDir (.tar.gz)");
}
}
