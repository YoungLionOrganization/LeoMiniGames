#include "core/AppPaths.h"
#include "core/GameProgressSession.h"
#include "core/GameLoggerFacade.h"
#include "core/Haptics.h"
#include "core/GameSimulationSession.h"
#include "core/SettingsManager.h"
#include "core/LegacySettingsFacade.h"
#include "core/GameSettingsSession.h"
#include "core/LegacyAudioFacade.h"
#include "core/LegacyLanguageFacade.h"
#include "core/LanguageManager.h"
#include "core/GameThemeFacade.h"
#include "core/ThemeManager.h"
#include "core/GameViewport.h"
#include "core/GameResources.h"
#include "core/GameI18n.h"
#include "core/GameRuntime.h"
#include "core/GameAudio.h"
#include "core/GameInputSession.h"
#include "core/GameLifecycleFacade.h"
#include "core/AppController.h"
#include "core/LegacyAppFacade.h"
#include "core/ExternalGameRuntime.h"
#include "core/GameSaveSession.h"
#include "core/GameLifecycle.h"
#include "core/PluginDiagnostics.h"
#include "core/RccPackageInspector.h"
#include <QTcpServer>
#include <QNetworkProxy>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonArray>
#include <QGuiApplication>
#include <QMetaMethod>
#include <QQuickItem>
#include <QJSEngine>
#include <QQmlEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QPointer>
#include <QDebug>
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
    auto *context = QQmlEngine::contextForObject(root.data());
    check(context != nullptr, "external root has a QML context");
    QPointer<LegacyAppFacade> sessionApp = qobject_cast<LegacyAppFacade *>(
        context->contextProperty("App").value<QObject *>());
    check(sessionApp && sessionApp != &facade && sessionApp->currentGameId()=="migration_v07",
          "engine receives a session-local App");
    check(root->property("coins").toInt()==8,"migrated state returned");check(root->property("parentAttached").toBool(),"parent attached before onCompleted");
    check(root->property("loads").toInt()==1,"one lifecycle load");
    check(QMetaObject::invokeMethod(root,"requestClose",Qt::DirectConnection),"close from running JS callback");
    check(controller.currentGameId().isEmpty(),"session closed");check(root && root->property("closes").toInt()==1,"close hook once without deleting executing root");
    check(sessionApp && sessionApp->currentGameId().isEmpty(), "App revoked before deferred teardown");
    check(root->property("saves").toInt()==1,"save hook once");
    QCoreApplication::processEvents();check(!root,"root retired after callback");
    GameSave reopened(&paths);reopened.activate("migration_v07","1.0.0",2);check(reopened.load(),"migrated file reopens");check(reopened.get("coins").toInt()==8,"saved migrated payload");
    check(diagnostics.lastError().isEmpty(),"no QML errors");RccPackageInspector::unmount(file,inspection);
    SettingsManager settings(data.filePath("settings.ini"));
    GameSettings gameSettings(&settings); LegacySettingsFacade legacySettings(&settings); LegacyAudioFacade legacyAudio(nullptr);
    LanguageManager language(&settings); LegacyLanguageFacade legacyLanguage(&language);
    GameViewport viewport;
    ThemeManager themeManager(&paths);
    GameThemeFacade theme(&themeManager); GameResources resources; GameRuntime gameRuntime;
    GameInput gameInput;
    GameI18n translations;
    GameStats stats(&paths);
    Achievements achievements(&paths);
    GameEvents events;
    GameClock clock;
    GameLoggerFacade logger(&diagnostics);
    QList<int> vibrations;
    Haptics haptics(nullptr, [&](int ms) { vibrations.append(ms); });
    GameRandom random;
    GameAudio gameAudio(nullptr,&settings); GameLifecycleFacade legacyLifecycle(&lifecycle);
    runtime.setServices({{"GameSave",&save},{"App",&facade},{"Settings",&legacySettings},{"GameSettings",&gameSettings},{"Audio",&legacyAudio},{"Lang",&legacyLanguage},{"GameI18n",&translations},{"GameTheme",&theme},{"Viewport",&viewport},{"ThemeRuntime",&theme},{"GameAudio",&gameAudio},{"GameInput",&gameInput},{"GameEvents",&events},{"GameLogger",&logger},{"Haptics",&haptics},{"GameClock",&clock},{"GameRandom",&random},{"GameStats",&stats},{"Achievements",&achievements},{"Lifecycle",&legacyLifecycle},{"GameRuntime",&gameRuntime},{"GameResources",&resources}});
    for (const QString &fixture : {QStringLiteral("v0_5_canonical"),QStringLiteral("v0_5_legacy_prefix"),QStringLiteral("v0_6_services"),QStringLiteral("v0_7_modern")}) {
        const QString package=QString::fromLocal8Bit(argv[1])+QLatin1Char('/')+fixture+QStringLiteral(".rcc");
        const auto inspected=RccPackageInspector::inspect(package); check(inspected.valid,"legacy inspection");
        check(RccPackageInspector::mount(package,inspected),"legacy mount");
        const QString id=inspected.packageId;
        diagnostics.activate(id,"fixture","ExternalRcc"); legacySettings.activate(id);gameSettings.activate(id);legacyAudio.activate(id);gameAudio.activate(id,true);resources.activate(id);
        translations.activate(id, "en", {"en", "tr"});
        stats.activate(id);
        achievements.activate(id);
        save.activate(id,"fixture",inspected.manifest.value(QStringLiteral("save_version")).toInt(1));
        const QUrl entry(QStringLiteral("qrc:/mods/%1/%2").arg(id,inspected.entryPath));
        controller.openExternalSession(id,entry,"fixture");
        check(runtime.load(&container,entry,id,false),"legacy QML creation");check(diagnostics.lastError().isEmpty(),"legacy services without QML errors");
        auto *scope = QQmlEngine::contextForObject(runtime.item());
        if (fixture == QStringLiteral("v0_7_modern")) {
            check(entry == QUrl("qrc:/mods/modern_v07_fixture/Main.qml"), "modern entry selected");
            check(scope != nullptr, "modern QML context");
            auto *api = qobject_cast<GameRuntime *>(scope->contextProperty("GameRuntime").value<QObject *>());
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
        auto *legacy = qobject_cast<LegacySettingsFacade *>(scope->contextProperty("Settings").value<QObject *>());
        auto *modern = qobject_cast<GameSettingsSession *>(scope->contextProperty("GameSettings").value<QObject *>());
        check(legacy && modern, "both settings services available");
        modern->setValue("live", 42);
        check(gameSettings.value("live").toInt()==42, "active writes use host storage");
        auto *legacyMixer = scope->contextProperty("Audio").value<QObject *>();
        auto *audio = scope->contextProperty("GameAudio").value<QObject *>();
        check(audio && audio != &gameAudio, "modern mixer isolated");
        auto *input = scope->contextProperty("GameInput").value<QObject *>();
        auto *sessionInput = qobject_cast<GameInputSession *>(input);
        check(sessionInput, "engine owns input facade");
        int presses = 0;
        QObject listener;
        QObject::connect(sessionInput, &GameInputSession::actionPressed, &listener,
                         [&](const QString &, qreal) { ++presses; });
        check(QMetaObject::invokeMethod(input, "press", Qt::DirectConnection,
            Q_ARG(QString, "jump")), "active press accepted");
        check(gameInput.isPressed("jump"), "active press reaches host");
        check(presses == 1, "active session receives host event once");
        check(QMetaObject::invokeMethod(input, "reset", Qt::QueuedConnection), "queue old reset");
        check(QMetaObject::invokeMethod(input, "press", Qt::QueuedConnection,
            Q_ARG(QString, "jump")), "queue old press");
        const auto checkApi = [&](QObject *service, const QMetaObject &api) {
            for (int i = api.methodOffset(); i < api.methodCount(); ++i) {
                const auto method = api.method(i);
                const int index = service->metaObject()->indexOfMethod(method.methodSignature().constData());
                check(index >= 0 && service->metaObject()->method(index).returnMetaType() == method.returnMetaType(),
                      "session preserves invokables and signals");
            }
        };
        checkApi(audio, GameAudio::staticMetaObject);
        checkApi(input, GameInput::staticMetaObject);
        checkApi(modern, GameSettings::staticMetaObject);
        int updates = 0;
        QObject::connect(modern, &GameSettingsSession::valueChanged, &listener,
                         [&](const QString &, const QVariant &) { ++updates; });
        gameSettings.setValue("difficulty", "hard");
        check(updates == 1, "host setting changes reach the active game");
        auto *screen = scope->contextProperty("Viewport").value<QObject *>();
        auto *styles = qobject_cast<GameThemeFacade *>(scope->contextProperty("GameTheme").value<QObject *>());
        auto *life = qobject_cast<GameLifecycleFacade *>(scope->contextProperty("Lifecycle").value<QObject *>());
        check(screen && styles && life && life->gameId() == id, "active presentation services");
        check(styles == scope->contextProperty("ThemeRuntime").value<QObject *>(), "theme aliases identical");
        checkApi(screen, GameViewport::staticMetaObject);
        auto *compat = qobject_cast<GameRuntime *>(scope->contextProperty("GameRuntime").value<QObject *>());
        check(compat && compat != &gameRuntime && compat->capabilities() == gameRuntime.capabilities(),
              "runtime metadata remains compatible");
        viewport.update(640, 480);
        check(screen->property("safeWidth").toReal() == 640, "host dimensions visible");
        check(QMetaObject::invokeMethod(screen, "update", Qt::QueuedConnection,
                  Q_ARG(qreal, 70.0), Q_ARG(qreal, 50.0))
              && QMetaObject::invokeMethod(styles, "applyTheme", Qt::QueuedConnection, Q_ARG(QString, "late-missing"))
              && QMetaObject::invokeMethod(life, "unload", Qt::QueuedConnection), "queue stale display and unload");
        auto *files = qobject_cast<GameResources *>(scope->contextProperty("GameResources").value<QObject *>());
        auto *lang = qobject_cast<LegacyLanguageFacade *>(scope->contextProperty("Lang").value<QObject *>());
        auto *locales = scope->contextProperty("GameI18n").value<QObject *>();
        check(files && lang && locales, "resource and language services available");
        checkApi(locales, GameI18n::staticMetaObject);
        check(files->gameId() == id && files->url("Main.qml").path().startsWith("/mods/" + id + "/"),
              "active resource scope");
        lang->setLanguage("tr");
        check(language.language() == "tr" && locales->setProperty("language", "tr")
              && translations.language() == "tr", "active language selection");
        check(QMetaObject::invokeMethod(lang, "setLanguage", Qt::QueuedConnection, Q_ARG(QString, "de"))
              && QMetaObject::invokeMethod(locales, "setLanguage", Qt::QueuedConnection, Q_ARG(QString, "de")),
              "queue old language changes");
        auto *log = qobject_cast<GameLoggerFacade *>(scope->contextProperty("GameLogger").value<QObject *>());
        auto *feedback = qobject_cast<Haptics *>(scope->contextProperty("Haptics").value<QObject *>());
        check(log && feedback, "logging and feedback available");
        vibrations.clear();
        feedback->light();
        feedback->pulse("medium");
        check(vibrations == QList<int>{16, 28}, "active vibration durations");
        log->log("error", "live");
        check(log->lastError() == "live" && diagnostics.lastError() == "live", "active logger linked");
        check(QMetaObject::invokeMethod(feedback, "heavy", Qt::QueuedConnection)
              && QMetaObject::invokeMethod(log, "log", Qt::QueuedConnection,
                  Q_ARG(QString, "error"), Q_ARG(QString, "stale")), "queue feedback and log");
        auto *timer = scope->contextProperty("GameClock").value<QObject *>();
        auto *rng = scope->contextProperty("GameRandom").value<QObject *>();
        auto *sessionRng = qobject_cast<GameRandomSession *>(rng);
        check(timer && sessionRng, "clock and random available");
        checkApi(timer, GameClock::staticMetaObject);
        checkApi(rng, GameRandom::staticMetaObject);
        check(timer->setProperty("timeScale", 2.0) && clock.timeScale() == 2.0,
              "active time scale reaches host");
        check(rng->setProperty("state", QStringLiteral("a1")) && random.state() == "a1",
              "active state reaches host generator");
        GameRandom reference;
        reference.setState("a1");
        const QVariantList cards{1, 2, 3, 4, 5};
        check(sessionRng->shuffled(cards) == reference.shuffled(cards) && random.state() == reference.state(),
              "active shuffle preserves host sequence");
        check(QMetaObject::invokeMethod(timer, "pause", Qt::QueuedConnection) &&
              QMetaObject::invokeMethod(rng, "seed", Qt::QueuedConnection, Q_ARG(QString, "late")),
              "queue previous clock pause and seed");
        auto *metrics = scope->contextProperty("GameStats").value<QObject *>();
        auto *awards = scope->contextProperty("Achievements").value<QObject *>();
        auto *bus = scope->contextProperty("GameEvents").value<QObject *>();
        check(metrics && awards && bus, "progress services available");
        checkApi(metrics, GameStats::staticMetaObject);
        checkApi(awards, Achievements::staticMetaObject);
        checkApi(bus, GameEvents::staticMetaObject);
        int eventCount = 0;
        int received = 0;
        auto *sessionBus = qobject_cast<GameEventsSession *>(bus);
        check(sessionBus, "session-local event bus");
        QObject::connect(sessionBus, &GameEventsSession::eventEmitted, &listener,
                         [&](const QString &, const QVariant &) { ++received; });
        QObject::connect(&events, &GameEvents::eventEmitted, &listener,
                         [&](const QString &, const QVariant &) { ++eventCount; });
        check(QMetaObject::invokeMethod(bus, "emitEvent", Qt::DirectConnection, Q_ARG(QString, "live"))
              && eventCount == 1 && received == 1, "active event delivered once");
        check(QMetaObject::invokeMethod(metrics, "increment", Qt::DirectConnection, Q_ARG(QString, "wins"))
              && stats.counter("wins") == 1, "active score recorded");
        check(QMetaObject::invokeMethod(awards, "unlock", Qt::DirectConnection, Q_ARG(QString, "first"))
              && achievements.isUnlocked("first"), "active award recorded");
        check(QMetaObject::invokeMethod(bus, "emitEvent", Qt::QueuedConnection, Q_ARG(QString, "late"))
              && QMetaObject::invokeMethod(metrics, "increment", Qt::QueuedConnection, Q_ARG(QString, "wins"))
              && QMetaObject::invokeMethod(awards, "unlock", Qt::QueuedConnection, Q_ARG(QString, "first")),
              "queue retired event and progress");
        auto *storage = scope->contextProperty("GameSave").value<QObject *>();
        auto *sessionSave = qobject_cast<GameSaveSession *>(storage);
        check(sessionSave && sessionSave->gameId() == id, "active save service bound to game");
        checkApi(storage, GameSave::staticMetaObject);
        check(QMetaObject::invokeMethod(storage, "set", Qt::QueuedConnection,
            Q_ARG(QString, "coins"), Q_ARG(QVariant, QVariant(0))), "queue previous game write");
        check(QMetaObject::invokeMethod(audio, "setVolume", Qt::DirectConnection,
            Q_ARG(QString, "music"), Q_ARG(qreal, 0.5)), "active audio control");
        check(gameAudio.volume("music") == 0.5, "active control reaches host mixer");
        check(QMetaObject::invokeMethod(audio, "setVolume", Qt::QueuedConnection,
            Q_ARG(QString, "music"), Q_ARG(qreal, 0.0)), "queue volume change");
        int delivered = 0;
        const bool sound = settings.soundEnabled();
        QMetaObject::invokeMethod(legacy, [legacy, sound, &delivered] {
            ++delivered;
            legacy->setValue("stale", 1);
            legacy->setSoundEnabled(!sound);
        }, Qt::QueuedConnection);
        QMetaObject::invokeMethod(modern, [modern, &delivered] { ++delivered; modern->clear(); }, Qt::QueuedConnection);
        QString replacementState;
        QObject::connect(sessionRng, &GameRandomSession::stateChanged, &listener, [&] {
            controller.closeGame();
            clock.reset();
            random.seed("replacement");
            replacementState = random.state();
        }, Qt::SingleShotConnection);
        sessionRng->shuffled(cards);
        check(!replacementState.isEmpty() && random.state() == replacementState,
              "closing during shuffle stops all further draws");
        timer->setProperty("timeScale", 3.0);
        rng->setProperty("state", QStringLiteral("b2"));
        check(clock.timeScale() == 1.0 && timer->property("timeScale").toDouble() == 0.0,
              "retired scale write and read isolated");
        check(random.state() == replacementState && sessionRng->state().isEmpty(),
              "retired random state inaccessible");
        int logNotifications = 0;
        QObject::connect(log, &GameLoggerFacade::lastErrorChanged, &listener, [&] { ++logNotifications; });
        diagnostics.activate("replacement", "1", "ExternalRcc");
        diagnostics.log("error", "replacement");
        check(logNotifications == 0 && log->lastError().isEmpty(), "retired logger hides new errors");
        check(!feedback->available(), "retired feedback unavailable");
        feedback->pulse("light");
        QObject replacement;
        lifecycle.attach(&replacement, "replacement");
        viewport.update(800, 600);
        themeManager.applyTheme("current-missing");
        const auto currentError = themeManager.lastError();
        check(!currentError.isEmpty() && styles->lastError().isEmpty(), "retired theme facade detached");
        check(!screen->property("valid").toBool() && life->gameId().isEmpty(), "retired display and game hidden");
        resources.activate("locale_fixture");
        translations.activate("locale_fixture", "en", {"en"});
        translations.setLanguage("en");
        language.setLanguage("en");
        QString result;
        check(QMetaObject::invokeMethod(locales, "text", Qt::DirectConnection, Q_RETURN_ARG(QString, result),
              Q_ARG(QString, "default"), Q_ARG(QString, "fallback")), "read through retired translations");
        const auto staleUrl = files->url("i18n/en.json");
        check(!files->exists("i18n/en.json") && resources.exists("i18n/en.json"), "retired file lookup isolated");
        check(locales->property("gameId").toString().isEmpty() && lang->availableLanguages().isEmpty(),
              "retired language metadata hidden");
        stats.activate("replacement");
        achievements.activate("replacement");
        events.emitEvent("replacement");
        check(received == 1, "retired listener disconnected");
        check(metrics->property("gameId").toString().isEmpty() && awards->property("gameId").toString().isEmpty(),
              "retired progress services hide the next game");
        GameStats persistedStats(&paths);
        Achievements persistedAwards(&paths);
        persistedStats.activate(id);
        persistedAwards.activate(id);
        check(persistedStats.counter("wins") == 1 && persistedAwards.isUnlocked("first"),
              "active progress survives reopening");
        save.activate("replacement", "1", 1);
        save.set("coins", 9);
        check(sessionSave->gameId().isEmpty(), "retired save hides replacement identity");
        check(sessionSave->get("coins", -1).toInt() == -1, "retired save returns fallback");
        check(!sessionSave->forceSave("stale") && !save.hasStoredSlot("stale"),
              "retired save cannot create a slot");
        legacySettings.activate("replacement");
        gameSettings.activate("replacement");
        gameSettings.setValue("preserve", 7);
        check(updates == 1, "host changes stop at retirement");
        gameAudio.activate("replacement", true);
        gameAudio.setVolume("music", 0.75);
        gameInput.reset();
        gameInput.press("run");
        check(presses == 1, "retired session no longer receives host events");
        check(!sessionInput->isPressed("run"), "retired session cannot read replacement input");
        QCoreApplication::processEvents();
        check(viewport.safeWidth() == 800, "retired dimensions ignored");
        check(themeManager.lastError() == currentError, "retired theme selection ignored");
        check(lifecycle.gameId() == "replacement", "retired unload ignored");
        lifecycle.unload();
        check(staleUrl.isEmpty(), "retired resource path hidden");
        check(result == "fallback" && translations.text("default") == "english", "replacement translation isolated");
        check(translations.language() == "en" && language.language() == "en", "retired language changes ignored");
        check(vibrations.size() == 2, "retired feedback ignored");
        check(diagnostics.lastError() == "replacement", "retired log ignored");
        check(!clock.paused(), "retired pause ignored");
        check(random.state() == replacementState, "retired seed ignored");
        check(eventCount == 2, "retired event suppressed");
        check(stats.counter("wins") == 0, "retired win ignored");
        check(!achievements.isUnlocked("first"), "retired unlock ignored");
        check(save.get("coins").toInt() == 9, "retired write cannot change replacement save");
        check(gameInput.isPressed("run"), "retired reset cannot release replacement input");
        check(!gameInput.isPressed("jump"), "retired press cannot inject replacement input");
        check(gameAudio.volume("music") == 0.75, "retired volume change rejected");
        check(legacyMixer && legacyMixer != &legacyAudio, "legacy audio isolated");
        check(delivered == 2, "both queued callbacks ran");
        check(settings.soundEnabled() == sound, "retired global preference rejected");
        check(!legacySettings.contains("stale"), "retired legacy write rejected");
        check(gameSettings.value("preserve").toInt()==7, "retired modern clear rejected");
        RccPackageInspector::unmount(package,inspected);
    }
    const QString modernFile=QString::fromLocal8Bit(argv[1])+"/v0_7_modern.rcc";
    const auto modernInspection=RccPackageInspector::inspect(modernFile);
    check(RccPackageInspector::mount(modernFile,modernInspection),"mount reentry fixture");
    const QUrl modernUrl("qrc:/mods/modern_v07_fixture/Main.qml");
    save.activate("modern_v07_fixture","fixture",1);
    {
        // A loopback listener keeps the request pending without a remote server or certificate.
        QTcpServer endpoint;
        check(endpoint.listen(QHostAddress::LocalHost), "local endpoint");
        const QNetworkRequest request(QUrl(QStringLiteral("https://127.0.0.1:%1/").arg(endpoint.serverPort())));
        auto managerForGame = [&]() {
            auto *engine = qmlEngine(runtime.item());
            check(engine, "engine available");
            auto *manager = engine->networkAccessManager();
            manager->setProxy(QNetworkProxy::NoProxy);
            return manager;
        };
        gameSettings.activate("modern_v07_fixture");
        check(runtime.load(&container, modernUrl, "modern_v07_fixture", true), "network enabled");
        QPointer<QNetworkAccessManager> old = managerForGame();
        QPointer<QNetworkReply> pending = old->get(request);
        check(!pending->isFinished() && pending->error() == QNetworkReply::NoError, "request pending");
        auto *oldSettings = qobject_cast<GameSettingsSession *>(
            QQmlEngine::contextForObject(runtime.item())->contextProperty("GameSettings").value<QObject *>());
        check(oldSettings, "network callback uses session settings");
        gameSettings.setValue("flag", 8);
        int finished = 0;
        QObject::connect(pending, &QNetworkReply::finished, &endpoint, [&] {
            ++finished;
            oldSettings->clear();
        });
        check(runtime.load(&container, modernUrl, "modern_v07_fixture", false), "replace without network permission");
        check(finished == 1 && pending && pending->isFinished()
              && pending->error() == QNetworkReply::OperationCanceledError, "unload cancels exactly once");
        check(gameSettings.value("flag").toInt() == 8, "cancellation sees retired settings");
        check(old && old->get(request)->error() == QNetworkReply::ContentAccessDenied, "old manager revoked immediately");
        QPointer<QNetworkAccessManager> denied = managerForGame();
        check(denied != old && denied->get(request)->error() == QNetworkReply::ContentAccessDenied,
              "replacement does not inherit permission");
        check(runtime.load(&container, modernUrl, "modern_v07_fixture", true), "reopen with network permission");
        check(denied && denied->get(request)->error() == QNetworkReply::ContentAccessDenied, "no permission gained by prior engine");
        auto *fresh = managerForGame()->get(request);
        check(fresh->error() == QNetworkReply::NoError, "fresh permission independent");
        runtime.unload();
        check(fresh->error() == QNetworkReply::OperationCanceledError, "fresh request also cancelled");
        QCoreApplication::processEvents();
        check(!old && !denied && !pending && finished == 1, "retired managers and replies destroyed");
    }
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
