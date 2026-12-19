// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QObject>
#include <QString>
class GameLifecycle;
class GameLifecycleFacade final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY gameChanged)
public:
    explicit GameLifecycleFacade(GameLifecycle *lifecycle, QObject *parent = nullptr);
    GameLifecycleFacade *createSession(QObject *owner) const { return new GameLifecycleFacade(m_lifecycle, owner); }
    void retire();
    QString gameId() const;
    Q_INVOKABLE void load();
    Q_INVOKABLE void start();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE void background();
    Q_INVOKABLE void foreground();
    Q_INVOKABLE void save();
    Q_INVOKABLE void close();
    Q_INVOKABLE void unload();
signals:
    void gameChanged();
    void loaded();
    void started();
    void paused();
    void resumed();
    void backgrounded();
    void foregrounded();
    void saveRequested();
    void closed();
    void unloaded();
private:
    GameLifecycle *m_lifecycle = nullptr;
};
