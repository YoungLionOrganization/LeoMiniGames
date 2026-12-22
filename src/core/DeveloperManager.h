// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QObject>
#include <QDeadlineTimer>
#include <QTimer>
#include <QVariantMap>
#include <QUrl>
#include <QPointer>
#include <QQueue>
#include <functional>
#include "RccPackageInspector.h"
class QNetworkReply;
class CredentialStore;
class AppPaths; class GameRegistry; class PluginDiagnostics; class QNetworkAccessManager;
class DeveloperManager final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool authenticated READ authenticated NOTIFY changed)
    Q_PROPERTY(bool verifying READ verifying NOTIFY changed)
    Q_PROPERTY(bool hasSavedKey READ hasSavedKey NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)
    Q_PROPERTY(QVariantMap packageInfo READ packageInfo NOTIFY packageChanged)
    Q_PROPERTY(QVariantList deviceProfiles READ deviceProfiles CONSTANT)
    Q_PROPERTY(int selectedProfile READ selectedProfile NOTIFY profileChanged)
    Q_PROPERTY(QString profileName READ profileName NOTIFY profileChanged)
    Q_PROPERTY(qreal profileWidth READ profileWidth NOTIFY profileChanged)
    Q_PROPERTY(qreal profileHeight READ profileHeight NOTIFY profileChanged)
    Q_PROPERTY(qreal profileSafeTop READ profileSafeTop NOTIFY profileChanged)
    Q_PROPERTY(qreal profileSafeBottom READ profileSafeBottom NOTIFY profileChanged)
public:
    explicit DeveloperManager(AppPaths *paths,GameRegistry *games,PluginDiagnostics *diagnostics,QObject *parent=nullptr, QNetworkAccessManager *network=nullptr, CredentialStore *credentials=nullptr);
    ~DeveloperManager() override;
    bool authenticated() const; bool verifying()const{return m_verifying;} QString status()const{return m_status;} QString lastError()const{return m_error;} QVariantMap packageInfo()const{return m_packageInfo;}
    QVariantList deviceProfiles() const; int selectedProfile() const{return m_selectedProfile;} QString profileName() const; qreal profileWidth() const; qreal profileHeight() const; qreal profileSafeTop() const; qreal profileSafeBottom() const;
    Q_INVOKABLE void openDeveloperPortal();
    Q_INVOKABLE void selectDeviceProfile(int index);
    Q_INVOKABLE void verifyApiKey(const QString &apiKey, bool remember = false);
    Q_INVOKABLE void restoreSavedKey();
    Q_INVOKABLE void forgetSavedKey();
    bool hasSavedKey() const { return m_hasSavedKey; }
    Q_INVOKABLE bool importRcc(const QUrl &sourceFile);
    Q_INVOKABLE bool launchImported();
    Q_INVOKABLE void clearImported();
    void setPackageCloseGuard(std::function<bool(const QString &)> guard);
    Q_INVOKABLE void logout();
    Q_INVOKABLE QVariantMap settingsSchemaFor(const QString &id) const; Q_INVOKABLE QStringList localesFor(const QString &id) const; Q_INVOKABLE QString defaultLocaleFor(const QString &id) const; Q_INVOKABLE int saveVersionFor(const QString &id) const;
signals: void packageClosing(const QString &id); void changed(); void packageChanged(); void profileChanged(); void launchRequested(const QString &id,const QUrl &url,const QString &version);
private:
    void enqueueCredentialOperation(std::function<void()> operation);
    void finishCredentialOperation();
    QQueue<std::function<void()>> m_credentialOperations;
    bool m_credentialBusy = false;
    void saveVerifiedKey(const QString &key, quint64 generation);
    void setError(const QString &message); void setStatus(const QString &message); static QString sha256File(const QString &path); static bool safeKeyFormat(const QString &key);
    AppPaths *m_paths=nullptr; GameRegistry *m_games=nullptr; PluginDiagnostics *m_diagnostics=nullptr; QNetworkAccessManager *m_network=nullptr;
    CredentialStore *m_credentials = nullptr;
    QPointer<QNetworkReply> m_authReply;
    QDeadlineTimer m_sessionDeadline;
    qint64 m_expiresAt = 0;
    QTimer m_expiryTimer;
    quint64 m_authGeneration = 0;
    bool m_hasSavedKey = false;
    bool m_useCredentialStore = true;
    bool retireImported(bool replacing = false);
    std::function<bool(const QString &)> m_packageCloseGuard;
    bool m_clearing = false;
    bool m_authenticated=false,m_verifying=false; int m_selectedProfile=0; QString m_status,m_error,m_rccFile; QVariantMap m_packageInfo; RccPackageInspection m_inspection;
};
