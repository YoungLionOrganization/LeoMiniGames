// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/GameLifecycle.h"
#include "core/GameClock.h"
#include "core/AppController.h"
#include "core/GameSave.h"
#include "core/AppPaths.h"
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <QDebug>
#include <functional>

class LifecycleProbe final : public QObject {
    Q_OBJECT
public:
    std::function<void()> onLoad, onStart, onUnload, onPause, onResume, onSave;
    Q_INVOKABLE void load() { if(onLoad)onLoad(); }
    Q_INVOKABLE void save() { if(onSave)onSave(); }
    Q_INVOKABLE void start() { if(onStart)onStart(); }
    Q_INVOKABLE void unload() { if(onUnload)onUnload(); }
    Q_INVOKABLE void pause() { if(onPause)onPause(); }
    Q_INVOKABLE void resume() { if(onResume)onResume(); }
};

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);int checks=0,failures=0;
    const auto check=[&](bool ok,const char *name){++checks;if(!ok){++failures;qCritical()<<"FAIL:"<<name;}};
    {
        qint64 now = 0;
        GameClock clock(nullptr, [&] { return now; });
        GameLifecycle lifecycle;
        LifecycleProbe game;
        clock.bindLifecycle(lifecycle);
        lifecycle.attach(&game, "first");
        lifecycle.start();
        now += 12000000;
        lifecycle.close();
        now += 30000000;
        check(clock.paused() && clock.elapsedMs() == 12, "close freezes elapsed time");
        lifecycle.unload();
        lifecycle.attach(&game, "second");
        lifecycle.start();
        check(!clock.paused() && clock.elapsedMs() == 0, "replacement starts a fresh clock");
        now += 5000000;
        lifecycle.unload();
        now += 30000000;
        check(clock.paused() && clock.elapsedMs() == 5, "direct unload freezes elapsed time");
        lifecycle.attach(&game, "third");
        lifecycle.start();
        QObject::connect(&lifecycle, &GameLifecycle::unloaded, &game, [&] {
            lifecycle.attach(&game, "replacement");
            lifecycle.start();
        });
        lifecycle.unload();
        now += 3000000;
        check(!clock.paused() && clock.elapsedMs() == 3, "unload observer starts a live clock");
    }
    {
        GameLifecycle lifecycle;LifecycleProbe game;
        int starts=0;QObject::connect(&lifecycle,&GameLifecycle::started,&app,[&]{++starts;});
        game.onStart=[&]{lifecycle.close();lifecycle.unload();};
        lifecycle.attach(&game,"close_during_start");lifecycle.start();
        check(lifecycle.gameId().isEmpty()&&starts==0,"closed startup cannot emit a late started signal");
    }
    {
        GameLifecycle lifecycle;LifecycleProbe game,replacement;
        game.onUnload=[&]{lifecycle.attach(&replacement,"replacement");};
        lifecycle.attach(&game,"old");lifecycle.unload();
        check(lifecycle.gameId()=="replacement","unload hook cannot clear a replacement session");
    }
    {
        GameLifecycle lifecycle;LifecycleProbe game,replacement;
        bool emptyOnUnload=false;
        QObject::connect(&lifecycle,&GameLifecycle::unloaded,&app,[&]{emptyOnUnload=lifecycle.gameId().isEmpty();lifecycle.attach(&replacement,"replacement");});
        lifecycle.attach(&game,"old");lifecycle.unload();
        check(emptyOnUnload,"unloaded observers see the retired session cleared");
        check(lifecycle.gameId()=="replacement","unloaded observer can attach the next session");
    }
    {
        GameLifecycle lifecycle;LifecycleProbe game;
        int pauses=0,resumes=0;
        QObject::connect(&lifecycle,&GameLifecycle::paused,&app,[&]{++pauses;});
        QObject::connect(&lifecycle,&GameLifecycle::resumed,&app,[&]{++resumes;});
        lifecycle.attach(&game,"pause_reentry");game.onPause=[&]{lifecycle.resume();};lifecycle.pause();
        check(pauses==0&&resumes==1,"cancelled pause cannot emit a stale paused signal");
        game.onPause=nullptr;lifecycle.pause();pauses=resumes=0;
        game.onResume=[&]{lifecycle.pause();};lifecycle.resume();
        check(pauses==1&&resumes==0,"cancelled resume cannot emit a stale resumed signal");
    }
    {
        AppController controller(nullptr);int opens=0;
        QObject::connect(&controller,&AppController::gameOpened,&app,[&]{++opens;});
        QObject::connect(&controller,&AppController::currentGameChanged,&app,[&]{if(controller.currentGameId()=="first")controller.closeGame();});
        check(!controller.openExternalSession("first",QUrl("qrc:/mods/first/Main.qml"),"1.0.0"),"interrupted open reports failure");
        check(opens==0&&controller.currentGameId().isEmpty(),"closed open cannot emit gameOpened");
    }
    {
        AppController controller(nullptr);int opens=0;
        QObject::connect(&controller,&AppController::gameOpened,&app,[&]{++opens;});
        QObject::connect(&controller,&AppController::currentGameChanged,&app,[&]{if(controller.currentGameId()=="first")controller.openExternalSession("second",QUrl("qrc:/mods/second/Main.qml"),"1.0.0");});
        check(!controller.openExternalSession("first",QUrl("qrc:/mods/first/Main.qml"),"1.0.0"),"replaced open reports failure");
        check(opens==1&&controller.currentGameId()=="second","replacement opens once without stale old notifications");
    }
    {
        QTemporaryDir data; check(data.isValid(),"isolated save directory");
        AppPaths paths(data.path()+"/data",data.path()+"/cache");
        GameSave store(&paths); GameLifecycle lifecycle; LifecycleProbe game;
        store.activate("checkpoint","1.0.0",1);
        store.set("coins",10); check(store.save(),"seed backup");
        store.set("coins",20); check(store.save(),"seed primary");
        const QString path=paths.saves()+"/checkpoint/autosave.lmgsave";
        const auto bytes=[](const QString &name){QFile f(name);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};};
        const QByteArray primary=bytes(path), backup=bytes(path+".bak");
        store.activate(QString{},QString{},1);store.activate("checkpoint","1.0.0",1);
        int saves=0;game.onSave=[&]{++saves;store.set("coins",99);};
        check(lifecycle.checkpoint(store),"unattached session skips checkpoint");
        lifecycle.attach(&game,"checkpoint");
        check(lifecycle.checkpoint(store),"attached but not loaded skips checkpoint");
        game.onLoad=[&]{check(lifecycle.checkpoint(store),"checkpoint inside load skips");};
        lifecycle.load();check(lifecycle.checkpoint(store),"loaded but not started skips checkpoint");
        game.onStart=[&]{check(lifecycle.checkpoint(store),"checkpoint inside start skips");};
        lifecycle.start();
        check(saves==0&&bytes(path)==primary&&bytes(path+".bak")==backup,"incomplete startup never calls save hook or changes disk");
        check(lifecycle.checkpoint(store)&&saves==1,"initialized session checkpoints normally");
        GameSave reader(&paths);reader.activate("checkpoint","1.0.0",1);
        check(reader.load()&&reader.get("coins").toInt()==99,"normal checkpoint persists payload");
        lifecycle.close();lifecycle.unload();
        const QByteArray afterClose=bytes(path);
        check(lifecycle.checkpoint(store)&&bytes(path)==afterClose&&saves==1,"retired session cannot checkpoint");
        store.activate("first_run","1.0.0",1);lifecycle.attach(&game,"first_run");
        check(lifecycle.checkpoint(store)&&!store.hasStoredSlot("autosave"),"failed first launch creates no autosave");
        game.onLoad=nullptr;game.onStart=nullptr;
        lifecycle.load();lifecycle.start();
        check(lifecycle.checkpoint(store)&&store.hasStoredSlot("autosave"),"successful first launch creates autosave");
        game.onSave=[&]{lifecycle.unload();store.activate("replacement","1.0.0",1);};
        check(lifecycle.checkpoint(store)&&!store.hasStoredSlot("autosave"),"retired checkpoint cannot write replacement session");
    }
    {
        QTemporaryDir data;
        check(data.isValid(), "isolated delayed cleanup profile");
        AppPaths paths(data.path()+"/data", data.path()+"/cache");
        GameSave store(&paths);
        GameLifecycle lifecycle;
        LifecycleProbe replacement;
        QPointer<LifecycleProbe> old = new LifecycleProbe;
        int requests = 0, unloads = 0;
        QObject::connect(&lifecycle, &GameLifecycle::saveRequested, &app, [&] { ++requests; });
        QObject::connect(&lifecycle, &GameLifecycle::unloaded, &app, [&] { ++unloads; });
        store.activate("retiring", "1.0.0", 1);
        lifecycle.attach(old, "retiring");
        lifecycle.load();
        lifecycle.start();
        old->onSave = [&] {
            old->deleteLater();
            lifecycle.unload();
            store.activate("next", "1.0.0", 1);
            lifecycle.attach(&replacement, "next");
            lifecycle.load();
            lifecycle.start();
        };
        check(lifecycle.checkpoint(store) && old && unloads == 1 && requests == 0,
              "retired save skips notification before deferred deletion");
        QCoreApplication::sendPostedEvents(old.data(), QEvent::DeferredDelete);
        check(!old && lifecycle.gameId() == "next" && !store.hasStoredSlot("autosave"),
              "delayed destruction cannot clear or write the replacement");
        replacement.onSave = [&] { store.set("coins", 7); };
        check(lifecycle.checkpoint(store) && requests == 1 && store.load()
              && store.get("coins").toInt() == 7, "replacement saves once after cleanup");
        lifecycle.unload();
        lifecycle.unload();
        check(unloads == 2, "one unload notification per session");
    }
    {
        QTemporaryDir data;
        check(data.isValid(), "isolated recursive save profile");
        AppPaths paths(data.path()+"/data", data.path()+"/cache");
        GameSave store(&paths);
        GameLifecycle lifecycle;
        LifecycleProbe game, replacement;
        store.activate("nested", "1.0.0", 1);
        lifecycle.attach(&game, "nested");
        lifecycle.load();
        lifecycle.start();
        int hooks = 0, requests = 0, writes = 0;
        game.onSave = [&] {
            if (++hooks != 1) return;
            store.set("coins", 1);
            check(!lifecycle.checkpoint(store), "nested checkpoint cannot confirm unfinished save");
            check(!store.hasStoredSlot("autosave"), "partial progress never reaches disk");
            store.set("coins", 2);
        };
        const auto request = QObject::connect(&lifecycle, &GameLifecycle::saveRequested, &game, [&] {
            if (++requests == 1) lifecycle.save();
        });
        const auto written = QObject::connect(&store, &GameSave::saved, &game, [&] {
            if (++writes == 1)
                check(!lifecycle.checkpoint(store), "completion callback cannot repeat a checkpoint");
        });
        check(lifecycle.checkpoint(store), "outer checkpoint completes");
        check(hooks == 1 && requests == 1 && writes == 1, "one hook, notification and commit");
        check(store.load() && store.get("coins").toInt() == 2, "final progress is recoverable");
        QObject::disconnect(request);
        QObject::disconnect(written);
        game.onSave = [&] {
            lifecycle.unload();
            store.activate("another", "1.0.0", 1);
            lifecycle.attach(&replacement, "another");
            lifecycle.load();
            lifecycle.start();
            check(lifecycle.checkpoint(store), "replacement can checkpoint inside previous save");
        };
        replacement.onSave = [&] { store.set("coins", 3); };
        check(lifecycle.checkpoint(store) && store.load() && store.get("coins").toInt() == 3,
              "replacement progress survives outer return");
    }
    {
        QTemporaryDir data; AppPaths paths(data.path()+"/data",data.path()+"/cache");
        GameSave store(&paths); GameLifecycle lifecycle; LifecycleProbe game; AppController controller(nullptr);
        store.activate("disk_failure","1.0.0",1);
        store.set("coins",1); check(store.save(),"old progress saved");
        const QString file=paths.saves()+"/disk_failure/autosave.lmgsave";
        QFile original(file); check(original.open(QIODevice::ReadOnly),"read old progress");
        const QByteArray before=original.readAll(); original.close();
        check(QDir().mkdir(file+".bak"),"inject deterministic backup write failure");
        check(controller.openExternalSession("disk_failure",QUrl("qrc:/mods/disk_failure/Main.qml"),"1.0.0"),"open active session");
        lifecycle.attach(&game,"disk_failure"); lifecycle.load(); lifecycle.start();
        game.onSave=[&]{store.set("coins",2);};
        int denied=0,retired=0;
        controller.setCloseGuard([&]() -> QString {
            return lifecycle.checkpoint(store) ? QString{} : store.lastError();
        });
        QObject::connect(&controller,&AppController::closeBlocked,&app,[&](const QString &reason){if(!reason.isEmpty())++denied;});
        QObject::connect(&controller,&AppController::gameClosing,&app,[&]{lifecycle.close();lifecycle.unload();});
        QObject::connect(&controller,&AppController::gameRetiring,&app,[&]{++retired;});
        check(!lifecycle.checkpoint(store),"background failure reported");
        check(store.get("coins").toInt()==2&&lifecycle.gameId()=="disk_failure","background failure retains live progress");
        check(!controller.requestCloseGame(),"normal close rejected");
        check(denied==1&&retired==0&&controller.currentGameId()=="disk_failure","failed close leaves current session active");
        check(!controller.openExternalSession("other",QUrl("qrc:/mods/other/Main.qml"),"1.0.0"),"failed close blocks replacement");
        check(denied==2&&retired==0,"replacement does not retire failed session");
        QFile unchanged(file);check(unchanged.open(QIODevice::ReadOnly)&&unchanged.readAll()==before,"failed checkpoint preserves primary bytes");unchanged.close();
        check(QDir().rmdir(file+".bak"),"remove injected failure");
        check(controller.requestCloseGame()&&retired==1,"retry closes after durable checkpoint");
        GameSave reopened(&paths);reopened.activate("disk_failure","1.0.0",1);
        check(reopened.load()&&reopened.get("coins").toInt()==2,"retried close persists progress");
        check(controller.openExternalSession("discard",QUrl("qrc:/mods/discard/Main.qml"),"1.0.0"),"open discard fixture");
        controller.setCloseGuard([]{return QStringLiteral("disk full");});
        controller.discardAndCloseGame();check(controller.currentGameId()=="discard","discard requires failed close first");
        check(!controller.requestCloseGame(),"discard fixture close rejected");
        controller.discardAndCloseGame();check(controller.currentGameId().isEmpty()&&retired==2,"explicit discard retires");
        check(controller.openExternalSession("shutdown",QUrl("qrc:/mods/shutdown/Main.qml"),"1.0.0"),"open shutdown fixture");
        controller.shutdownGame();check(controller.currentGameId().isEmpty()&&retired==3,"forced shutdown best effort without interactive deadlock");
    }
    {
        QTemporaryDir data;
        check(data.isValid(), "isolated background profile");
        AppPaths paths(data.path()+"/data", data.path()+"/cache");
        GameSave store(&paths);
        GameLifecycle lifecycle;
        LifecycleProbe first, next;
        int saves = 0, backgrounds = 0, resumes = 0;
        next.onSave = [&] { ++saves; store.set("coins", 42); };
        next.onResume = [&] { ++resumes; };
        const auto start = [&](LifecycleProbe &game) {
            store.activate("same_game", "1.0.0", 1);
            lifecycle.attach(&game, "same_game");
            lifecycle.load();
            lifecycle.start();
        };
        QObject::connect(&lifecycle, &GameLifecycle::backgrounded, &app, [&] { ++backgrounds; });
        start(first);
        first.onPause = [&] { start(next); };
        check(lifecycle.suspendForBackground(store), "replacement cancels stale suspend");
        check(backgrounds == 0 && saves == 0 && !store.hasStoredSlot("autosave"),
              "pause replacement receives no stale background or save");
        first.onPause = nullptr;
        start(first);
        const auto replace = QObject::connect(&lifecycle, &GameLifecycle::backgrounded, &app,
                                               [&] { start(next); });
        check(lifecycle.suspendForBackground(store) && saves == 0 && !store.hasStoredSlot("autosave"),
              "background observer cannot checkpoint replacement");
        QObject::disconnect(replace);
        start(first);
        lifecycle.pause();
        const auto switchOnReturn = QObject::connect(&lifecycle, &GameLifecycle::foregrounded, &app,
                                                      [&] { start(next); lifecycle.pause(); });
        lifecycle.resumeFromBackground();
        check(resumes == 0, "foreground observer cannot resume a new paused session");
        QObject::disconnect(switchOnReturn);
        lifecycle.resumeFromBackground();
        check(resumes == 1, "current session resumes normally");
        saves = 0;
        check(lifecycle.suspendForBackground(store) && saves == 1 && store.load()
              && store.get("coins").toInt() == 42, "current session checkpoints normally");
    }
    qInfo()<<checks<<"lifecycle assertions,"<<failures<<"failures";return failures?1:0;
}
#include "test_lifecycle_reentrancy.moc"
