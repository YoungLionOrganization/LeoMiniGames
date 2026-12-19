// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include "GameSave.h"
#include <QPointer>

// Keep the host checkpoint and the active QML engine on one save payload.
class GameSaveSession final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString gameId READ gameId NOTIFY gameChanged)
    Q_PROPERTY(QString currentSlot READ currentSlot NOTIFY slotChanged)
    Q_PROPERTY(int schemaVersion READ schemaVersion NOTIFY gameChanged)
    Q_PROPERTY(int loadedSchemaVersion READ loadedSchemaVersion NOTIFY loadedChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
public:
    GameSaveSession(GameSave *host, QObject *owner) : QObject(owner), m_host(host)
    {
        connect(host, &GameSave::gameChanged, this, &GameSaveSession::gameChanged);
        connect(host, &GameSave::slotChanged, this, &GameSaveSession::slotChanged);
        connect(host, &GameSave::loadedChanged, this, &GameSaveSession::loadedChanged);
        connect(host, &GameSave::lastErrorChanged, this, &GameSaveSession::lastErrorChanged);
        connect(host, &GameSave::saved, this, &GameSaveSession::saved);
        connect(host, &GameSave::loaded, this, &GameSaveSession::loaded);
        connect(host, &GameSave::backupRestored, this, &GameSaveSession::backupRestored);
    }
    void retire()
    {
        if (m_host) disconnect(m_host, nullptr, this, nullptr);
        m_host.clear();
    }

    QString gameId() const
    {
        return m_host ? m_host->gameId() : QString{};
    }
    QString currentSlot() const
    {
        return m_host ? m_host->currentSlot() : QString{};
    }
    int schemaVersion() const
    {
        return m_host ? m_host->schemaVersion() : int{};
    }
    int loadedSchemaVersion() const
    {
        return m_host ? m_host->loadedSchemaVersion() : int{};
    }
    QString lastError() const
    {
        return m_host ? m_host->lastError() : QString{};
    }
    Q_INVOKABLE QVariant get(const QString &key) const
    {
        return m_host ? m_host->get(key) : QVariant{};
    }
    Q_INVOKABLE QVariant get(const QString &key, const QVariant &fallback) const
    {
        return m_host ? m_host->get(key, fallback) : fallback;
    }
    Q_INVOKABLE void set(const QString &key, const QVariant &value)
    {
        if (m_host) m_host->set(key, value);
    }
    Q_INVOKABLE void remove(const QString &key)
    {
        if (m_host) m_host->remove(key);
    }
    Q_INVOKABLE bool contains(const QString &key) const
    {
        return m_host && m_host->contains(key);
    }
    Q_INVOKABLE bool save()
    {
        return m_host && m_host->save();
    }
    Q_INVOKABLE bool save(const QString &slot)
    {
        return m_host && m_host->save(slot);
    }
    Q_INVOKABLE bool load()
    {
        return m_host && m_host->load();
    }
    Q_INVOKABLE bool load(const QString &slot)
    {
        return m_host && m_host->load(slot);
    }
    Q_INVOKABLE bool createSlot(const QString &slot)
    {
        return m_host && m_host->createSlot(slot);
    }
    Q_INVOKABLE bool deleteSlot(const QString &slot)
    {
        return m_host && m_host->deleteSlot(slot);
    }
    Q_INVOKABLE QStringList listSlots() const
    {
        return m_host ? m_host->listSlots() : QStringList{};
    }
    Q_INVOKABLE bool autosave()
    {
        return m_host && m_host->autosave();
    }
    Q_INVOKABLE bool forceSave()
    {
        return m_host && m_host->forceSave();
    }
    Q_INVOKABLE bool forceSave(const QString &slot)
    {
        return m_host && m_host->forceSave(slot);
    }
    Q_INVOKABLE bool restoreBackup(const QString &slot)
    {
        return m_host && m_host->restoreBackup(slot);
    }
    Q_INVOKABLE bool registerMigration(int fromVersion, int toVersion, const QJSValue &callback)
    {
        return m_host && m_host->registerMigration(fromVersion, toVersion, callback);
    }
    Q_INVOKABLE void clearMemory()
    {
        if (m_host) m_host->clearMemory();
    }
    Q_INVOKABLE bool hasStoredSlot(const QString &slot) const
    {
        return m_host && m_host->hasStoredSlot(slot);
    }
signals:
    void gameChanged();
    void slotChanged();
    void loadedChanged();
    void lastErrorChanged();
    void saved(const QString &slot);
    void loaded(const QString &slot);
    void backupRestored(const QString &slot);
private:
    QPointer<GameSave> m_host;
};
