// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/PluginDiagnostics.h"
#include <QCoreApplication>
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <QStandardPaths>
#include <QTimer>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    QQmlApplicationEngine host;
    QQmlEngine oldEngine, active;
    PluginDiagnostics diagnostics;
    diagnostics.attach(&host);
    QQmlError warning;
    warning.setDescription("fixture");
    diagnostics.activate("old", "1", "ExternalRcc");
    diagnostics.attachEngine(&oldEngine);
    QTimer::singleShot(0, &oldEngine, [&]{ oldEngine.warnings({warning}); });
    diagnostics.activate("current", "1", "ExternalRcc");
    diagnostics.attachEngine(&active);
    app.processEvents();
    if (diagnostics.count() || !diagnostics.lastError().isEmpty()) qFatal("retired warning reached new game");
    active.warnings({warning});
    if (diagnostics.count() != 1 || diagnostics.records().first().toMap().value("gameId") != "current")
        qFatal("active warning missing");
    diagnostics.activate("current", "1", "ExternalRcc");
    active.warnings({warning});
    if (diagnostics.count()) qFatal("same-id relaunch inherited warnings");
    host.warnings({warning});
    if (diagnostics.count() != 1) qFatal("host stopped receiving warnings");
    diagnostics.attachEngine(&active);
    diagnostics.detachEngine(&active);
    active.warnings({warning});
    if (diagnostics.count() != 1) qFatal("warning delivered between unload and deferred deletion");
    diagnostics.attachEngine(&active);
    bool switched = false;
    QObject::connect(&diagnostics, &PluginDiagnostics::recordsChanged, [&]{
        if (switched) return;
        switched = true;
        diagnostics.activate("replacement", "2", "ExternalRcc");
    });
    active.warnings({warning, warning});
    if (!switched || diagnostics.count() || !diagnostics.lastError().isEmpty())
        qFatal("warning batch crossed reentrant activation");
    qInfo("PASS: retired, current, host, same-id and reentrant warnings");
}
