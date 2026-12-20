// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include <QGuiApplication>
#include <QHash>
#include <QCoreApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QSslSocket>
#include <QTimer>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQmlError>
#include <QImage>
#include <QDir>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QSettings>
#include <cstdio>
#include <memory>
#include <QtPlugin>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

#include "core/Achievements.h"
#include "core/AppController.h"
#include "core/AppPaths.h"
#include "core/StorageLock.h"
#include "core/AudioManager.h"
#include "core/BackNavigation.h"
#include "core/GameAudio.h"
#include "core/DeveloperManager.h"
#include "core/ExternalGameRuntime.h"
#include "core/GameLifecycleFacade.h"
#include "core/GameResources.h"
#include "core/GameRuntime.h"
#include "core/GameThemeFacade.h"
#include "core/LegacyLanguageFacade.h"
#include "core/LegacyAudioFacade.h"
#include "core/LegacyAppFacade.h"
#include "core/GameLoggerFacade.h"
#include "core/LegacySettingsFacade.h"
#include "core/GameI18n.h"
#include "core/GameInput.h"
#include "core/GameRandom.h"
#include "core/GameEvents.h"
#include "core/GameClock.h"
#include "core/GameLifecycle.h"
#include "core/GameRegistry.h"
#include "core/GameSave.h"
#include "core/BuiltinGame.h"
#include "core/TlsRuntime.h"
#include "core/GameSettings.h"
#include "core/GameStats.h"
#include "core/GameViewport.h"
#include "core/Haptics.h"
#include "core/LanguageManager.h"
#include "core/ModFilterProxyModel.h"
#include "core/ModManager.h"
#include "core/PackageDownloadQueue.h"
#include "core/PluginDiagnostics.h"
#include "core/PluginManager.h"
#include "core/SettingsManager.h"
#include "core/ThemeManager.h"
#include "core/ThemeCatalogManager.h"
#include "core/ThemeInstalledModel.h"
#include "core/UpdateService.h"
#include "core/ThemeFilterProxyModel.h"
#include "core/RuntimeChecks.h"

Q_IMPORT_PLUGIN(XoxPlugin)
Q_IMPORT_PLUGIN(BlackjackPlugin)
Q_IMPORT_PLUGIN(MinesweeperPlugin)
Q_IMPORT_PLUGIN(TwentyFortyEightPlugin)
Q_IMPORT_PLUGIN(MemoryMatchPlugin)
Q_IMPORT_PLUGIN(ReactionTapPlugin)

int main(int argc, char *argv[])
{
#ifdef Q_OS_ANDROID
    qputenv("ANDROID_OPENSSL_SUFFIX", "_3");
#endif
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("YoungLion"));
    app.setOrganizationDomain(QStringLiteral("xyz.younglion.leominigames"));
    app.setApplicationName(QStringLiteral("LeoMiniGames"));
    app.setApplicationVersion(QStringLiteral("0.7.5"));
    app.setApplicationDisplayName(QStringLiteral("LeoMiniGames"));
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    app.setDesktopFileName(QStringLiteral("xyz.younglion.leominigames"));
#endif
    TlsRuntime::initialize();
    bool tlsSmokeTest = app.arguments().contains(QStringLiteral("--tls-smoke-test"));
#ifdef Q_OS_ANDROID
    // Qt ignores applicationArguments intent extras in Release APKs.
    // This fixed diagnostic performs the same certificate-validated request.
    if (QNativeInterface::QAndroidApplication::isActivityContext()) {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        const QJniObject intent = activity.callObjectMethod("getIntent", "()Landroid/content/Intent;");
        const auto key = QJniObject::fromString(QStringLiteral("xyz.younglion.leominigames.tlsSmokeTest"));
        tlsSmokeTest = tlsSmokeTest || (intent.isValid() && intent.callMethod<jboolean>(
            "getBooleanExtra", "(Ljava/lang/String;Z)Z", key.object<jstring>(), JNI_FALSE));
    }
#endif
    if (tlsSmokeTest) return TlsRuntime::probe();
    if (app.arguments().contains(QStringLiteral("--audio-smoke-test"))) return RuntimeChecks::audio();
    const bool smokeTest = app.arguments().contains(QStringLiteral("--smoke-test"));
    std::unique_ptr<QTemporaryDir> smokeDirectory;
    if (smokeTest) {
        smokeDirectory = std::make_unique<QTemporaryDir>();
        if (!smokeDirectory->isValid()) { qCritical("Smoke: cannot create isolated storage"); return 1; }
        QStandardPaths::setTestModeEnabled(true);
        app.setApplicationName(QStringLiteral("LeoMiniGamesSmoke-%1").arg(QDir(smokeDirectory->path()).dirName()));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, smokeDirectory->path() + QStringLiteral("/config"));
    }
    app.setWindowIcon(QIcon(QStringLiteral(":/branding/leominigames_icon.png")));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    AppPaths paths(smokeTest ? smokeDirectory->path() + QStringLiteral("/data") : QString{},
                   smokeTest ? smokeDirectory->path() + QStringLiteral("/cache") : QString{});
    // Hold the lock until every storage-owning service has been destroyed.
    StorageLock storageLock(paths.appData());
    if (!storageLock.acquire()) {
        qCritical().noquote() << QObject::tr("LeoMiniGames cannot acquire exclusive storage access. Close the other instance or check data-directory permissions.") << storageLock.error();
        return 9;
    }
    QString smokeModId;
    if (smokeTest && !qEnvironmentVariableIsEmpty("LMG_SMOKE_MOD_RCC")) {
        QString error;
        if (!RuntimeChecks::stageMod(qEnvironmentVariable("LMG_SMOKE_MOD_RCC"), paths.mods(), &smokeModId, &error)) {
            qCritical().noquote() << "Smoke RCC:" << error; return 8;
        }
    }
    SettingsManager settings;
    UpdateService updates(&settings);
    ThemeManager theme(&paths);
    auto downloads = std::make_shared<PackageDownloadQueue>();
    ThemeCatalogManager themeCatalog(&paths, &settings, &theme, nullptr, nullptr, downloads);
    ThemeInstalledModel themeInstalledModel(&theme, &themeCatalog);
    ThemeFilterProxyModel themeExplore;
    themeExplore.setSourceModel(&themeCatalog);
    themeExplore.setSortMode(QStringLiteral("updated"));
    ThemeFilterProxyModel themeInstalled;
    themeInstalled.setSourceModel(&themeInstalledModel);
    themeInstalled.setSortMode(QStringLiteral("active"));
    AudioManager audio(&settings);
    PluginManager plugins(&paths);
    LanguageManager language(&settings);
    ModManager mods(&paths, &settings, nullptr, nullptr, downloads);
    GameRegistry registry(&plugins, &mods);
    AppController controller(&registry);
    BackNavigation backNavigation;

    GameSettings gameSettings(&settings);
    GameSave gameSave(&paths);
    GameInput gameInput;
    GameRandom gameRandom;
    GameEvents gameEvents;
    GameClock gameClock;
    GameViewport viewport;
    GameLifecycle lifecycle;
    GameLifecycleFacade lifecycleFacade(&lifecycle);
    GameI18n gameI18n;
    GameStats gameStats(&paths);
    Achievements achievements(&paths);
    GameAudio gameAudio(&audio, &settings);
    Haptics haptics;
    PluginDiagnostics diagnostics;
    GameRuntime gameRuntime;
    GameResources gameResources;
    GameThemeFacade gameTheme(&theme);
    LegacySettingsFacade legacySettings(&settings);
    LegacyLanguageFacade legacyLanguage(&language);
    LegacyAudioFacade legacyAudio(&audio);
    LegacyAppFacade legacyApp(&controller);
    GameLoggerFacade gameLogger(&diagnostics);
    DeveloperManager developer(&paths, &registry, &diagnostics);
    ExternalGameRuntime externalRuntime(&diagnostics);

    QHash<QString, QObject *> externalServices;
    externalServices.insert(QStringLiteral("App"), &legacyApp);
    externalServices.insert(QStringLiteral("Settings"), &legacySettings);
    externalServices.insert(QStringLiteral("Lang"), &legacyLanguage);
    externalServices.insert(QStringLiteral("Audio"), &legacyAudio);
    externalServices.insert(QStringLiteral("GameSettings"), &gameSettings);
    externalServices.insert(QStringLiteral("GameSave"), &gameSave);
    externalServices.insert(QStringLiteral("GameInput"), &gameInput);
    externalServices.insert(QStringLiteral("GameRandom"), &gameRandom);
    externalServices.insert(QStringLiteral("GameEvents"), &gameEvents);
    externalServices.insert(QStringLiteral("GameClock"), &gameClock);
    externalServices.insert(QStringLiteral("GameTheme"), &gameTheme);
    externalServices.insert(QStringLiteral("ThemeRuntime"), &gameTheme);
    externalServices.insert(QStringLiteral("Viewport"), &viewport);
    externalServices.insert(QStringLiteral("Lifecycle"), &lifecycleFacade);
    externalServices.insert(QStringLiteral("GameI18n"), &gameI18n);
    externalServices.insert(QStringLiteral("GameStats"), &gameStats);
    externalServices.insert(QStringLiteral("Achievements"), &achievements);
    externalServices.insert(QStringLiteral("GameAudio"), &gameAudio);
    externalServices.insert(QStringLiteral("Haptics"), &haptics);
    externalServices.insert(QStringLiteral("GameLogger"), &gameLogger);
    externalServices.insert(QStringLiteral("GameRuntime"), &gameRuntime);
    externalServices.insert(QStringLiteral("GameResources"), &gameResources);
    externalRuntime.setServices(externalServices);

    ModFilterProxyModel modsExplore;
    modsExplore.setSourceModel(&mods);
    modsExplore.setMode(QStringLiteral("catalog"));
    modsExplore.setSortMode(QStringLiteral("updated"));
    ModFilterProxyModel modsInstalled;
    modsInstalled.setSourceModel(&mods);
    modsInstalled.setMode(QStringLiteral("installed"));
    modsInstalled.setSortMode(QStringLiteral("name"));

    bool smokeQmlWarnings = false;
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&smokeQmlWarnings](const QList<QQmlError> &errors) { if (!errors.isEmpty()) smokeQmlWarnings = true; });
    gameSave.setEngine(&engine);
    diagnostics.attach(&engine);
    language.setEngine(&engine);
    language.restore();
    gameI18n.setLanguage(language.language());

    QObject::connect(&language, &LanguageManager::languageChanged, &gameI18n, [&language, &gameI18n] {
        gameI18n.setLanguage(language.language());
    });
    QObject::connect(&controller, &AppController::gameOpened, &app, [&] {
        const QString id = controller.currentGameId();
        mods.setActiveGameId(id);
        const QString version = controller.currentGameVersion();
        const QString source = controller.currentGameSource();
        const bool external = source == QStringLiteral("ExternalRcc");
        const bool developerRcc = source == QStringLiteral("DeveloperRcc");
        legacySettings.activate(id);
        legacyAudio.activate(id);
        gameAudio.activate(id, external || developerRcc);
        gameSettings.activate(id, developerRcc ? developer.settingsSchemaFor(id) : (external ? mods.settingsSchemaFor(id) : QVariantMap{}));
        gameSave.setEngine(&engine);
        gameSave.activate(id, version, developerRcc ? developer.saveVersionFor(id) : (external ? mods.saveVersionFor(id) : registry.saveVersionFor(id)));
        if (auto *builtin = qobject_cast<BuiltinGame *>(controller.currentGame())) builtin->setSaveService(&gameSave);
        gameI18n.activate(id, developerRcc ? developer.defaultLocaleFor(id) : (external ? mods.defaultLocaleFor(id) : QStringLiteral("en")), developerRcc ? developer.localesFor(id) : (external ? mods.localesFor(id) : QStringList{}));
        gameResources.activate(id);
        gameStats.activate(id);
        achievements.activate(id);
        diagnostics.activate(id, version, source);
        gameInput.reset();
    });
    developer.setPackageCloseGuard([&controller](const QString &id) {
        return controller.currentGameId() != id || controller.requestCloseGame();
    });
    QObject::connect(&developer, &DeveloperManager::launchRequested, &controller, [&controller](const QString &id, const QUrl &url, const QString &version) { controller.openExternalSession(id, url, version); });
    QObject::connect(&gameSave, &GameSave::lastErrorChanged, &diagnostics, [&] { if (!gameSave.lastError().isEmpty()) diagnostics.log(QStringLiteral("save"), gameSave.lastError(), QStringLiteral("GameSave"), 0); });
    QObject::connect(&gameAudio, &GameAudio::audioError, &diagnostics, [&diagnostics](const QString &message, const QString &source) { diagnostics.log(QStringLiteral("audio"), message, source, 0); });
    QObject::connect(&theme, &ThemeManager::errorOccurred, &diagnostics, [&diagnostics](const QString &message) { diagnostics.log(QStringLiteral("theme"), message, QStringLiteral("ThemeManager"), 0); });

    QObject::connect(&lifecycle, &GameLifecycle::started, &gameStats, &GameStats::startSession);
    QObject::connect(&lifecycle, &GameLifecycle::paused, &gameStats, &GameStats::pauseSession);
    QObject::connect(&lifecycle, &GameLifecycle::resumed, &gameStats, &GameStats::resumeSession);
    QObject::connect(&lifecycle, &GameLifecycle::backgrounded, &gameStats, &GameStats::backgroundSession);
    QObject::connect(&lifecycle, &GameLifecycle::foregrounded, &gameStats, &GameStats::foregroundSession);
    QObject::connect(&lifecycle, &GameLifecycle::started, &gameClock, &GameClock::reset);
    QObject::connect(&lifecycle, &GameLifecycle::paused, &gameClock, &GameClock::pause);
    QObject::connect(&lifecycle, &GameLifecycle::resumed, &gameClock, &GameClock::resume);
    QObject::connect(&lifecycle, &GameLifecycle::paused, &gameAudio, &GameAudio::pauseAll);
    QObject::connect(&lifecycle, &GameLifecycle::resumed, &gameAudio, &GameAudio::resumeAll);
    QObject::connect(&lifecycle, &GameLifecycle::closed, &gameStats, &GameStats::endSession);
    controller.setCloseGuard([&]() -> QString {
        if (lifecycle.checkpoint(gameSave)) return QString{};
        return gameSave.lastError().isEmpty() ? QObject::tr("Could not save game progress.") : gameSave.lastError();
    });
    QObject::connect(&controller, &AppController::gameClosing, &app, [&] {
        gameInput.setFocusRoot(nullptr);
        lifecycle.close();
        lifecycle.unload();
        audio.releasePrefix(QStringLiteral("qrc:/mods/%1/").arg(controller.currentGameId()));
    });
    QObject::connect(&controller, &AppController::gameClosed, &app, [&] {
        mods.setActiveGameId(QString{});
        gameStats.activate(QString{});
        gameInput.reset();
        gameAudio.stopMusic();
        externalRuntime.unload();
        legacySettings.activate(QString());
        legacyAudio.activate(QString());
        gameAudio.activate(QString(), false);
        gameResources.activate(QString{});
        gameSettings.activate(QString{});
        gameSave.activate(QString{}, QString{}, 1);
        gameI18n.activate(QString{}, QStringLiteral("en"), QStringList{});
        achievements.activate(QString{});
    });
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &app, [&](Qt::ApplicationState state) {
        const auto session = lifecycle.generation();
        if (state == Qt::ApplicationActive) gameAudio.resumeAll();
        else gameAudio.pauseAll();
        if (controller.currentGameId().isEmpty() || session != lifecycle.generation())
            return;
        if (state == Qt::ApplicationInactive || state == Qt::ApplicationSuspended || state == Qt::ApplicationHidden) {
            gameInput.reset();
            if (session != lifecycle.generation()) return;
            if (!lifecycle.suspendForBackground(gameSave))
                qWarning().noquote() << "Background checkpoint failed; session retained:" << gameSave.lastError();
            if (session == lifecycle.generation()) gameAudio.pauseAll();
        } else if (state == Qt::ApplicationActive) {
            lifecycle.resumeFromBackground();
            if (session == lifecycle.generation()) gameAudio.resumeAll();
        }
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &AppController::shutdownGame);

    engine.rootContext()->setContextProperty(QStringLiteral("App"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("Paths"), &paths);
    engine.rootContext()->setContextProperty(QStringLiteral("Settings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("Updates"), &updates);
    engine.rootContext()->setContextProperty(QStringLiteral("ThemeRuntime"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("ThemeCatalog"), &themeCatalog);
    engine.rootContext()->setContextProperty(QStringLiteral("ThemesExplore"), &themeExplore);
    engine.rootContext()->setContextProperty(QStringLiteral("ThemesInstalled"), &themeInstalled);
    engine.rootContext()->setContextProperty(QStringLiteral("Audio"), &audio); // Legacy API
    engine.rootContext()->setContextProperty(QStringLiteral("Plugins"), &plugins); // Legacy API
    engine.rootContext()->setContextProperty(QStringLiteral("Lang"), &language);
    engine.rootContext()->setContextProperty(QStringLiteral("Mods"), &mods);
    engine.rootContext()->setContextProperty(QStringLiteral("Back"), &backNavigation);

    engine.rootContext()->setContextProperty(QStringLiteral("Games"), &registry);
    engine.rootContext()->setContextProperty(QStringLiteral("ModsExplore"), &modsExplore);
    engine.rootContext()->setContextProperty(QStringLiteral("ModsInstalled"), &modsInstalled);
    engine.rootContext()->setContextProperty(QStringLiteral("GameSettings"), &gameSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("GameSave"), &gameSave);
    engine.rootContext()->setContextProperty(QStringLiteral("GameInput"), &gameInput);
    engine.rootContext()->setContextProperty(QStringLiteral("GameRandom"), &gameRandom);
    engine.rootContext()->setContextProperty(QStringLiteral("GameEvents"), &gameEvents);
    engine.rootContext()->setContextProperty(QStringLiteral("GameClock"), &gameClock);
    engine.rootContext()->setContextProperty(QStringLiteral("GameTheme"), &gameTheme);
    engine.rootContext()->setContextProperty(QStringLiteral("Viewport"), &viewport);
    engine.rootContext()->setContextProperty(QStringLiteral("Lifecycle"), &lifecycle);
    engine.rootContext()->setContextProperty(QStringLiteral("GameI18n"), &gameI18n);
    engine.rootContext()->setContextProperty(QStringLiteral("GameStats"), &gameStats);
    engine.rootContext()->setContextProperty(QStringLiteral("Achievements"), &achievements);
    engine.rootContext()->setContextProperty(QStringLiteral("GameAudio"), &gameAudio);
    engine.rootContext()->setContextProperty(QStringLiteral("Haptics"), &haptics);
    engine.rootContext()->setContextProperty(QStringLiteral("GameLogger"), &diagnostics);
    engine.rootContext()->setContextProperty(QStringLiteral("GameRuntime"), &gameRuntime);
    engine.rootContext()->setContextProperty(QStringLiteral("GameResources"), &gameResources);
    engine.rootContext()->setContextProperty(QStringLiteral("Developer"), &developer);
    engine.rootContext()->setContextProperty(QStringLiteral("ExternalRuntime"), &externalRuntime);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.loadFromModule(QStringLiteral("LeoMiniGames"), QStringLiteral("Main"));
#if !defined(LMG_PRIVACY_BUILD)
    if (!smokeTest) QTimer::singleShot(1500, &updates, &UpdateService::checkForUpdatesAutomatically);
#endif
    if (smokeTest) {
        QString runtimeError;
        if (!RuntimeChecks::graphics(&engine, &runtimeError)) {
            qCritical().noquote() << "Smoke runtime:" << runtimeError;
            return 6;
        }
        const QString themeFixture = qEnvironmentVariable("LMG_SMOKE_THEME_RCC");
        if (!themeFixture.isEmpty()) {
            if (!theme.installThemeRcc(themeFixture)) { qCritical() << theme.lastError(); return 7; }
            const auto installed = theme.themes();
            QString fixtureId;
            for (const auto &entry : installed)
                if (!entry.toMap().value(QStringLiteral("builtIn")).toBool()) fixtureId = entry.toMap().value(QStringLiteral("id")).toString();
            if (fixtureId.isEmpty() || !theme.applyTheme(fixtureId)) return 7;
        }
        const QString sizeText = qEnvironmentVariable("LMG_SMOKE_SIZE");
        const QStringList dimensions = sizeText.split(QLatin1Char('x'));
        const bool compactLandscape = sizeText == QStringLiteral("640x360");
        auto *smokeWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        if (smokeWindow && dimensions.size() == 2) {
            smokeWindow->setMinimumSize(QSize(0, 0));
            smokeWindow->resize(dimensions.at(0).toInt(), dimensions.at(1).toInt());
        }
        auto *timer = new QTimer(&app);
        QStringList games{QStringLiteral("xox"), QStringLiteral("blackjack"), QStringLiteral("minesweeper"), QStringLiteral("2048"), QStringLiteral("memory_match"), QStringLiteral("reaction_tap")};
        if (!smokeModId.isEmpty()) {
            if (qEnvironmentVariableIntValue("LMG_SMOKE_ONLY_MOD") == 1) games.clear();
            games.append(smokeModId);
        }
        QObject::connect(timer, &QTimer::timeout, &app, [&, timer, games, smokeWindow, compactLandscape, index = 0, opened = false]() mutable {
            if (!opened) {
                if (index == games.size()) {
                    // Distro Qt logging rules can suppress qInfo; test evidence
                    // must remain observable after a successful full session run.
                    if (games.size() >= 6) std::puts("PASS: six builtin QML sessions opened and closed");
                    if (!smokeModId.isEmpty()) std::puts("PASS: validated external RCC session opened and closed through the installed-package runtime");
                    std::fflush(stdout);
                    app.exit(0); return;
                }
                if (!controller.openGame(games.at(index))) { qCritical("Smoke: game open failed"); app.exit(2); return; }
                opened = true;
                return;
            }
            // The first smoke tick can precede the asynchronous RCC loaded
            // signal. The runtime enforces its own startup deadline.
            if (games.at(index) == smokeModId && externalRuntime.status() == QStringLiteral("loading")
                && !smokeQmlWarnings && diagnostics.lastError().isEmpty())
                return;
            if (smokeQmlWarnings || lifecycle.gameId() != games.at(index) || !diagnostics.lastError().isEmpty()) {
                qCritical() << "Smoke: lifecycle/QML failure" << games.at(index)
                            << "lifecycle" << lifecycle.gameId() << "external" << externalRuntime.status()
                            << "warnings" << smokeQmlWarnings << diagnostics.lastError();
                app.exit(3); return;
            }
            if (compactLandscape && games.at(index) == QStringLiteral("reaction_tap")) {
                QList<QQuickItem *> items = smokeWindow ? smokeWindow->contentItem()->childItems() : QList<QQuickItem *>{};
                QQuickItem *pad = nullptr;
                while (!items.isEmpty()) {
                    auto *item = items.takeLast();
                    if (item->objectName() == QStringLiteral("reactionPad")) {
                        pad = item;
                        break;
                    }
                    items.append(item->childItems());
                }
                const auto bottom = pad ? pad->mapToScene(QPointF(0, pad->height())).y() : 0;
                if (!pad || bottom > smokeWindow->height()) {
                    qCritical("Smoke: Reaction Tap pad must fit in the compact window");
                    app.exit(8);
                    return;
                }
            }
            const QString screenshotDir = qEnvironmentVariable("LMG_SMOKE_OUTPUT");
            if (!screenshotDir.isEmpty()) {
                QDir().mkpath(screenshotDir);
                auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
                if (!window || !window->grabWindow().save(screenshotDir + QLatin1Char('/') + games.at(index) + QStringLiteral(".png"))) {
                    qCritical("Smoke: rendered frame could not be captured"); app.exit(5); return;
                }
            }
            controller.closeGame();
            if (!controller.currentGameId().isEmpty() || !lifecycle.gameId().isEmpty() || !gameStats.gameId().isEmpty()) { app.exit(4); return; }
            ++index; opened = false;
        });
        timer->start(500);
    }
    return app.exec();
}
