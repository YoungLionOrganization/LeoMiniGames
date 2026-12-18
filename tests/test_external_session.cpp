#include "core/AppPaths.h"
#include "core/SettingsManager.h"
#include "core/LegacySettingsFacade.h"
#include "core/LegacyAudioFacade.h"
#include "core/LegacyLanguageFacade.h"
#include "core/LanguageManager.h"
#include "core/GameThemeFacade.h"
#include "core/GameResources.h"
#include "core/GameRuntime.h"
#include "core/GameAudio.h"
#include "core/GameLifecycleFacade.h"
#include "core/AppController.h"
#include "core/LegacyAppFacade.h"
#include "core/ExternalGameRuntime.h"
#include "core/GameSave.h"
#include "core/GameLifecycle.h"
#include "core/PluginDiagnostics.h"
#include "core/RccPackageInspector.h"
#include <QGuiApplication>
#include <QQuickItem>
#include <QJSEngine>
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QPointer>
#include <QDebug>
#include <QJsonArray>
#include <QQmlContext>
#include <QQmlEngine>
#include <QFile>

int main(int argc, char **argv) {
    QTemporaryDir data; qputenv("XDG_DATA_HOME",data.path().toUtf8()); qputenv("XDG_CONFIG_HOME",data.path().toUtf8());
    QGuiApplication app(argc,argv); app.setOrganizationName("LMGTests"); app.setApplicationName("ExternalSession");
    int count=0; auto check=[&](bool ok,const char *name){++count; if (!ok) qFatal("FAIL: %s",name);};
    check(argc==2,"fixture argument");
    AppPaths paths(data.path()+"/data",data.path()+"/cache"); GameSave original(&paths); original.activate("migration_v07","1.0.0",1); original.set("coins",7); check(original.save(),"old schema fixture");
    GameSave save(&paths); QJSEngine hostEngine; save.setEngine(&hostEngine); save.activate("migration_v07","1.0.0",2);
    PluginDiagnostics diagnostics; ExternalGameRuntime runtime(&diagnostics); AppController controller(nullptr); LegacyAppFacade facade(&controller);
    GameLifecycle lifecycle; QQuickItem container; container.setWidth(400);container.setHeight(300);
    runtime.setServices({{"GameSave",&save},{"App",&facade}});
    QObject::connect(&runtime,&ExternalGameRuntime::loaded,&lifecycle,[&](QObject *item){lifecycle.attach(item,controller.currentGameId());lifecycle.load();lifecycle.start();});
    QObject::connect(&controller,&AppController::gameClosing,&lifecycle,[&]{check(lifecycle.checkpoint(save),"coordinated save");lifecycle.close();lifecycle.unload();});
    QObject::connect(&controller,&AppController::gameClosed,&runtime,&ExternalGameRuntime::unload);
    const QString file=QString::fromLocal8Bit(argv[1])+"/v0_7_migration.rcc";
    const auto inspection=RccPackageInspector::inspect(file,"migration_v07");check(inspection.valid,"valid fixture");check(RccPackageInspector::mount(file,inspection),"mount fixture");
    const QUrl url("qrc:/mods/migration_v07/Main.qml"); controller.openExternalSession("migration_v07",url,"1.0.0");
    check(runtime.load(&container,url,"migration_v07",false),"external engine creates game");
    QPointer<QObject> root=runtime.item();check(root && root->property("migrationSucceeded").toBool(),"migration runs in external engine");
    check(root->property("coins").toInt()==8,"migrated state returned");check(root->property("parentAttached").toBool(),"parent attached before onCompleted");
    check(root->property("loads").toInt()==1,"one lifecycle load");
    check(QMetaObject::invokeMethod(root,"requestClose",Qt::DirectConnection),"close from running JS callback");
    check(controller.currentGameId().isEmpty(),"session closed");check(root && root->property("closes").toInt()==1,"close hook once without deleting executing root");
    check(root->property("saves").toInt()==1,"save hook once");
    QCoreApplication::processEvents();check(!root,"root retired after callback");
    GameSave reopened(&paths);reopened.activate("migration_v07","1.0.0",2);check(reopened.load(),"migrated file reopens");check(reopened.get("coins").toInt()==8,"saved migrated payload");
    check(diagnostics.lastError().isEmpty(),"no QML errors");RccPackageInspector::unmount(file,inspection);
    SettingsManager settings(data.filePath("settings.ini"));
    LegacySettingsFacade legacySettings(&settings); LegacyAudioFacade legacyAudio(nullptr);
    LanguageManager language(&settings); LegacyLanguageFacade legacyLanguage(&language);
    GameThemeFacade theme(nullptr); GameResources resources; GameRuntime gameRuntime;
    GameAudio gameAudio(nullptr,&settings); GameLifecycleFacade legacyLifecycle(&lifecycle);
    runtime.setServices({{"GameSave",&save},{"App",&facade},{"Settings",&legacySettings},{"Audio",&legacyAudio},{"Lang",&legacyLanguage},{"GameTheme",&theme},{"ThemeRuntime",&theme},{"GameAudio",&gameAudio},{"Lifecycle",&legacyLifecycle},{"GameRuntime",&gameRuntime},{"GameResources",&resources}});
    for (const QString &fixture : {QStringLiteral("v0_5_canonical"),QStringLiteral("v0_5_legacy_prefix"),QStringLiteral("v0_6_services"),QStringLiteral("v0_7_modern")}) {
        const QString package=QString::fromLocal8Bit(argv[1])+QLatin1Char('/')+fixture+QStringLiteral(".rcc");
        const auto inspected=RccPackageInspector::inspect(package); check(inspected.valid,"legacy inspection");
        check(RccPackageInspector::mount(package,inspected),"legacy mount");
        const QString id=inspected.packageId;
        diagnostics.activate(id,"fixture","ExternalRcc"); legacySettings.activate(id);legacyAudio.activate(id);gameAudio.activate(id,true);resources.activate(id);
        save.activate(id,"fixture",inspected.manifest.value(QStringLiteral("save_version")).toInt(1));
        const QUrl entry(QStringLiteral("qrc:/mods/%1/%2").arg(id,inspected.entryPath));
        controller.openExternalSession(id,entry,"fixture");
        check(runtime.load(&container,entry,id,false),"legacy QML creation");check(diagnostics.lastError().isEmpty(),"legacy services without QML errors");
        if (fixture == QStringLiteral("v0_7_modern")) {
            check(entry == QUrl("qrc:/mods/modern_v07_fixture/Main.qml"), "modern entry selected");
            auto *context = QQmlEngine::contextForObject(runtime.item());
            check(context != nullptr, "modern QML context");
            auto *api = qobject_cast<GameRuntime *>(context->contextProperty("GameRuntime").value<QObject *>());
            check(api && api->apiVersion() == "0.7", "modern API visible to the game");
            QStringList required;
            for (const auto &value : inspected.manifest.value("required_capabilities").toArray())
                required.append(value.toString());
            check(!required.isEmpty(), "modern fixture declares required capabilities");
            for (const auto &capability : required)
                check(api->supports(capability) && api->capabilities().contains(capability), "required capability exposed");
            const auto result = api->checkCompatibility(inspected.manifest.value("api_version").toString(),
                                                        inspected.manifest.value("min_api_version").toString(),
                                                        required);
            check(result.value("ok").toBool() && !result.value("legacy").toBool()
                  && result.value("hostApiVersion").toString() == "0.7", "modern negotiation");
        }
        controller.closeGame();QCoreApplication::processEvents();RccPackageInspector::unmount(package,inspected);
    }
    const QString modernFile=QString::fromLocal8Bit(argv[1])+"/v0_7_modern.rcc";
    const auto modernInspection=RccPackageInspector::inspect(modernFile);
    check(RccPackageInspector::mount(modernFile,modernInspection),"mount reentry fixture");
    const QUrl modernUrl("qrc:/mods/modern_v07_fixture/Main.qml");
    save.activate("modern_v07_fixture","fixture",1);
    bool cancelled=false;
    const auto cancelConnection=QObject::connect(&runtime,&ExternalGameRuntime::changed,&app,[&]{
        if(runtime.status()=="loading"&&!cancelled){cancelled=true;runtime.unload();}
    });
    check(!runtime.load(&container,modernUrl,"modern_v07_fixture",false),"unload from loading notification cancels creation");
    check(cancelled&&!runtime.item()&&runtime.status()=="null","cancelled load stays retired");
    QObject::disconnect(cancelConnection);runtime.unload();QCoreApplication::processEvents();
    QPointer<QQuickItem> transientParent=new QQuickItem;
    const auto destroyParent=QObject::connect(&runtime,&ExternalGameRuntime::changed,&app,[&]{if(runtime.status()=="loading")delete transientParent.data();});
    check(!runtime.load(transientParent,modernUrl,"modern_v07_fixture",false),"destroyed parent cancels load without dereferencing stale item");
    check(!transientParent&&!runtime.item()&&runtime.status()=="error","parent destruction reports a clean load error");
    QObject::disconnect(destroyParent);runtime.unload();QCoreApplication::processEvents();
    bool replaced=false;QPointer<QObject> replacement;
    const auto replaceConnection=QObject::connect(&runtime,&ExternalGameRuntime::changed,&app,[&]{
        if(runtime.status()=="null"&&!replaced){replaced=true;runtime.load(&container,modernUrl,"modern_v07_fixture",false);replacement=runtime.item();}
    });
    check(!runtime.load(&container,modernUrl,"modern_v07_fixture",false),"replacement from retirement cancels older request");
    check(replacement&&runtime.item()==replacement&&runtime.status()=="ready","replacement engine remains current");
    QObject::disconnect(replaceConnection);runtime.unload();QCoreApplication::processEvents();
    const auto closeLoaded=QObject::connect(&runtime,&ExternalGameRuntime::loaded,&app,[&]{runtime.unload();});
    check(!runtime.load(&container,modernUrl,"modern_v07_fixture",false),"unload from loaded notification reports retired request");
    check(!runtime.item()&&runtime.status()=="null","loaded observer cannot leave phantom ready state");
    QObject::disconnect(closeLoaded);QCoreApplication::processEvents();RccPackageInspector::unmount(modernFile,modernInspection);
    // Reproduce the actual failing QML creation path with a valid existing
    // primary and backup. Host activation precedes loading, as in main.cpp.
    const QString failedId=QStringLiteral("runtime_required");
    const QUrl failedUrl(QStringLiteral("qrc:/mods/runtime_required/Main.qml"));
    GameSave seed(&paths);seed.activate(failedId,"1.0.0",1);
    seed.set("coins",41);check(seed.save(),"failed launch backup seed");
    seed.set("coins",42);check(seed.save(),"failed launch primary seed");
    const QString primaryPath=paths.saves()+"/runtime_required/autosave.lmgsave";
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};};
    const QByteArray primary=bytes(primaryPath),backup=bytes(primaryPath+".bak");
    check(!primary.isEmpty()&&!backup.isEmpty(),"failed launch fixture files exist");
    save.activate(failedId,"1.0.0",1);
    check(controller.openExternalSession(failedId,failedUrl,"1.0.0"),"open failing game session");
    check(!runtime.load(&container,failedUrl,failedId,false),"missing required QML property rejects root");
    check(!runtime.item()&&runtime.status()=="error"&&!runtime.lastError().isEmpty(),"component completion errors are reported and retired");
    check(lifecycle.checkpoint(save),"background checkpoint skips failed launch");
    check(bytes(primaryPath)==primary&&bytes(primaryPath+".bak")==backup,"background preserves primary and backup bytes");
    controller.closeGame();QCoreApplication::processEvents();
    check(bytes(primaryPath)==primary&&bytes(primaryPath+".bak")==backup,"close preserves primary and backup bytes");
    GameSave recovered(&paths);recovered.activate(failedId,"1.0.0",1);
    check(recovered.load()&&recovered.get("coins").toInt()==42,"failed launch retains saved progress");
    runtime.unload();QCoreApplication::processEvents();
    qInfo()<<"PASS:"<<count<<"external session assertions";
}
