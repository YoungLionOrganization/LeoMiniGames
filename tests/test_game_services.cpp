// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "core/AppPaths.h"
#include "core/Achievements.h"
#include "core/GameStats.h"
#include "core/GameClock.h"
#include "core/GameRandom.h"
#include "core/GameI18n.h"
#include "core/GameInput.h"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QThread>
#include <QDebug>
#include <QFile>
#include <QDir>
#include <QCborValue>
#include <limits>
#include <cmath>
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#include <csignal>
#include <sys/resource.h>
#endif

int main(int argc, char **argv) {
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    QGuiApplication app(argc, argv);
    QTemporaryDir directory;
    AppPaths paths(directory.path()+"/data",directory.path()+"/cache");
    int checks=0, failures=0;
    const auto check=[&](bool ok,const char *name){++checks;if(!ok){++failures;qCritical()<<"FAIL:"<<name;}};
    const double nan=std::numeric_limits<double>::quiet_NaN(), inf=std::numeric_limits<double>::infinity();
    GameRandom rng, reversed;
    rng.seed(QStringLiteral("wide-range")); reversed.setState(rng.state());
    bool wideRangeCorrect = true;
    for (int i = 0; i < 1024; ++i) {
        const int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
        const int a = rng.nextInt(low, high), b = reversed.nextInt(high, low);
        wideRangeCorrect = wideRangeCorrect && a == b && rng.state() == reversed.state();
    }
    check(wideRangeCorrect, "full-width RNG and reversed endpoints preserve deterministic state");
    check(rng.nextInt(std::numeric_limits<int>::min(), std::numeric_limits<int>::min()) == std::numeric_limits<int>::min(), "minimum singleton range");
    check(rng.nextInt(std::numeric_limits<int>::max(), std::numeric_limits<int>::max()) == std::numeric_limits<int>::max(), "maximum singleton range");
    GameI18n i18n;
    const QVariantMap arguments{{"1", "%10"}, {"10", "ten"}, {"name", "%{name}"}};
    check(i18n.format("missing", arguments, "%1 / %10 / %{name} / {%name} / 50% / %99")
          == QStringLiteral("%10 / ten / %{name} / %{name} / 50% / %99"),
          "translation substitutions are single-pass and preserve unmatched tokens");
    qint64 fakeNs = 0;
    GameClock fractional(nullptr, [&fakeNs] { return fakeNs; });
    fractional.setTimeScale(0.25);
    for (int i = 0; i < 1000; ++i) {
        fakeNs += 1000000;
        fractional.pause();
        fakeNs += 5000000;
        fractional.resume();
        fractional.setTimeScale(0.5);
        fakeNs += 1000000;
        fractional.setTimeScale(0.25);
    }
    check(fractional.elapsedMs() == 750, "fractional clock segments accumulate without paused time");
    fractional.reset();
    check(fractional.elapsedMs() == 0 && fractional.timeScale() == 1.0, "clock reset clears fractional time");
    i18n.activate("locale_fixture", "en", {"sr-Latn-RS","sr-Latn","sr-RS","sr","zh-Hant-HK","zh-Hant","zh_tw","pt-BR","en"});
    i18n.setLanguage("sr-Latn-RS");
    check(i18n.language()=="sr_latn_rs" && i18n.text("exact")=="serbian exact", "script-region locale retained");
    check(i18n.text("script")=="latin script" && i18n.text("region")=="serbian region" && i18n.text("base")=="serbian base", "script, region and base fallback order");
    i18n.setLanguage("zh-Hant-HK");
    check(i18n.text("exact")=="hong kong" && i18n.text("script")=="traditional script" && i18n.text("legacy")=="traditional legacy", "Chinese exact, script and legacy bundle fallback");
    i18n.setLanguage("pt-BR");
    check(i18n.text("exact")=="brazil" && i18n.text("default")=="english", "region and default locale fallback");
    for (const QString &malformed : {QStringLiteral("../sr"), QStringLiteral("sr__rs"), QStringLiteral("zh/evil"), QStringLiteral("sr-Latn-RS-x-private")}) {
        i18n.setLanguage(malformed);
        check(i18n.language()=="en" && i18n.text("default")=="english", "invalid or unsupported locale never becomes a resource path");
    }
    GameI18n bounded;
    bounded.activate("cache_fixture","en",{"aa","ab","ac","ad","ae","af","zz","xy","en"});
    for (const QString &code : {QStringLiteral("aa"),QStringLiteral("ab"),QStringLiteral("ac"),QStringLiteral("ad"),QStringLiteral("ae"),QStringLiteral("af")}) {
        bounded.setLanguage(code);
        check(bounded.text("ok")=="large bundle","large locale remains readable");
        check(bounded.cachedLocaleBytes()<=4*1024*1024 && bounded.cachedLocaleCount()<=16,"locale cache stays within aggregate budget");
    }
    check(bounded.cachedLocaleCount()<6,"large locales evicted by byte budget");
    bounded.setLanguage("aa");
    check(bounded.text("ok")=="large bundle","evicted locale reloads");
    bounded.setLanguage("zz");
    check(bounded.text("fallback")=="English fallback" && bounded.localeIssue("zz")=="malformed","malformed bundle falls back with diagnostic");
    const auto issues=bounded.localeIssueCount();
    for(int i=0;i<10;++i) check(bounded.text("fallback")=="English fallback","malformed bundle negative cache preserves fallback");
    check(bounded.localeIssueCount()==issues,"repeated parse failure diagnostic deduplicated");
    bounded.setLanguage("xy");
    check(bounded.text("fallback")=="English fallback" && bounded.localeIssue("xy")=="missing","missing declared bundle diagnosed");
    for(int i=0;i<30;++i){
        bounded.setLanguage(QStringLiteral("q%1").arg(QChar('a'+i%26)));
        bounded.text("fallback");
        check(bounded.cachedLocaleCount()<=16,"negative cache entry count bounded");
    }
    bounded.activate("other_fixture","en",{"en"});
    check(bounded.cachedLocaleBytes()==0 && bounded.cachedLocaleCount()==0 && bounded.localeIssueCount()==0,"activation retires cache and diagnostics");
    GameClock clock;clock.setTimeScale(2.0);clock.setTimeScale(nan);
    check(clock.timeScale()==2.0,"NaN cannot change the clock speed");
    clock.setTimeScale(inf);check(clock.timeScale()==2.0,"infinity cannot change the clock speed");
    GameInput input;input.press("axis",nan);
    check(!input.isPressed("axis")&&std::isfinite(input.value("axis")),"NaN cannot create an input action");
    input.press("axis");input.setValue("axis",inf);
    check(!input.isPressed("axis")&&input.value("axis")==0.0,"invalid axis input releases stale movement");
    Achievements achievements(&paths);achievements.activate("service_fixture");
    achievements.setProgress("progress",0.25);achievements.setProgress("progress",nan);
    check(!achievements.isUnlocked("progress")&&achievements.progress("progress")==0.25,"NaN cannot unlock an achievement");
    achievements.setProgress("progress",inf);
    check(!achievements.isUnlocked("progress")&&achievements.progress("progress")==0.25,"infinity cannot unlock an achievement");
    GameStats stats(&paths);stats.activate("service_fixture");
    constexpr qint64 maximum=std::numeric_limits<qint64>::max(), minimum=std::numeric_limits<qint64>::min();
    stats.setCounter("score",maximum);check(stats.increment("score")==maximum,"counter overflow saturates at maximum");
    stats.setCounter("score",minimum);check(stats.increment("score",-1)==minimum,"counter underflow saturates at minimum");
    stats.setCounter("score",10);check(stats.increment("score",-15)==-5,"signed counter increments remain supported");
    stats.startSession();QElapsedTimer observed;observed.start();
    // Observe a real monotonic interval rather than assuming one timer wakeup
    // proves enough time passed on a Windows runner.
    while(observed.elapsed()<30)QThread::msleep(1);
    stats.startSession();stats.endSession();
    check(stats.gamesPlayed()==1,"repeated session start counts once");
    check(stats.totalTimeMs()>=20,"repeated session start preserves elapsed time");
    stats.endSession();check(stats.gamesPlayed()==1,"repeated session end is idempotent");
    GameStats handoff(&paths);
    handoff.activate("departing");
    handoff.startSession();
    QObject::connect(&handoff, &GameStats::changed, &handoff, [&]{
        handoff.activate("replacement");
        handoff.startSession();
    }, Qt::SingleShotConnection);
    handoff.activate("superseded");
    check(handoff.gameId() == "replacement" && handoff.gamesPlayed() == 1,
          "ending a session cannot overwrite a newer activation");
    handoff.increment("turns");
    handoff.endSession();
    GameStats persisted(&paths);
    persisted.activate("replacement");
    check(persisted.gamesPlayed() == 1 && persisted.counter("turns") == 1,
          "new session commits to the replacement game");
    persisted.activate("superseded");
    check(persisted.counter("turns") == 0, "superseded game receives no turns");

    GameStats activeOnly(&paths); activeOnly.activate("active_time");
    QElapsedTimer wall; wall.start();
    activeOnly.startSession();
    QThread::msleep(20);
    activeOnly.pauseSession();
    const qint64 pausedAt = wall.elapsed();
    activeOnly.backgroundSession(); activeOnly.pauseSession();
    QThread::msleep(80);
    activeOnly.foregroundSession(); // Still paused.
    QThread::msleep(80);
    activeOnly.backgroundSession();
    activeOnly.resumeSession(); // Still backgrounded.
    QThread::msleep(80);
    const qint64 resumedAt = wall.elapsed();
    activeOnly.foregroundSession(); activeOnly.foregroundSession();
    activeOnly.startSession();
    QThread::msleep(20);
    activeOnly.pauseSession();
    const qint64 stoppedAt = wall.elapsed();
    QThread::msleep(80);
    activeOnly.endSession(); activeOnly.endSession();
    const qint64 expectedActive = pausedAt + stoppedAt - resumedAt;
    check(activeOnly.gamesPlayed()==1, "paused/background transitions do not count new sessions");
    check(qAbs(activeOnly.totalTimeMs()-expectedActive)<=5, "only active foreground unpaused segments are counted");
    GameStats activeReopened(&paths); activeReopened.activate("active_time");
    check(activeReopened.totalTimeMs()==activeOnly.totalTimeMs(), "active time is persisted at close");
    QVariantMap fullMetrics;
    for(int i=0;i<4096;++i)fullMetrics.insert(QStringLiteral("counter/metric%1").arg(i),i);
    const QString fullDirectory=paths.saves()+"/full_stats";check(QDir().mkpath(fullDirectory),"full stats fixture directory");
    QFile file(fullDirectory+"/stats.cbor");check(file.open(QIODevice::WriteOnly),"full stats fixture file");
    const QByteArray payload=QCborValue::fromVariant(fullMetrics).toCbor();check(file.write(payload)==payload.size(),"full stats fixture saved");file.close();
    GameStats full(&paths);full.activate("full_stats");
    check(full.increment("new_counter")==0&&full.counter("new_counter")==0,"rejected metric insertion returns actual stored counter");
    check(full.increment("metric0")==1,"existing metrics remain writable at capacity");
    full.startSession();full.endSession();
    GameStats fullReopened(&paths);fullReopened.activate("full_stats");
    check(fullReopened.counter("metric0")==1&&fullReopened.counter("metric4095")==4095,"session accounting cannot invalidate a full stats store");
    const QString blockedPath = paths.saves() + "/blocked";
    QFile obstacle(blockedPath);
    check(obstacle.open(QIODevice::WriteOnly), "block both store directories");
    obstacle.close();
    GameStats failedHandoff(&paths);
    failedHandoff.activate("blocked");
    failedHandoff.startSession();
    QObject::connect(&failedHandoff, &GameStats::persistenceFailed, &failedHandoff, [&]{
        failedHandoff.activate("fallback");
        failedHandoff.activate("blocked");
    }, Qt::SingleShotConnection);
    failedHandoff.activate("superseded");
    check(failedHandoff.gameId() == "blocked",
          "failure callback can reactivate the original game without being superseded");

    GameStats scores(&paths);
    Achievements badges(&paths);
    scores.activate("blocked");
    badges.activate("blocked");
    int scoreEvents = 0, badgeEvents = 0, unlocks = 0;
    QObject::connect(&scores, &GameStats::changed, [&]{ ++scoreEvents; });
    QObject::connect(&badges, &Achievements::changed, [&]{ ++badgeEvents; });
    QObject::connect(&badges, &Achievements::unlocked, [&]{ ++unlocks; });
    check(!scores.submitHighScore(12) && scores.highScore() == 0, "failed score remains uncommitted");
    check(!badges.unlock("win") && !badges.isUnlocked("win"), "failed unlock remains uncommitted");
    check(scores.increment("wins") == 0, "failed increment returns durable count");
    badges.setProgress("next", 0.5);
    check(!scoreEvents && !badgeEvents && !unlocks, "open failures suppress success events");
    check(obstacle.remove(), "unblock storage");
    check(scores.submitHighScore(12) && badges.unlock("win"), "same input retries failed writes");
    check(scores.counter("wins") == 1 && badges.progress("next") == 0.5, "retry retains pending changes");
    check(!scores.submitHighScore(12) && !badges.unlock("win"), "durable retry is idempotent");
    check(scoreEvents == 1 && badgeEvents == 1 && unlocks == 1, "one event per commit");
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    // Small buffered writes reach the file size limit when QSaveFile flushes at commit.
    struct rlimit original{};
    check(getrlimit(RLIMIT_FSIZE, &original) == 0, "read file limit");
    const struct rlimit blocked{0, original.rlim_max};
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    int errors = 0;
    QObject::connect(&scores, &GameStats::persistenceFailed, [&]{ ++errors; });
    QObject::connect(&badges, &Achievements::persistenceFailed, [&]{ ++errors; });
    check(setrlimit(RLIMIT_FSIZE, &blocked) == 0, "inject commit failure");
    const bool scored = scores.submitHighScore(25);
    const bool unlocked = badges.unlock("again");
    check(setrlimit(RLIMIT_FSIZE, &original) == 0, "restore file limit");
    std::signal(SIGXFSZ, handler);
    check(!scored && !unlocked && errors == 2, "both stores report flush failure");
    check(scoreEvents == 1 && badgeEvents == 1 && unlocks == 1, "failed commit has no success events");
    GameStats previousScores(&paths);
    Achievements previousBadges(&paths);
    previousScores.activate("blocked");
    previousBadges.activate("blocked");
    check(previousScores.highScore() == 12 && previousBadges.isUnlocked("win")
          && !previousBadges.isUnlocked("again"), "failed commit preserves durable files");
    check(scores.retryPending() && badges.retryPending() && scores.retryPending() && badges.retryPending(),
          "explicit retry is idempotent");
    check(scoreEvents == 2 && badgeEvents == 2 && unlocks == 2, "only one success after retries");
    GameStats reopenedScores(&paths);
    Achievements reopenedBadges(&paths);
    reopenedScores.activate("blocked");
    reopenedBadges.activate("blocked");
    check(reopenedScores.highScore() == 25 && reopenedBadges.isUnlocked("again"),
          "successful retry survives reopening");
#endif
    Achievements returning(&paths);
    returning.activate("original");
    int staleUnlocks = 0;
    QObject::connect(&returning, &Achievements::unlocked, [&]{ ++staleUnlocks; });
    QObject::connect(&returning, &Achievements::changed, &returning, [&]{
        returning.activate("other");
        returning.activate("original");
    }, Qt::SingleShotConnection);
    check(returning.unlock("first") && returning.isUnlocked("first"),
          "committed unlock survives switching away and back");
    check(staleUnlocks == 0, "replacement activation receives no retired unlock");
    check(returning.unlock("second") && staleUnlocks == 1,
          "replacement activation announces its own unlock once");

    qInfo()<<checks<<"game service assertions,"<<failures<<"failures";
    return failures?1:0;
}
