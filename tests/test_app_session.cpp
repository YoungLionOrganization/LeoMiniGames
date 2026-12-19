// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/AppController.h"
#include "core/LegacyAppFacade.h"
#include <QCoreApplication>
#include <QDebug>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    AppController controller(nullptr);
    LegacyAppFacade host(&controller);
    const QUrl url("qrc:/game/Main.qml");
    if (!controller.openExternalSession("first", url, "1")) return 1;
    auto *old = host.createSession(&app);
    if (!QMetaObject::invokeMethod(old, "closeGame", Qt::QueuedConnection)) return 2;
    if (!controller.openExternalSession("second", url, "1")) return 3;
    QCoreApplication::processEvents();
    if (controller.currentGameId() != "second") qFatal("Retired close ended replacement session");
    if (!old->currentGameId().isEmpty() || !old->currentGameUrl().isEmpty())
        qFatal("Retired facade exposed replacement");
    auto *sameId = host.createSession(&app);
    if (!controller.openExternalSession("second", url, "2")) return 4;
    sameId->closeGame();
    if (controller.currentGameVersion() != "2") qFatal("Same ID reused retired facade");

    auto *unloaded = host.createSession(&app);
    unloaded->retire();
    unloaded->closeGame();
    if (controller.currentGameId() != "second") qFatal("Unloaded engine kept authority");

    auto *current = host.createSession(&app);
    controller.setCloseGuard([] { return QStringLiteral("save pending"); });
    current->closeGame();
    if (current->currentGameId() != "second") qFatal("Veto incorrectly retired facade");
    controller.setCloseGuard({});
    current->closeGame();
    if (!controller.currentGameId().isEmpty()) qFatal("Active session cannot close");
    qInfo("App session checks passed");
}
