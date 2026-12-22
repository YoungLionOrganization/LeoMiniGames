// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "sdk/IGamePlugin.h"
#include <cstdlib>

class StartupFixture final : public QObject, public IGamePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID LeoMiniGamesPlugin_iid)
    Q_INTERFACES(IGamePlugin)
public:
    StartupFixture()
    {
        if (qEnvironmentVariableIsSet("LMG_TEST_INTERRUPT_NATIVE"))
            std::_Exit(71);
    }

    GamePluginInfo info() const override
    {
        GamePluginInfo result;
        result.id = QStringLiteral("startup_fixture");
        result.entryUrl = QUrl(QStringLiteral("qrc:/fixture/Main.qml"));
        return result;
    }
    QObject *createGame(QObject *) override { return nullptr; }
};

#include "native_startup_fixture.moc"
