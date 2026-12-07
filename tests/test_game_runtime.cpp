// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameRuntime.h"
#include "core/PackageCompatibility.h"
#include <QCoreApplication>
#include <QVariantMap>
#include <iostream>
int main(int argc,char **argv){
    QCoreApplication app(argc,argv); GameRuntime runtime;
    const QVariantMap legacy=runtime.checkCompatibility(QString(),QString(),QStringList());
    if(!legacy.value("ok").toBool()||!legacy.value("legacy").toBool()) return 1;
    const QVariantMap v07=runtime.checkCompatibility(QStringLiteral("0.7"),QStringLiteral("0.7"),{QStringLiteral("resources"),QStringLiteral("save.atomic")});
    if(!v07.value("ok").toBool()||v07.value("legacy").toBool()) return 2;
    if(runtime.checkCompatibility(QStringLiteral("0.8"),QStringLiteral("0.7"),QStringList()).value("ok").toBool()) return 3;
    if(runtime.checkCompatibility(QStringLiteral("0.7"),QStringLiteral("0.7"),{QStringLiteral("does.not.exist")}).value("ok").toBool()) return 4;
    for (const QString &bad : {QStringLiteral("0"), QStringLiteral("0.4"), QStringLiteral("0.7garbage"), QStringLiteral("0.7.1"), QStringLiteral("0.7."), QStringLiteral(" 0.7"), QStringLiteral("0.7.0.0"), QStringLiteral("0.7.99999999999999999999")}) {
        if (runtime.checkCompatibility(bad, {}, {}).value("ok").toBool()) return 5;
        if (runtime.checkCompatibility("0.7", bad, {}).value("ok").toBool()) return 6;
    }
    if (runtime.checkCompatibility("0.5", "0.6", {}).value("ok").toBool()) return 7;
    if (!runtime.checkCompatibility("0.7.0", "0.5", {}).value("ok").toBool()) return 8;
    if (!runtime.checkCompatibility("0.5", "0.5", {}).value("ok").toBool()) return 9;
    for (const QJsonValue &bad : {QJsonValue(7), QJsonValue(QJsonValue::Null), QJsonValue("")}) {
        if (PackageCompatibility::error({{"api_version",bad}}).isEmpty()) return 10;
        if (PackageCompatibility::error({{"min_api_version",bad}}).isEmpty()) return 11;
    }
    if (!PackageCompatibility::error({}).isEmpty()) return 12;
    if (!PackageCompatibility::error({{"api_version","0.7"},{"min_api_version","0.6"}}).isEmpty()) return 13;
    std::cout << "GameRuntime compatibility PASS\n"; return 0;
}
