// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "Xox/XoxGame.h"
#include "Blackjack/BlackjackGame.h"
#include "Minesweeper/MinesweeperGame.h"
#include "TwentyFortyEight/TwentyFortyEightGame.h"
#include "MemoryMatch/MemoryMatchGame.h"
#include "ReactionTap/ReactionTapGame.h"
#include "core/GameSave.h"
#include "core/AppPaths.h"
#include "core/GameLifecycle.h"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QProcess>
#include <QCborValue>
#include <QEventLoop>
#include <QDebug>
#include <QFile>
#include <limits>

static int checks=0;
static void check(bool condition,const char *name) { ++checks; if (!condition) qFatal("FAIL: %s",name); }
static QVariantMap cbor(const QVariantMap &state) { return QCborValue::fromCbor(QCborValue::fromVariant(state).toCbor()).toVariant().toMap(); }
static void wait(int ms) { QEventLoop loop; QTimer::singleShot(ms,&loop,&QEventLoop::quit); loop.exec(); }
static QByteArray bytes(const QString &path) { QFile file(path); if (!file.open(QIODevice::ReadOnly)) return QByteArray{}; return file.readAll(); }

static void advance(XoxGame &game) { check(game.play(0) && game.play(4), "XOX moves"); }
static void advance(BlackjackGame &game) { check(!game.playerCards().isEmpty(), "Blackjack hand dealt"); }
static void advance(MinesweeperGame &game) { check(game.openCell(0), "Minesweeper starts"); }
static void advance(MemoryMatchGame &game) { check(game.flip(0), "Memory first card"); }
static void advance(ReactionTapGame &game) {
    game.startRound();
    game.tap();
    check(game.state() == "false_start", "Reaction false start");
}
static void advance(TwentyFortyEightGame &game) {
    check(game.move("left") || game.move("right") || game.move("up") || game.move("down"), "2048 first move");
}

enum class Phase { Local, Write, Read };

template<class Game> static void session(AppPaths &paths, const QString &id, Phase phase, QVariantMap &states) {
    if (phase != Phase::Read) {
        GameSave store(&paths); store.activate(id,"1.1.0",1);
        Game game; game.setSaveService(&store); GameLifecycle lifecycle;
        lifecycle.attach(&game,id); lifecycle.load(); lifecycle.start();
        if (phase == Phase::Write) advance(game);
        lifecycle.pause(); states.insert(id, cbor(game.snapshot()));
        check(game.suspended(),"native lifecycle pauses game");
        check(lifecycle.checkpoint(store),"native lifecycle persists LMGSAVE");
        lifecycle.close(); lifecycle.unload();
    }
    if (phase == Phase::Write) return;
    auto expected = states.value(id).toMap();
    check(!expected.isEmpty(), "expected snapshot exists");
    GameSave reopened(&paths); reopened.activate(id,"1.1.0",1);
    Game game; game.setSaveService(&reopened); GameLifecycle lifecycle;
    lifecycle.attach(&game,id); lifecycle.load(); lifecycle.start(); lifecycle.pause();
    check(reopened.lastError().isEmpty(),"native persisted state loads without error");
    auto restored=cbor(game.snapshot());
    if (expected.contains("elapsedMs")) {
        check(restored["elapsedMs"].toLongLong()>=expected["elapsedMs"].toLongLong() && restored["elapsedMs"].toLongLong()-expected["elapsedMs"].toLongLong()<1000,"restored time excludes time outside session");
        restored.remove("elapsedMs"); expected.remove("elapsedMs");
    }
    check(restored==expected,"native session reopens same state");
    check(lifecycle.checkpoint(reopened),"reopened state saves safely");
}
static void sessions(AppPaths &paths, Phase phase, QVariantMap &states) {
    session<XoxGame>(paths,"xox", phase, states);
    session<BlackjackGame>(paths,"blackjack", phase, states);
    session<MinesweeperGame>(paths,"minesweeper", phase, states);
    session<TwentyFortyEightGame>(paths,"2048", phase, states);
    session<MemoryMatchGame>(paths,"memory_match", phase, states);
    session<ReactionTapGame>(paths,"reaction_tap", phase, states);
}
int main(int argc,char **argv) {
    QTemporaryDir directory; qputenv("XDG_DATA_HOME",directory.path().toUtf8()); qputenv("XDG_CONFIG_HOME",directory.path().toUtf8());
    QGuiApplication app(argc,argv); app.setOrganizationName("LMGTests"); app.setApplicationName("BuiltinPersistence");
    check(directory.isValid(), "temporary profile created");
    QVariantMap states;
#if QT_CONFIG(process) && !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    if (app.arguments().value(1) == "--checkpoint") {
        const QString root = app.arguments().value(2);
        check(!root.isEmpty(), "checkpoint profile supplied");
        AppPaths writer(root + "/data", root + "/cache");
        sessions(writer, Phase::Write, states);
        const auto data = QCborValue::fromVariant(states).toCbor();
        QFile expected(root + "/expected.cbor");
        check(expected.open(QIODevice::WriteOnly) && expected.write(data) == data.size()
              && expected.flush(), "write independent snapshots");
        return 0;
    }
    QTemporaryDir cold;
    check(cold.isValid(), "cold restart profile created");
    check(QProcess::execute(app.applicationFilePath(), {"--checkpoint", cold.path()}) == 0,
          "checkpoint process exited successfully");
    AppPaths reader(cold.path() + "/data", cold.path() + "/cache");
    states = QCborValue::fromCbor(bytes(cold.filePath("expected.cbor"))).toVariant().toMap();
    sessions(reader, Phase::Read, states);
#endif
    AppPaths paths(directory.path()+"/data",directory.path()+"/cache");
    sessions(paths, Phase::Local, states);
    XoxGame xox; xox.play(0); xox.play(4); XoxGame xoxCopy;
    check(xoxCopy.restoreSnapshot(cbor(xox.snapshot())) && xoxCopy.board()==xox.board() && xoxCopy.currentPlayer()=="X","XOX resumes turn and board");
    auto invalid=xox.snapshot(); invalid["board"]=QStringList{"O","O","","","","","","",""};
    check(!xoxCopy.restoreSnapshot(cbor(invalid)),"XOX invalid turns rejected");
    check(xoxCopy.restoreSnapshot({{"board",QStringList{"X","O","X","X","O","O","O","X","X"}}}) && xoxCopy.status()=="draw" && xoxCopy.currentPlayer()=="X", "XOX completed draw preserves last player");
    xox.pause(); check(!xox.play(1),"XOX rejects paused move");
    TwentyFortyEightGame tiles;
    QVariantList board; for (int i=0;i<16;++i) board.append(i<4?2:0);
    check(tiles.restoreSnapshot({{"tiles",board},{"score",0},{"moves",0}}),"2048 deterministic board accepted");
    check(tiles.move("left") && tiles.score()==8 && tiles.tiles()[0].toInt()==4 && tiles.tiles()[1].toInt()==4,"2048 merges each pair once");
    auto tileState=tiles.snapshot(); tiles.pause(); check(!tiles.move("down") && tiles.snapshot()==tileState,"2048 paused input cannot mutate state");
    invalid=tileState; auto badTiles=board; badTiles[0]=3; invalid["tiles"]=badTiles;
    check(!tiles.restoreSnapshot(invalid),"2048 non-power tile rejected atomically");
    TwentyFortyEightGame bounded;
    constexpr int cap = std::numeric_limits<int>::max()/2, maxTile = 1<<26;
    QVariantList nearLimit; for (int i=0;i<16;++i) nearLimit.append(i<2 ? maxTile/2 : 0);
    check(bounded.restoreSnapshot({{"tiles",nearLimit},{"score",cap-1},{"moves",cap}}),"2048 near-limit state accepted");
    check(bounded.move("left") && bounded.score()==cap && bounded.moves()==cap && bounded.highestTile()==maxTile,"2048 merge saturates score and moves without overflow");
    TwentyFortyEightGame roundtrip;
    check(roundtrip.restoreSnapshot(cbor(bounded.snapshot())) && roundtrip.snapshot()==bounded.snapshot(),"2048 saturated state remains restorable");
    QVariantList terminal; for (int i=0;i<16;++i) terminal.append(i<2 ? maxTile : 0);
    check(bounded.restoreSnapshot({{"tiles",terminal},{"score",cap},{"moves",cap}}),"2048 maximum tiles restore");
    const auto terminalState = bounded.snapshot();
    check(!bounded.move("left") && bounded.snapshot()==terminalState,"2048 maximum tiles cannot merge past persisted limit");
    QVariantList fullBoard;
    for (int i=0;i<16;++i) fullBoard.append(i<2 ? maxTile : (((i/4+i%4)%2) ? 2 : 4));
    check(bounded.restoreSnapshot({{"tiles",fullBoard},{"score",cap},{"moves",cap}}) && bounded.gameOver(),"2048 full board with only capped pair correctly ends");
    MemoryMatchGame memory; memory.flip(0); MemoryMatchGame memoryCopy;
    check(memoryCopy.restoreSnapshot(cbor(memory.snapshot())) && memoryCopy.cards()==memory.cards(),"Memory restores selected card and layout");
    const auto cards=memory.cards(); int second=1; while(cards[second].toMap()["symbol"]==cards[0].toMap()["symbol"]) ++second;
    memory.flip(second); check(memory.locked(),"Memory mismatch fixture pending");
    check(memoryCopy.restoreSnapshot(cbor(memory.snapshot())) && !memoryCopy.locked(),"Memory pending mismatch settles on restore");
    for (const auto &card:memoryCopy.cards()) check(!card.toMap()["faceUp"].toBool(),"Memory pending mismatch cards hidden");
    MinesweeperGame mines; check(mines.openCell(0),"Mines first click safe"); mines.toggleFlag(80); mines.pause(); MinesweeperGame minesCopy; minesCopy.pause();
    check(minesCopy.restoreSnapshot(cbor(mines.snapshot())) && minesCopy.cells()==mines.cells(),"Mines restores hidden mine map and flags");
    check(minesCopy.snapshot()==mines.snapshot(),"Mines internal mine positions preserved");
    BlackjackGame blackjack; blackjack.start(); BlackjackGame handCopy;
    check(handCopy.restoreSnapshot(cbor(blackjack.snapshot())) && handCopy.playerCards()==blackjack.playerCards() && handCopy.dealerCards()==blackjack.dealerCards(),"Blackjack deck and hidden hole card resume");
    QVariantList deck; for (int token=0;token<52;++token) if (token!=0 && token!=13 && token!=8 && token!=21) deck.append(token);
    check(handCopy.restoreSnapshot({{"deck",deck},{"player",QVariantList{0,13}},{"dealer",QVariantList{8,21}},{"roundOver",false},{"message","your_turn"}}) && handCopy.playerValue()==12,"Blackjack ace values restore correctly");
    auto natural=blackjack.snapshot(); natural["player"]=QVariantList{0,9}; natural["dealer"]=QVariantList{8,21}; natural["deck"]=QVariantList{}; natural["roundOver"]=true; natural["message"]="blackjack_win";
    check(handCopy.restoreSnapshot(natural) && handCopy.playerValue()==21,"Blackjack natural terminal state restores without awarding twice");
    invalid=blackjack.snapshot(); auto player=invalid["player"].toList(); player[1]=player[0]; invalid["player"]=player;
    check(!handCopy.restoreSnapshot(invalid),"Blackjack duplicate card rejected");
    ReactionTapGame reaction; reaction.startRound(); ReactionTapGame reactionCopy;
    check(reactionCopy.restoreSnapshot(cbor(reaction.snapshot())) && reactionCopy.state()=="idle","Reaction active timing round invalidated on reopen");
    const QVariantMap oneRound{{"state", "result"}, {"rounds", 1}, {"lastMs", 210}, {"totalMs", 210}};
    check(reactionCopy.restoreSnapshot(cbor(oneRound)) && reactionCopy.averageMs() == 210,
          "Reaction single-round average equals the last time");
    const auto previousResult = reactionCopy.snapshot();
    invalid = oneRound;
    invalid["totalMs"] = 211;
    check(!reactionCopy.restoreSnapshot(cbor(invalid)) && reactionCopy.snapshot() == previousResult,
          "Reaction rejects an impossible first-round total without replacing the result");
    invalid["rounds"] = 2;
    invalid["totalMs"] = 3600211;
    check(!reactionCopy.restoreSnapshot(cbor(invalid)) && reactionCopy.snapshot() == previousResult,
          "Reaction rejects a previous round above the time limit");
    invalid["totalMs"] = 3600210;
    check(reactionCopy.restoreSnapshot(cbor(invalid)) && reactionCopy.averageMs() == 1800105,
          "Reaction accepts a previous round exactly at the time limit");
    GameSave store(&paths); store.activate("guard","1.1.0",1); store.set("builtin_state",QVariantMap{{"version",1},{"state",QVariantMap{{"board",QStringList{"invalid"}}}}});
    check(store.save(),"invalid builtin-state fixture written"); const QString path=paths.saves()+"/guard/autosave.lmgsave"; const auto original=bytes(path);
    XoxGame bad; bad.setSaveService(&store); bad.load(); bad.play(0); bad.save();
    check(!store.forceSave() && bytes(path)==original,"invalid builtin save remains protected from overwrite");
    GameSave legacy(&paths); legacy.activate("legacy_builtin","1.0.0",1); check(legacy.save(),"legacy empty autosave fixture");
    XoxGame converted; converted.setSaveService(&legacy); converted.load(); converted.play(0); wait(250);
    check(legacy.load() && legacy.contains("builtin_state"),"legacy empty autosave upgraded and action checkpoint written");
    qInfo()<<"PASS:"<<checks<<"builtin persistence assertions";
}
