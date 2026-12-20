// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "GameLifecycle.h"
#include "GameSave.h"
#include <QMetaObject>
#include <QMetaMethod>
#include <QScopeGuard>
#include <QScopedValueRollback>
GameLifecycle::GameLifecycle(QObject *parent) : QObject(parent) {}
QString GameLifecycle::gameId() const { return m_gameId; }
bool GameLifecycle::active() const { return m_object && !m_closed && !m_invoking.contains("unload"); }
void GameLifecycle::attach(QObject *gameObject, const QString &gameId) {
    ++m_generation; m_invoking.clear();
    m_object=gameObject; m_gameId=gameId; m_paused=false; m_started=false; m_closed=false;
    m_loadCompleted=false; m_startCompleted=false;
    emit gameChanged();
}
bool GameLifecycle::invoke(const char *method) {
    const QByteArray name(method);
    if (m_invoking.contains(name)) return false;
    const quint64 generation=m_generation;
    m_invoking.insert(name);
    const auto guard=qScopeGuard([this,name,generation]{if(m_generation==generation)m_invoking.remove(name);});
    if (!m_object) return true;
    const QMetaObject *meta=m_object->metaObject();
    for(int i=0;i<meta->methodCount();++i) {
        const QMetaMethod candidate=meta->method(i);
        if(candidate.name()==name && candidate.parameterCount()==0) {
            return QMetaObject::invokeMethod(m_object,method,Qt::DirectConnection);
        }
    }
    return true;
}
void GameLifecycle::load() {
    if(!active())return; const quint64 generation=m_generation;
    if(invoke("load") && generation==m_generation && active()) {
        m_loadCompleted=true;
        emit loaded();
    }
}
void GameLifecycle::start() {
    if(!active()||m_started)return; m_started=true; const quint64 generation=m_generation;
    if(invoke("start") && generation==m_generation && active()) {
        m_startCompleted=true;
        emit started();
    }
}
void GameLifecycle::pause() {
    if(!active()||m_paused)return; m_paused=true; const quint64 generation=m_generation;
    if(invoke("pause") && generation==m_generation && active() && m_paused)emit paused();
}
void GameLifecycle::resume() {
    if(!active()||!m_paused)return; m_paused=false; const quint64 generation=m_generation;
    if(invoke("resume") && generation==m_generation && active() && !m_paused)emit resumed();
}
bool GameLifecycle::suspendForBackground(GameSave &gameSave) {
    const auto session = m_generation;
    pause();
    if (session != m_generation) return true;
    background();
    return session != m_generation || checkpoint(gameSave);
}
void GameLifecycle::resumeFromBackground() {
    const auto session = m_generation;
    foreground();
    if (session == m_generation) resume();
}
void GameLifecycle::background() {
    if(!active())return; const quint64 generation=m_generation;
    if(invoke("background") && generation==m_generation && active())emit backgrounded();
}
void GameLifecycle::foreground() {
    if(!active())return; const quint64 generation=m_generation;
    if(invoke("foreground") && generation==m_generation && active())emit foregrounded();
}
void GameLifecycle::save() {
    if (active()) dispatchSave(nullptr);
}
bool GameLifecycle::dispatchSave(GameSave *checkpointStore) {
    // Keep the guard through both notifications and the disk commit. A nested
    // close must not treat an unfinished checkpoint as durable.
    const auto generation = m_generation;
    if (m_savingGeneration == generation) return false;
    const QScopedValueRollback<quint64> saving(m_savingGeneration, generation);
    if (invoke("save") && generation == m_generation && active()) emit saveRequested();
    if (!checkpointStore || generation != m_generation) return true;
    GameSave &gameSave = *checkpointStore;
    if (!readyForCheckpoint(gameSave)) return true;
    return gameSave.forceSave();
}
bool GameLifecycle::readyForCheckpoint(const GameSave &gameSave) const {
    return active() && m_loadCompleted && m_startCompleted &&
           !m_invoking.contains("load") && !m_invoking.contains("start") &&
           !m_gameId.isEmpty() && m_gameId==gameSave.gameId();
}
bool GameLifecycle::checkpoint(GameSave &gameSave) {
    // Opening a game activates its save store before QML creation. If creation
    // fails, no lifecycle is attached and its empty snapshot must never be
    // committed by a host background/close event. Explicit SDK saves remain
    // independent of this host-owned checkpoint.
    if(!readyForCheckpoint(gameSave)) return true;
    return dispatchSave(&gameSave);
}
void GameLifecycle::close() {
    if(!m_object||m_closed)return; m_closed=true; const quint64 generation=m_generation;
    if(invoke("close") && generation==m_generation)emit closed();
}
void GameLifecycle::unload() {
    if(!m_object&&m_gameId.isEmpty())return; const quint64 generation=m_generation;
    if(!invoke("unload")||generation!=m_generation)return;
    m_object.clear();m_gameId.clear();m_paused=false;m_started=false;m_closed=true;
    m_loadCompleted=false;m_startCompleted=false;
    m_invoking.clear();const quint64 retired=++m_generation;
    emit unloaded();
    if(retired==m_generation)emit gameChanged();
}
