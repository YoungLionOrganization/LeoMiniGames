// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QByteArray>

class GameSave;

class GameLifecycle final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY gameChanged)
public:
    explicit GameLifecycle(QObject *parent = nullptr);
    QString gameId() const;
    // Host-only application transitions.
    quint64 generation() const { return m_generation; }
    bool suspendForBackground(GameSave &gameSave);
    void resumeFromBackground();
    // Host-only checkpoint: never persist an incompletely initialized session.
    bool checkpoint(GameSave &gameSave);
    Q_INVOKABLE void attach(QObject *gameObject, const QString &gameId);
    Q_INVOKABLE void load(); Q_INVOKABLE void start(); Q_INVOKABLE void pause(); Q_INVOKABLE void resume();
    Q_INVOKABLE void background(); Q_INVOKABLE void foreground(); Q_INVOKABLE void save(); Q_INVOKABLE void close(); Q_INVOKABLE void unload();
signals:
    void gameChanged(); void loaded(); void started(); void paused(); void resumed(); void backgrounded(); void foregrounded(); void saveRequested(); void closed(); void unloaded();
private:
    bool invoke(const char *method);
    bool active() const;
    bool dispatchSave(GameSave *checkpointStore);
    bool readyForCheckpoint(const GameSave &gameSave) const;
    quint64 m_generation = 0;
    quint64 m_savingGeneration = 0;
    QSet<QByteArray> m_invoking;
    bool m_paused = false;
    bool m_started = false;
    bool m_loadCompleted = false;
    bool m_startCompleted = false;
    bool m_closed = false;
    QPointer<QObject> m_object; QString m_gameId;
};
