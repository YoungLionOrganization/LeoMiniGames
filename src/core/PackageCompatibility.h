// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameRuntime.h"
#include "SemVer.h"
#include <QCoreApplication>
#include <QJsonObject>
#include <QJsonArray>

namespace PackageCompatibility {
inline bool isNewerVersion(const QString &candidate, const QString &installed)
{
    const auto available = LmgSemVer::parseSemVer(candidate);
    const auto local = LmgSemVer::parseSemVer(installed);
    return available.valid && local.valid && LmgSemVer::compareSemVer(available, local) > 0;
}

inline bool meetsAppMinimum(const QJsonValue &minimum)
{
    if (minimum.isUndefined()) return true;
    const auto requested = LmgSemVer::parseSemVer(minimum.toString());
    const auto current = LmgSemVer::parseSemVer(QCoreApplication::applicationVersion());
    return requested.valid && current.valid && LmgSemVer::compareSemVer(current, requested) >= 0;
}

inline QString error(const QJsonObject &manifest) {
    QStringList required;
    const QJsonValue requirements = manifest.value(QStringLiteral("required_capabilities"));
    if (!requirements.isUndefined() && !requirements.isArray()) return QStringLiteral("Required capabilities must be an array.");
    for (const QJsonValue &value : requirements.toArray()) {
        if (!value.isString() || value.toString().isEmpty()) return QStringLiteral("Required capability must be a nonempty string.");
        required.append(value.toString());
    }
    for (const QString &field : {QStringLiteral("api_version"), QStringLiteral("min_api_version"), QStringLiteral("min_app_version")}) {
        const QJsonValue value = manifest.value(field);
        if (!value.isUndefined() && (!value.isString() || value.toString().isEmpty()))
            return QStringLiteral("Invalid version field: %1").arg(field);
    }
    GameRuntime runtime;
    const auto compatibility = runtime.checkCompatibility(manifest.value(QStringLiteral("api_version")).toString(), manifest.value(QStringLiteral("min_api_version")).toString(), required);
    if (!compatibility.value(QStringLiteral("ok")).toBool()) return compatibility.value(QStringLiteral("error")).toString();
    if (!meetsAppMinimum(manifest.value(QStringLiteral("min_app_version"))))
        return QStringLiteral("Package requires a newer or unsupported application version.");
    const QJsonValue schema = manifest.value(QStringLiteral("save_version"));
    if (!schema.isUndefined() && (!schema.isDouble() || schema.toInt(-1) < 1 || schema.toDouble() != schema.toInt())) return QStringLiteral("Invalid package save schema.");
    return QString{};
}
}
