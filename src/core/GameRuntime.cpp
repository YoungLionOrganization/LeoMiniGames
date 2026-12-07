// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameRuntime.h"
#include <QCoreApplication>
#include <QSet>
#include <QVersionNumber>
#include <QRegularExpression>

GameRuntime::GameRuntime(QObject *parent) : QObject(parent) {}
QString GameRuntime::version() const { return QCoreApplication::applicationVersion(); }
QStringList GameRuntime::capabilities() const
{
    return {QStringLiteral("theme"), QStringLiteral("i18n"), QStringLiteral("save.atomic"),
            QStringLiteral("audio.capability_probe"), QStringLiteral("input.physical_wasd"),
            QStringLiteral("lifecycle"), QStringLiteral("random"), QStringLiteral("settings"),
            QStringLiteral("stats"), QStringLiteral("achievements"), QStringLiteral("events"),
            QStringLiteral("resources"), QStringLiteral("network.https"),
            QStringLiteral("legacy_rcc_mount"), QStringLiteral("developer_diagnostics")};
}
bool GameRuntime::supports(const QString &capability) const { return capabilities().contains(capability.trimmed()); }
QVariantMap GameRuntime::checkCompatibility(const QString &api, const QString &minApi, const QStringList &required) const
{
    // Accept complete API tokens only. A missing field uses the legacy default;
    // a trailing suffix, partial version or unsupported major/minor does not.
    const auto parse = [](const QString &input, const QString &fallback) {
        const QString token = input.isEmpty() ? fallback : input;
        static const QRegularExpression syntax(QStringLiteral("\\A0\\.[567](?:\\.(?:0|[1-9][0-9]*))?\\z"));
        if (!syntax.match(token).hasMatch()) return QVersionNumber{};
        qsizetype suffix = 0;
        const auto version = QVersionNumber::fromString(token, &suffix);
        return suffix == token.size() ? version.normalized() : QVersionNumber{};
    };
    const QVersionNumber host = QVersionNumber::fromString(apiVersion()).normalized();
    const QVersionNumber requested = parse(api, QStringLiteral("0.6"));
    const QVersionNumber minimum = parse(minApi, QStringLiteral("0.5"));
    QStringList missing;
    for (const QString &cap : required) if (!supports(cap)) missing.append(cap);
    const bool versionOk = !requested.isNull() && !minimum.isNull()
        && QVersionNumber::compare(minimum, requested) <= 0
        && QVersionNumber::compare(requested, host) <= 0;
    QVariantMap result;
    result.insert(QStringLiteral("ok"), versionOk && missing.isEmpty());
    result.insert(QStringLiteral("legacy"), versionOk && QVersionNumber::compare(requested, QVersionNumber(0, 7)) < 0);
    result.insert(QStringLiteral("hostApiVersion"), apiVersion());
    result.insert(QStringLiteral("missingCapabilities"), missing);
    if (!versionOk) result.insert(QStringLiteral("error"), QStringLiteral("Unsupported API version. Host supports legacy 0.5/0.6 and API 0.7."));
    else if (!missing.isEmpty()) result.insert(QStringLiteral("error"), QStringLiteral("Missing required capabilities: %1").arg(missing.join(QStringLiteral(", "))));
    return result;
}
