#include "core/GameSave.h"
#include "core/AppPaths.h"
#include <QCoreApplication>
#include <QCborMap>
#include <QCryptographicHash>
#include <QtEndian>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJSEngine>
#include <QDebug>
#include <functional>
#include <thread>
#include <atomic>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

class SaveSessionProbe final : public QObject {
    Q_OBJECT
public:
    std::function<void()> onSwitch;
    Q_INVOKABLE void switchSession(){if(onSwitch)onSwitch();}
};

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    qputenv("XDG_CACHE_HOME", dir.path().toUtf8());
    app.setOrganizationName("LMGTests");app.setApplicationName("SaveSafety");
    int count=0;
    auto check=[&](bool ok,const char *name){++count;if(!ok)qFatal("FAIL: %s",name);};
    AppPaths paths(dir.path()+"/data", dir.path()+"/cache"); GameSave save(&paths); save.activate("test_game","1.0.0",1);
    QVariantMap nested{{"coins",123},{"inventory",QVariantList{1,2,QVariantMap{{"item","gem"}}}}};
    save.set("state",nested);check(save.save("main"),"save initial state");
    check(!save.createSlot("main"),"cannot overwrite existing slot");
    check(save.createSlot("empty"),"create independent slot");
    check(save.currentSlot()=="main","create keeps active slot");
    check(save.get("state").toMap()==nested,"create keeps memory");
    GameSave reopened(&paths);reopened.activate("test_game","1.0.0",1);
    check(reopened.load("main"),"reload disk state");check(reopened.get("state").toMap()==nested,"nested state round trip");
    save.set("counter",1);check(save.save("main"),"create backup");save.set("counter",2);check(save.save("main"),"new primary");
    QFile file(paths.saves()+"/test_game/main.lmgsave");check(file.open(QIODevice::WriteOnly),"corrupt fixture");file.write("broken");file.close();
    check(reopened.load("main"),"backup recovery");check(reopened.get("counter").toInt()==1,"backup content");
    check(!save.createSlot("../escape"),"slot traversal rejected");check(!save.save("/absolute"),"absolute slot rejected");
    save.set("quick",10);check(save.autosave(),"first autosave");save.set("quick",11);check(save.autosave(),"immediate dirty autosave");
    check(reopened.load(),"reload autosave");check(reopened.get("quick").toInt()==11,"latest dirty state retained");
    QJSEngine engine;save.setEngine(&engine);save.set("js",QVariant::fromValue(engine.evaluate("({list:[1,2], nested:{value:7}})")));
    check(save.save(),"JS object save");check(reopened.load(),"JS object load");check(reopened.get("js").toMap().value("nested").toMap().value("value").toInt()==7,"JS nested value round trip");
    {
        GameSave depth(&paths);
        depth.activate("depth_limit", "1.0.0", 1);
        QVariant value = QStringLiteral("leaf");
        for (int i = 0; i < 64; ++i) value = QVariantList{value};
        const QByteArray binary("a\0b", 3);
        const QVariantMap indexed{{"0", "first"}, {"length", 1}};
        depth.set("binary", binary);
        depth.set("indexed", indexed);
        depth.set("tree", value);
        check(depth.get("tree") == value && depth.save(), "64 nested levels are supported");
        depth.set("tree", QVariantList{value});
        check(!depth.lastError().isEmpty() && depth.get("tree") == value,
              "one excess level preserves the previous value");
        depth.activate("depth_limit", "2.0.0", 2);
        depth.setEngine(&engine);
        check(depth.registerMigration(1, 2, engine.evaluate("(function(s){s.tree=[s.tree];return s;})"))
              && !depth.load() && !depth.forceSave(), "migration cannot add a 65th level");
        check(depth.registerMigration(1, 2, engine.evaluate("(function(s){return s;})")),
              "register identity migration");
        check(depth.load() && depth.get("tree") == value, "identity migration preserves maximum depth");
        check(depth.forceSave() && depth.load() && depth.get("tree") == value
              && depth.get("binary").typeId() == QMetaType::QByteArray
              && depth.get("binary").toByteArray() == binary && depth.get("indexed").toMap() == indexed,
              "lists, binary and numeric-key maps preserve types on disk");
    }
    {
        GameSave width(&paths);
        width.activate("node_limit", "1.0.0", 1);
        // One list plus its elements consumes exactly 100,000 nodes.
        width.set("items", QVariantList(99999, 1));
        check(width.contains("items") && width.save(), "maximum node budget is supported");
        width.activate("node_limit", "2.0.0", 2);
        width.setEngine(&engine);
        check(width.registerMigration(1, 2, engine.evaluate("(function(s){s.extra=true;return s;})"))
              && !width.load() && !width.forceSave(), "migration cannot add a 100001st node");
        check(width.registerMigration(1, 2, engine.evaluate("(function(s){return s;})")),
              "register wide identity migration");
        check(width.load() && width.get("items").toList().size() == 99999,
              "identity migration preserves maximum node count");
        width.set("extra", true);
        check(!width.contains("extra"), "migrated values still consume the entire budget");
    }
    GameSave bounded(&paths);
    bounded.activate("bounded", "1", 1);
    bounded.set("keep", 42);
    check(bounded.save(), "valid snapshot before rejection");
    bounded.set("keep", QVariantList(100001, 1));
    check(bounded.get("keep") == 42 && !bounded.lastError().isEmpty(), "reject wide list before replacement");
    bounded.set("keep", QVariantMap{{QString(1025, 'x'), 1}});
    check(bounded.get("keep") == 42, "reject long nested key");
    bounded.set(QString(1025, 'x'), true);
    check(!bounded.contains(QString(1025, 'x')), "reject long root key");
    bounded.set("keep", QString(9 * 1024 * 1024, 'x'));
    check(bounded.get("keep") == 42, "reject oversized string");
    bounded.set("keep", QVariant::fromValue(&app));
    check(bounded.get("keep") == 42, "reject object pointers");
    bounded.set("keep", QVariant::fromValue(engine.evaluate("new Array(100000000)")));
    check(bounded.get("keep") == 42, "reject sparse JS arrays before expansion");
    bounded.set("keep", QVariant::fromValue(engine.evaluate("(function(){let a=new Object();a.loop=a;return a})()")));
    check(bounded.get("keep") == 42, "reject cyclic JS objects");
    bounded.set("large", QVariantList(60000, 1));
    bounded.set("extra", QVariantList(50000, 2));
    check(bounded.contains("large") && !bounded.contains("extra"), "bound aggregate nodes across keys");
    bounded.set("large", QVariantList(60000, 3));
    check(bounded.get("large").toList().first() == 3, "replacement releases old budget");
    const QByteArray block(8 * 1024 * 1024, 'a');
    bounded.set("keep", QVariantList{block, block, block, block});
    check(bounded.get("keep") == 42, "include CBOR overhead in aggregate byte limit");
    check(bounded.save(), "save after rejected replacement");
    GameSave intact(&paths);
    intact.activate("bounded", "1", 1);
    check(intact.load() && intact.get("keep").toInt() == 42 && !intact.contains("extra"),
          "rejected values never reach disk");
    auto bytes = [](const QString &path) { QFile f(path); if (!f.open(QIODevice::ReadOnly)) return QByteArray{}; return f.readAll(); };
    {
        // Exercise one host service across game switches, as a launcher does.
        GameSave shared(&paths);
        shared.activate("healthy_game", "1.0.0", 1);
        shared.set("coins", 27);
        check(shared.save(), "healthy game checkpoint");
        shared.activate("damaged_game", "1.0.0", 1);
        shared.set("coins", 1);
        check(shared.save(), "older checkpoint");
        shared.set("coins", 2);
        check(shared.save(), "latest checkpoint");
        const QString primaryPath = paths.saves() + "/damaged_game/autosave.lmgsave";
        const QString backupPath = primaryPath + ".bak";
        const auto primaryData = bytes(primaryPath);
        const auto backupData = bytes(backupPath);
        check(primaryData.size() > 12 && backupData.size() > 12, "two complete saves");
        const auto replaceFile = [&](const QString &path, const QByteArray &data) {
            QFile output(path);
            check(output.open(QIODevice::WriteOnly) && output.write(data) == data.size()
                  && output.flush(), "write isolated damage fixture");
        };
        auto badPayload = primaryData;
        badPayload.back() ^= 1;
        replaceFile(primaryPath, badPayload);
        check(shared.load() && shared.get("coins").toInt() == 1, "payload damage falls back to backup");
        replaceFile(primaryPath, primaryData);
        auto badBackup = backupData;
        badBackup.back() ^= 1;
        replaceFile(backupPath, badBackup);
        check(shared.load() && shared.get("coins").toInt() == 2, "bad backup leaves primary readable");
        replaceFile(backupPath, backupData);
        auto badHeader = primaryData;
        badHeader.replace(8, 4, QByteArray(4, '\0')); // Zero header length, intact magic and payload.
        replaceFile(primaryPath, badHeader);
        check(shared.load() && shared.get("coins").toInt() == 1, "header damage falls back to backup");
        replaceFile(backupPath, badBackup);
        check(!shared.load(), "both copies invalid");
        shared.set("coins", 0);
        check(!shared.forceSave(), "failed reload protects even a previously recovered slot");
        shared.activate("healthy_game", "1.0.0", 1);
        check(shared.load() && shared.get("coins").toInt() == 27, "other game still readable");
        shared.set("coins", 28);
        check(shared.forceSave() && shared.load() && shared.get("coins").toInt() == 28,
              "other game still writable");
        check(bytes(primaryPath) == badHeader && bytes(backupPath) == badBackup,
              "unrecoverable copies survive game switch byte for byte");
    }

    GameSave future(&paths); future.activate("future_game", "2.0.0", 2);
    future.set("coins", 99); check(future.save(), "future schema fixture");
    const QString futurePath = paths.saves()+"/future_game/autosave.lmgsave";
    const QByteArray original = bytes(futurePath);
    GameSave older(&paths); older.activate("future_game", "1.0.0", 1);
    check(!older.load(), "future schema rejected"); older.set("coins", 0);
    check(!older.forceSave(), "failed load blocks automatic overwrite");
    check(bytes(futurePath)==original, "future schema bytes preserved");
    future.set("coins", 100); check(future.save(), "backup fixture");
    const QByteArray backup = bytes(futurePath+".bak");
    check(future.forceSave() && future.forceSave(), "repeated force save succeeds");
    check(bytes(futurePath+".bak")==backup, "repeated force save preserves backup");
    QFile damaged(futurePath); check(damaged.open(QIODevice::WriteOnly), "damage primary"); damaged.write("broken"); damaged.close();
    check(future.load(), "recover good backup"); check(future.forceSave(), "commit recovered state");
    check(bytes(futurePath+".bak")==backup, "recovery preserves good backup");
    check(future.save("other"), "same state in second slot");
    check(future.save("autosave"), "unchanged slot save");
    check(future.currentSlot()=="autosave" && future.loadedSchemaVersion()==2, "unchanged save selects requested slot");
    // Independent slot protection: a failed optional load must not disable
    // automatic checkpoints of a previously verified snapshot.
    GameSave independent(&paths); independent.activate("independent_slots","1.0.0",1);
    independent.set("coins",7);check(independent.save(),"independent autosave seed");
    independent.set("coins",8);check(independent.save("manual"),"independent manual seed");
    independent.set("coins",9);check(independent.save("manual"),"independent manual backup seed");
    const QString independentPath=paths.saves()+"/independent_slots/autosave.lmgsave";
    const QString manualPath=paths.saves()+"/independent_slots/manual.lmgsave";
    for (const QString &path : {manualPath, manualPath+".bak"}) {
        QFile broken(path);check(broken.open(QIODevice::WriteOnly),"corrupt optional slot");
        check(broken.write("damaged")==7,"write corrupt optional slot");
    }
    const QByteArray manualPrimary=bytes(manualPath),manualBackup=bytes(manualPath+".bak");
    const QByteArray autoBefore=bytes(independentPath);
    GameSave active(&paths);active.activate("independent_slots","1.0.0",1);
    check(active.load(),"verify active autosave");
    active.set("coins",10);
    check(!active.load("manual"),"optional manual load fails");
    check(active.currentSlot()=="autosave"&&active.get("coins").toInt()==10,"failed optional load retains active snapshot");
    check(!active.forceSave("manual")&&!active.save("manual"),"protected target rejects automatic and explicit writes");
    check(active.autosave(),"dirty verified snapshot can autosave despite unrelated protected slot");
    check(bytes(independentPath)!=autoBefore,"healthy autosave actually committed");
    active.set("coins",11);check(active.forceSave(),"host force save continues after optional slot failure");
    check(bytes(manualPath)==manualPrimary&&bytes(manualPath+".bak")==manualBackup,"protected primary and backup remain byte-identical");
    GameSave independentReader(&paths);independentReader.activate("independent_slots","1.0.0",1);
    check(independentReader.load()&&independentReader.get("coins").toInt()==11,"verified progress survives restart");
    const QByteArray verifiedPrimary=bytes(independentPath),verifiedBackup=bytes(independentPath+".bak");
    GameSave unknown(&paths);unknown.activate("independent_slots","1.0.0",1);
    check(unknown.createSlot("empty"),"createSlot does not establish active provenance");
    check(!unknown.load("manual"),"failed first load has unknown provenance");
    unknown.set("coins",0);
    check(!unknown.autosave()&&!unknown.forceSave(),"unknown snapshot cannot overwrite healthy autosave");
    check(bytes(independentPath)==verifiedPrimary&&bytes(independentPath+".bak")==verifiedBackup,"unknown snapshot leaves healthy files intact");
    check(unknown.load(),"successful load establishes provenance");
    unknown.set("coins",12);check(unknown.forceSave(),"verified state can checkpoint after successful load");
    unknown.protectSlot("autosave","application payload rejected");
    unknown.set("coins",0);
    check(!unknown.autosave()&&!unknown.forceSave("other"),"protected active snapshot cannot contaminate another slot");
    check(!unknown.hasStoredSlot("other"),"protected snapshot did not create another slot");
    // Even a previously verified snapshot cannot auto-save to an unrelated
    // slot from inside a migration callback (including backup restoration).
    GameSave migrationSeed(&paths);migrationSeed.activate("slot_migration","1.0.0",1);
    migrationSeed.set("coins",20);check(migrationSeed.save("old"),"manual migration seed");
    migrationSeed.set("coins",21);check(migrationSeed.save("old"),"manual migration backup seed");
    GameSave during(&paths);during.activate("slot_migration","2.0.0",2);during.setEngine(&engine);
    during.set("coins",30);check(during.save(),"known-good migration-session autosave");
    const QString duringPath=paths.saves()+"/slot_migration/autosave.lmgsave";
    const QByteArray duringBefore=bytes(duringPath);
    SaveSessionProbe migrationProbe;
    engine.globalObject().setProperty("SlotMigrationProbe",engine.newQObject(&migrationProbe));
    int blockedCallbacks=0;
    migrationProbe.onSwitch=[&]{
        during.set("coins",31);
        check(!during.forceSave()&&!during.autosave(),"automatic writes blocked during migration");
        check(!during.save() && !during.createSlot("new") && !during.deleteSlot("old") &&
              !during.load("old") && !during.restoreBackup("old"), "explicit disk mutations and nested loads blocked during migration");
        check(bytes(duringPath)==duringBefore,"migration callback preserves verified disk snapshot");
        ++blockedCallbacks;
    };
    check(during.registerMigration(1,2,engine.evaluate("(function(data){SlotMigrationProbe.switchSession();return data;})")),"cross-slot migration registered");
    check(during.load("old"),"cross-slot migration completes");
    check(during.restoreBackup("old"),"cross-slot backup migration completes");
    check(blockedCallbacks==2,"both migration paths exercised");
    check(during.forceSave(),"automatic checkpoint resumes after successful migration");
    GameSave recoveryWriter(&paths); recoveryWriter.activate("recovery_game", "1.0.0", 1);
    recoveryWriter.set("coins", 7); check(recoveryWriter.save(), "recovery backup seed");
    recoveryWriter.set("coins", 8); check(recoveryWriter.save(), "recovery primary seed");
    const QString recoveryPath = paths.saves()+"/recovery_game/autosave.lmgsave";
    const QByteArray recoveryPrimary = bytes(recoveryPath), recoveryBackup = bytes(recoveryPath+".bak");
    {
        GameSave chain(&paths);
        chain.activate("recovery_game", "3.0.0", 3);
        chain.setEngine(&engine);
        chain.set("memory", "keep");
        check(chain.registerMigration(1, 2, engine.evaluate(
            "(function(s){s.coins += 10; return s;})")), "register first migration");
        const auto checkRejectedChain = [&] {
            for (bool backup : {false, true}) {
                check(!(backup ? chain.restoreBackup("autosave") : chain.load()),
                      "unfinished chain rejected");
                check(!chain.forceSave() && !chain.contains("coins") && chain.get("memory") == "keep",
                      "failed chain neither adopts nor commits intermediate data");
                check(bytes(recoveryPath) == recoveryPrimary && bytes(recoveryPath+".bak") == recoveryBackup,
                      "both original schema files survive failed chain");
            }
        };
        checkRejectedChain(); // Missing second step.
        check(chain.registerMigration(2, 3, engine.evaluate(
            "(function(s){throw new Error('step two failed');})")), "register throwing second step");
        checkRejectedChain();
        check(chain.registerMigration(2, 3, engine.evaluate(
            "(function(s){return [s];})")), "register invalid second snapshot");
        checkRejectedChain();
        check(chain.registerMigration(2, 3, engine.evaluate(
            "(function(s){s.coins *= 2; return s;})")), "register valid second step");
        check(chain.load() && chain.loadedSchemaVersion() == 3 && chain.get("coins").toInt() == 36,
              "retry starts from original primary and applies each step in order");
        check(bytes(recoveryPath) == recoveryPrimary && bytes(recoveryPath+".bak") == recoveryBackup,
              "loading a complete chain does not relabel the stored files");
    }
    GameSave migratingRecovery(&paths); migratingRecovery.activate("recovery_game", "2.0.0", 2);
    migratingRecovery.setEngine(&engine); migratingRecovery.set("memory", "keep");
    check(!migratingRecovery.restoreBackup("autosave"), "backup with missing migration rejected");
    check(bytes(recoveryPath)==recoveryPrimary && bytes(recoveryPath+".bak")==recoveryBackup, "missing migration preserves both recovery files");
    check(migratingRecovery.get("memory").toString()=="keep", "failed recovery preserves session memory");
    check(migratingRecovery.registerMigration(1,2,engine.evaluate("(function(state){throw new Error('failed migration');})")), "failing backup migration registered");
    check(!migratingRecovery.restoreBackup("autosave"), "throwing backup migration rejected");
    check(bytes(recoveryPath)==recoveryPrimary && bytes(recoveryPath+".bak")==recoveryBackup, "throwing migration preserves both recovery files");
    check(migratingRecovery.registerMigration(1,2,engine.evaluate("(function(state){return [1,2,3];})")), "invalid output migration registered");
    check(!migratingRecovery.load() && !migratingRecovery.restoreBackup("autosave"), "non-map migration output rejected in load and recovery");
    check(bytes(recoveryPath)==recoveryPrimary && bytes(recoveryPath+".bak")==recoveryBackup, "invalid migration preserves both disk files");
    engine.evaluate("var overshootCalls = 0;");
    check(migratingRecovery.registerMigration(1,3,engine.evaluate("(function(state){overshootCalls++;return state;})")), "overshooting migration fixture registered");
    check(!migratingRecovery.load() && !migratingRecovery.restoreBackup("autosave"), "overshooting migration rejected in both paths");
    check(engine.evaluate("overshootCalls").toInt()==0 && !migratingRecovery.lastError().isEmpty(), "overshooting callback not executed and error reported");
    check(bytes(recoveryPath)==recoveryPrimary && bytes(recoveryPath+".bak")==recoveryBackup, "overshoot preserves old save and backup");
    GameSave oldReader(&paths); oldReader.activate("recovery_game","1.0.0",1);
    check(oldReader.load() && oldReader.get("coins").toInt()==8, "original save remains readable after rejected migrations");
    engine.evaluate("var recoveryCalls = 0;");
    check(migratingRecovery.registerMigration(1,2,engine.evaluate("(function(state){recoveryCalls++; state.coins += 10; return state;})")), "valid backup migration registered");
    check(migratingRecovery.restoreBackup("autosave"), "compatible backup restored");
    check(migratingRecovery.get("coins").toInt()==17 && migratingRecovery.loadedSchemaVersion()==2, "restored backup adopts migrated state");
    check(engine.evaluate("recoveryCalls").toInt()==1, "backup migration runs once");
    check(bytes(recoveryPath+".bak")==recoveryBackup, "successful recovery preserves original backup");
    check(bytes(recoveryPath)==recoveryBackup, "recovery preserves stored schema and metadata until save");
    check(migratingRecovery.forceSave(), "migrated recovery commits new schema");
    check(bytes(recoveryPath+".bak")==recoveryBackup, "migration commit retains original recovery backup");
    GameSave migratedReopened(&paths); migratedReopened.activate("recovery_game", "2.0.0", 2);
    check(migratedReopened.load() && migratedReopened.get("coins").toInt()==17, "migrated recovery reopens without migration callback");
    GameSave newerWriter(&paths); newerWriter.activate("future_backup_game", "2.0.0", 2);
    newerWriter.set("coins", 10); check(newerWriter.save(), "future backup seed");
    newerWriter.set("coins", 11); check(newerWriter.save(), "future primary seed");
    const QString newerPath = paths.saves()+"/future_backup_game/autosave.lmgsave";
    GameSave futureBackup(&paths); futureBackup.activate("future_backup_game", "1.0.0", 1);
    const QByteArray newerBackup = bytes(newerPath+".bak"), beforeFutureRestore = bytes(newerPath);
    check(!futureBackup.restoreBackup("autosave"), "newer backup schema rejected");
    check(bytes(newerPath)==beforeFutureRestore && bytes(newerPath+".bak")==newerBackup, "newer backup rejection preserves both files");
    GameSave backupOnlyWriter(&paths); backupOnlyWriter.activate("backup_only_game", "2.0.0", 2);
    backupOnlyWriter.set("coins", 30); check(backupOnlyWriter.save(), "backup-only seed");
    backupOnlyWriter.set("coins", 31); check(backupOnlyWriter.save(), "backup-only primary seed");
    const QString backupOnlyPath=paths.saves()+"/backup_only_game/autosave.lmgsave";
    const QByteArray onlyBackup=bytes(backupOnlyPath+".bak");
    check(QFile::remove(backupOnlyPath), "simulate missing primary with intact backup");
    GameSave backupOnlyOlder(&paths); backupOnlyOlder.activate("backup_only_game", "1.0.0", 1);
    backupOnlyOlder.set("coins", 0);
    check(!backupOnlyOlder.forceSave(), "backup-only data cannot be overwritten before loading");
    check(!QFile::exists(backupOnlyPath) && bytes(backupOnlyPath+".bak")==onlyBackup, "unloaded backup-only data preserved");
    GameSave backupOnlyRecovery(&paths); backupOnlyRecovery.activate("backup_only_game", "2.0.0", 2);
    check(backupOnlyRecovery.load() && backupOnlyRecovery.get("coins").toInt()==30, "backup-only data loads at compatible schema");
    check(backupOnlyRecovery.forceSave() && bytes(backupOnlyPath+".bak")==onlyBackup, "loaded backup-only data repairs primary safely");
    GameSave portable(&paths);
    portable.activate("portable", "1", 1);
    portable.set("score", 7);
    check(portable.save("RoundOne"), "mixed case legacy slot");
    check(portable.listSlots() == QStringList{"RoundOne"}, "list preserves spelling");
    check(!portable.createSlot("roundone") && !portable.save("ROUNDONE")
          && !portable.deleteSlot("roundone"), "case aliases rejected before mutation");
    check(portable.load("RoundOne") && portable.get("score") == 7, "exact legacy name still usable");
    for (const QString &bad : QStringList{"NUL", "con.old", "CoM1", "lpt9", "name.", "a\\b"})
        check(!portable.createSlot(bad), "reject nonportable slot");
    const QString base = paths.saves() + "/portable/";
    if (QFile::copy(base + "RoundOne.lmgsave", base + "roundone.lmgsave")) {
        check(!portable.load("RoundOne") && !portable.save("roundone")
              && portable.listSlots().isEmpty(), "ambiguous legacy names quarantined");
        check(QFile::remove(base + "roundone.lmgsave"), "clear collision fixture");
    }
    portable.activate("PORTABLE", "1", 1);
    check(!portable.createSlot("different"), "reject game directory aliases");
#ifdef Q_OS_WIN
    const QString targetDir = QDir::toNativeSeparators(dir.filePath("outside"));
    check(QDir().mkdir(targetDir), "outside directory");
    const QString linkDir = QDir::toNativeSeparators(paths.saves() + "/linked");
    DWORD flags = SYMBOLIC_LINK_FLAG_DIRECTORY;
#ifdef SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE
    flags |= SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
#endif
    if (CreateSymbolicLinkW(reinterpret_cast<LPCWSTR>(linkDir.utf16()),
                            reinterpret_cast<LPCWSTR>(targetDir.utf16()), flags)) {
        portable.activate("linked", "1", 1);
        check(!portable.createSlot("new") && !QFile::exists(QDir(targetDir).filePath("new.lmgsave")),
              "Windows directory link rejected");
    } else {
        qWarning() << "Directory link fixture unavailable:" << GetLastError();
    }
#else
    const QString outside = dir.filePath("unrelated");
    check(QDir().mkdir(outside), "outside directory");
    const QString target = outside + "/outside.lmgsave";
    check(QFile::copy(base + "RoundOne.lmgsave", target), "unrelated legacy bytes");
    const auto originalOutside = bytes(target);
    portable.activate("portable", "1", 1);
    check(QFile::link(target, base + "link.lmgsave"), "primary link");
    check(!portable.load("link") && !portable.save("link") && !portable.deleteSlot("link"),
          "reject linked primary");
    check(QFile::link(target, base + "RoundOne.lmgsave.bak"), "backup link");
    portable.set("score", 8);
    check(!portable.restoreBackup("RoundOne") && !portable.save("RoundOne"), "reject linked backup");
    check(portable.listSlots().isEmpty(), "linked backup suppresses unsafe listing");
    check(QFile::link(outside, paths.saves() + "/linked"), "game directory link");
    portable.activate("linked", "1", 1);
    check(!portable.createSlot("new") && !portable.deleteSlot("outside")
          && !QFile::exists(outside + "/new.lmgsave") && bytes(target) == originalOutside,
          "linked directory cannot redirect writes or deletes");
    AppPaths isolated(dir.filePath("isolated"), dir.filePath("isolated_cache"));
    const QString rootPath = isolated.saves();
    check(QDir().rmdir(rootPath) && QFile::link(outside, rootPath), "save root link");
    GameSave linkedRoot(&isolated);
    linkedRoot.activate("foreign", "1", 1);
    check(!linkedRoot.save() && !QFile::exists(outside + "/foreign"), "reject linked save root");
#endif
    GameSave deleted(&paths); deleted.activate("delete_game", "1.0.0", 1);
    deleted.set("score", 3); check(deleted.save(), "delete fixture seeded");
    const QString deletePath=paths.saves()+"/delete_game/autosave.lmgsave";
    QFile broken(deletePath);check(broken.open(QIODevice::WriteOnly),"corrupt deletion fixture");broken.write("broken");broken.close();
    check(!deleted.load(),"invalid slot protection seeded");
    check(deleted.deleteSlot("autosave"),"explicitly delete protected slot");
    deleted.set("score",4);check(deleted.forceSave(),"explicit deletion clears slot protection");
    check(deleted.lastError().isEmpty(),"successful deletion and recreation clear stale error");
    const QByteArray beforeInvalidDelete=bytes(deletePath);
    check(QDir().mkdir(deletePath+".bak"),"non-file backup fixture");
    check(!deleted.deleteSlot("autosave"),"non-file backup makes deletion fail");
    check(bytes(deletePath)==beforeInvalidDelete,"failed backup deletion preserves primary");
    check(!deleted.lastError().isEmpty(),"failed deletion reports a diagnostic");
    check(QDir().rmdir(deletePath+".bak"),"remove non-file backup fixture");
#ifdef Q_OS_WIN
    deleted.set("score",5);check(deleted.save(),"locked primary fixture seeded");
    const QByteArray lockedPrimary=bytes(deletePath),lockedBackup=bytes(deletePath+".bak");
    const HANDLE locked=CreateFileW(reinterpret_cast<LPCWSTR>(deletePath.utf16()),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    check(locked!=INVALID_HANDLE_VALUE,"hold primary without delete sharing");
    check(!deleted.deleteSlot("autosave"),"locked primary rejects slot deletion");
    check(bytes(deletePath)==lockedPrimary&&bytes(deletePath+".bak")==lockedBackup,"failed retirement restores staged backup");
    CloseHandle(locked);
#endif
    check(deleted.deleteSlot("autosave")&&!deleted.hasStoredSlot("autosave"),"deletion removes both slot paths");
    check(deleted.deleteSlot("autosave")&&deleted.lastError().isEmpty(),"missing slot deletion is idempotent");
    GameSave interruptedWriter(&paths);interruptedWriter.activate("interrupted_game","1.0.0",1);
    interruptedWriter.set("coins",41);check(interruptedWriter.save("main"),"interrupted migration seed");
    interruptedWriter.set("coins",42);check(interruptedWriter.save("main"),"interrupted migration backup seed");
    const QString interruptedPath=paths.saves()+"/interrupted_game/main.lmgsave";
    const QByteArray interruptedPrimary=bytes(interruptedPath),interruptedBackup=bytes(interruptedPath+".bak");
    GameSave interrupted(&paths);SaveSessionProbe session;
    engine.globalObject().setProperty("Session",engine.newQObject(&session));
    bool closingSaveAccepted=false;
    session.onSwitch=[&]{closingSaveAccepted=interrupted.forceSave("main");interrupted.activate("replacement_game","1.0.0",2);interrupted.set("marker","keep");};
    for(bool restore : {false,true}) {
        interrupted.activate("interrupted_game","2.0.0",2);interrupted.setEngine(&engine);
        check(interrupted.registerMigration(1,2,engine.evaluate("(function(data){Session.switchSession();data.coins=99;return data;})")),"interrupted migration registered");
        check(!(restore?interrupted.restoreBackup("main"):interrupted.load("main")),"session switch cancels migration operation");
        check(!closingSaveAccepted,"closing save cannot overwrite a migrating slot");
        check(interrupted.gameId()=="replacement_game"&&interrupted.get("marker")=="keep"&&!interrupted.contains("coins"),"interrupted migration cannot populate replacement memory");
        check(bytes(interruptedPath)==interruptedPrimary&&bytes(interruptedPath+".bak")==interruptedBackup,"interrupted migration preserves both disk files");
    }
    interrupted.activate("interrupted_game","2.0.0",2);interrupted.setEngine(&engine);interrupted.set("marker","keep");
    session.onSwitch=[&]{interrupted.setEngine(nullptr);};
    check(interrupted.registerMigration(1,2,engine.evaluate("(function(data){Session.switchSession();return data;})")),"retired engine migration registered");
    check(!interrupted.load("main")&&interrupted.get("marker")=="keep"&&!interrupted.contains("coins"),"engine retirement cancels migration without changing memory");
    interrupted.activate("snapshot_old","1.0.0",1);
    session.onSwitch=[&]{interrupted.activate("snapshot_new","1.0.0",1);interrupted.set("marker","keep");};
    interrupted.set("state",QVariant::fromValue(engine.evaluate("({get value(){Session.switchSession();return 5;}})")));
    check(interrupted.gameId()=="snapshot_new"&&interrupted.get("marker")=="keep"&&!interrupted.contains("state"),"snapshot getters cannot insert old data into a replacement session");
    GameSave notification(&paths);notification.activate("notification_old","1.0.0",1);notification.set("score",7);
    int lateSaves=0;
    QObject::connect(&notification,&GameSave::saved,&app,[&]{++lateSaves;});
    QObject::connect(&notification,&GameSave::slotChanged,&app,[&]{if(notification.gameId()=="notification_old"){notification.activate("notification_new","1.0.0",1);notification.set("marker","keep");}});
    check(!notification.save("main"),"session switch during save notification retires the request");
    check(lateSaves==0&&notification.gameId()=="notification_new"&&notification.get("marker")=="keep","retired save cannot emit a late saved signal");
    GameSave errorBoundary(&paths);errorBoundary.activate("error_old","1.0.0",1);errorBoundary.set("score",9);
    check(!errorBoundary.save(".."),"seed previous save error");
    QObject::connect(&errorBoundary,&GameSave::lastErrorChanged,&app,[&]{if(errorBoundary.lastError().isEmpty()&&errorBoundary.gameId()=="error_old"){errorBoundary.activate("error_new","1.0.0",1);errorBoundary.set("marker","keep");}});
    check(!errorBoundary.save("main"),"error-clear observer can retire a committing save");
    check(errorBoundary.gameId()=="error_new"&&errorBoundary.autosave(),"retired save preserves replacement dirty state");
    GameSave errorReopened(&paths);errorReopened.activate("error_new","1.0.0",1);
    check(errorReopened.load()&&errorReopened.get("marker")=="keep","replacement state persists after reentrant error notification");
    reopened.activate("..","1.0.0",1);check(!reopened.save(),"game id traversal rejected");
    reopened.activate("test_game","1.0.0",1);check(!reopened.save(".."),"dot-dot slot rejected");
    GameSave limited(&paths);
    limited.activate("quota", "1", 1);
    for (int i = 0; i < 128; ++i)
        check(limited.createSlot(QString::number(i)), "create within slot budget");
    check(!limited.createSlot("overflow") && limited.lastError().contains("quota"), "reject excess slot");
    check(limited.load("0") && limited.listSlots().size() == 128, "quota preserves existing slots");
    limited.activate("other_game", "1", 1);
    check(limited.createSlot("overflow"), "slot budget is per game");
    const QString primary = paths.saves() + "/other_game/overflow.lmgsave";
    limited.set("coins", 1);
    check(limited.save("overflow"), "create quota fixture backup");
    const QByteArray before = bytes(primary), oldBackup = bytes(primary + ".bak");
    limited.setStorageLimits(1, before.size() + 2 * oldBackup.size() - 1);
    limited.set("coins", 2);
    check(!limited.save("overflow") && limited.lastError().contains("quota"), "budget includes staged backup");
    check(!limited.restoreBackup("overflow") && limited.lastError().contains("quota"),
          "reject restore one byte below peak storage");
    check(bytes(primary) == before && bytes(primary + ".bak") == oldBackup, "quota preserves both files");
    check(limited.get("coins") == 2, "quota preserves memory");
    limited.setStorageLimits(1, 4096);
    check(limited.forceSave("overflow"), "quota failure does not block the verified active slot");
    check(bytes(primary + ".bak") == before, "retry backs up the original primary");
    GameSave afterQuota(&paths);
    afterQuota.activate("other_game", "1", 1);
    check(afterQuota.load("overflow") && afterQuota.get("coins") == 2,
          "retry commits the pending change without reloading");

    afterQuota.protectSlot("overflow", "prior load failure");
    afterQuota.setStorageLimits(1, 1);
    check(!afterQuota.restoreBackup("overflow") && afterQuota.lastError().contains("quota"),
          "quota also applies to protected slot recovery");
    afterQuota.setStorageLimits(1, 4096);
    check(!afterQuota.forceSave("overflow"), "quota failure preserves existing protection");

    check(QFile::remove(primary), "leave orphan backup");
    limited.setStorageLimits(1, 2 * before.size());
    check(!limited.createSlot("another"), "orphan backup occupies a slot");
    check(limited.restoreBackup("overflow"), "restore fits the exact peak budget");
    std::atomic<int> created{0};
    auto create = [&](const QString &slot) {
        AppPaths local(dir.path()+"/data", dir.path()+"/cache");
        GameSave writer(&local);
        writer.activate("parallel", "1", 1);
        writer.setStorageLimits(1, 4096);
        if (writer.createSlot(slot)) ++created;
    };
    std::thread first(create, QStringLiteral("one")), second(create, QStringLiteral("two"));
    first.join();
    second.join();
    limited.activate("parallel", "1", 1);
    check(created == 1 && limited.listSlots().size() == 1, "concurrent writers share quota");
    {
        // Written by GameSave at v0.7.0 (f340c22), independent of today's encoder.
        const auto legacy = QByteArray::fromHex(
            "4c4d47534156450000000085a66d666f726d617456657273696f6e016667616d6549646e6c656761"
            "63795f666978747572656b67616d6556657273696f6e65302e372e306d736368656d615665727369"
            "6f6e016974696d657374616d701b000001a28eff86db68636865636b73756d582085e745b0160146"
            "ed519cb42d4c414cfc2c6fd6faafebe5a76aa0350838cc0205a265636f696e7311656c6576656c66"
            "666f72657374");
        GameSave current(&paths);
        current.activate("legacy_fixture", "1.0.0", 1);
        const QString root = paths.saves() + "/legacy_fixture";
        check(QDir().mkpath(root), "legacy fixture directory");
        const QString path = root + "/autosave.lmgsave";
        QFile fixture(path);
        check(fixture.open(QIODevice::WriteOnly) && fixture.write(legacy) == legacy.size(),
              "stage v0.7.0 checkpoint");
        fixture.close();
        check(current.load() && current.get("coins").toInt() == 17
              && current.get("level").toString() == "forest", "load original v0.7.0 state");
        current.set("coins", 18);
        check(current.save() && bytes(path + ".bak") == legacy, "rotation retains exact old bytes");
        const auto encoded = bytes(path);
        check(encoded.size() > 12 && encoded.startsWith(QByteArray("LMGSAVE\0", 8)), "LMGSAVE magic");
        const auto size = qFromBigEndian<quint32>(encoded.constData() + 8);
        check(size > 0 && size <= 1024 * 1024 && 12 + size < encoded.size(), "bounded big-endian header");
        const auto header = QCborValue::fromCbor(encoded.mid(12, size)).toMap();
        const auto payload = encoded.mid(12 + size);
        check(header.value(QStringLiteral("formatVersion")).toInteger() == 1
              && header.value(QStringLiteral("schemaVersion")).toInteger() == 1
              && header.value(QStringLiteral("gameId")).toString() == "legacy_fixture"
              && header.value(QStringLiteral("gameVersion")).toString() == "1.0.0"
              && header.value(QStringLiteral("timestamp")).isInteger(), "v1 header metadata");
        check(header.value(QStringLiteral("checksum")).toByteArray()
              == QCryptographicHash::hash(payload, QCryptographicHash::Sha256), "digest covers CBOR payload");
        check(QCborValue::fromCbor(payload).toMap().value(QStringLiteral("coins")).toInteger() == 18,
              "updated CBOR map follows header");
        check(current.restoreBackup("autosave") && current.get("coins").toInt() == 17
              && bytes(path) == legacy && bytes(path + ".bak") == legacy, "restore exact original frame");
    }
    qInfo()<<"PASS:"<<count<<"save assertions";
}
#include "test_save_safety.moc"
