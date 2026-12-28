// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "DeveloperManager.h"
#include "CredentialStore.h"
#include "PackageCompatibility.h"
#include <QScopeGuard>
#include "NetworkSafety.h"
#include <qtkeychain/keychain.h>
#include <QDateTime>
#include <QUuid>
#include <QSslSocket>
#include "AppPaths.h"
#include "GameRegistry.h"
#include "GameRuntime.h"
#include "PluginDiagnostics.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QtGlobal>
namespace { constexpr qint64 kMaxRccBytes=64LL*1024LL*1024LL; constexpr qint64 kMaxAuthResponse=512LL*1024LL; const QUrl kPortal(QStringLiteral("https://leominigames.younglion.xyz/developer/")); const QUrl kVerify(QStringLiteral("https://leominigames.younglion.xyz/api/v1/developer/auth/verify")); }
namespace {
const QString kCredentialService = QStringLiteral("xyz.younglion.leominigames.developer");
const QString kCredentialKey = QStringLiteral("developer-api-key");
void configureCredentialJob(QKeychain::Job *job) {
    job->setKey(kCredentialKey);
    job->setInsecureFallback(false);
}
class SystemCredentialStore final : public CredentialStore {
public:
    using CredentialStore::CredentialStore;
    void read(Callback callback) override {
        auto *job = new QKeychain::ReadPasswordJob(kCredentialService, this); configureCredentialJob(job);
        connect(job, &QKeychain::Job::finished, this, [job, callback] { callback({job->error()==QKeychain::NoError, job->error()==QKeychain::EntryNotFound, job->textData()}); });
        job->start();
    }
    void write(const QString &value, Callback callback) override {
        auto *job = new QKeychain::WritePasswordJob(kCredentialService, this); configureCredentialJob(job); job->setTextData(value);
        connect(job, &QKeychain::Job::finished, this, [job, callback] { callback({job->error()==QKeychain::NoError, false, QString{}}); });
        job->start();
    }
    void erase(Callback callback) override {
        auto *job = new QKeychain::DeletePasswordJob(kCredentialService, this); configureCredentialJob(job);
        connect(job, &QKeychain::Job::finished, this, [job, callback] { callback({job->error()==QKeychain::NoError, job->error()==QKeychain::EntryNotFound, QString{}}); });
        job->start();
    }
};
}

DeveloperManager::DeveloperManager(AppPaths *paths, GameRegistry *games, PluginDiagnostics *diagnostics,
                                   QObject *parent, QNetworkAccessManager *network, CredentialStore *credentials)
    : QObject(parent), m_paths(paths), m_games(games), m_diagnostics(diagnostics),
      m_network(network ? network : new QNetworkAccessManager(this)), m_useCredentialStore(network == nullptr || credentials != nullptr)
{
    setStatus(tr("Developer Mode is locked."));
    m_expiryTimer.setSingleShot(true);
    m_expiryTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_expiryTimer, &QTimer::timeout, this, [this] {
        if (!m_authenticated) return;
        m_authenticated = false;
        ++m_authGeneration;
        m_verifying = false;
        setStatus(tr("Developer Mode is locked."));
    });
    // Injected transports are for isolated tests and must not touch real credentials.
    m_credentials = credentials ? credentials : new SystemCredentialStore(this);
    if (m_useCredentialStore) QTimer::singleShot(0, this, &DeveloperManager::restoreSavedKey);
}

bool DeveloperManager::authenticated() const
{
    // A suspended event loop can delay timer delivery. Check both elapsed time
    // and the absolute expiry before every privileged operation.
    return m_authenticated && !m_sessionDeadline.hasExpired()
        && QDateTime::currentMSecsSinceEpoch() < m_expiresAt;
}

DeveloperManager::~DeveloperManager(){m_packageCloseGuard=nullptr;clearImported();}
QVariantList DeveloperManager::deviceProfiles() const{return {QVariantMap{{"name","Current window"},{"width",0},{"height",0},{"safeTop",0},{"safeBottom",0}},QVariantMap{{"name","Small Android Phone"},{"width",360},{"height",640},{"safeTop",24},{"safeBottom",24}},QVariantMap{{"name","Large Android Phone"},{"width",412},{"height",915},{"safeTop",32},{"safeBottom",24}},QVariantMap{{"name","Tablet"},{"width",800},{"height",1280},{"safeTop",24},{"safeBottom",24}},QVariantMap{{"name","Desktop 1366x768"},{"width",1366},{"height",768},{"safeTop",0},{"safeBottom",0}},QVariantMap{{"name","Desktop 1920x1080"},{"width",1920},{"height",1080},{"safeTop",0},{"safeBottom",0}},QVariantMap{{"name","Ultrawide"},{"width",2560},{"height",1080},{"safeTop",0},{"safeBottom",0}},QVariantMap{{"name","Landscape mobile"},{"width",915},{"height",412},{"safeTop",0},{"safeBottom",16},{"safeLeft",44},{"safeRight",0}}};}

QString DeveloperManager::profileName() const { const QVariantList p=deviceProfiles(); return m_selectedProfile>=0&&m_selectedProfile<p.size()?p.at(m_selectedProfile).toMap().value(QStringLiteral("name")).toString():QStringLiteral("Current window"); }
qreal DeveloperManager::profileWidth() const { const QVariantList p=deviceProfiles(); return m_selectedProfile>=0&&m_selectedProfile<p.size()?p.at(m_selectedProfile).toMap().value(QStringLiteral("width")).toReal():0.0; }
qreal DeveloperManager::profileHeight() const { const QVariantList p=deviceProfiles(); return m_selectedProfile>=0&&m_selectedProfile<p.size()?p.at(m_selectedProfile).toMap().value(QStringLiteral("height")).toReal():0.0; }
qreal DeveloperManager::profileSafeTop() const { const QVariantList p=deviceProfiles(); return m_selectedProfile>=0&&m_selectedProfile<p.size()?p.at(m_selectedProfile).toMap().value(QStringLiteral("safeTop")).toReal():0.0; }
qreal DeveloperManager::profileSafeBottom() const { const QVariantList p=deviceProfiles(); return m_selectedProfile>=0&&m_selectedProfile<p.size()?p.at(m_selectedProfile).toMap().value(QStringLiteral("safeBottom")).toReal():0.0; }
void DeveloperManager::selectDeviceProfile(int index){const int max=deviceProfiles().size()-1;const int v=qBound(0,index,max);if(m_selectedProfile==v)return;m_selectedProfile=v;emit profileChanged();}
void DeveloperManager::setError(const QString&m){m_error=m;if(!m.isEmpty()&&m_diagnostics)m_diagnostics->log(QStringLiteral("error"),m,QStringLiteral("DeveloperManager"),0);emit changed();} void DeveloperManager::setStatus(const QString&m){m_status=m;emit changed();}
void DeveloperManager::openDeveloperPortal(){QDesktopServices::openUrl(kPortal);}
bool DeveloperManager::safeKeyFormat(const QString&key){static const QRegularExpression re(QStringLiteral("^lmg_[0-9a-f]{12}_[A-Za-z0-9_-]{40,60}$"));return re.match(key).hasMatch();}
void DeveloperManager::enqueueCredentialOperation(std::function<void()> operation)
{
    m_credentialOperations.enqueue(std::move(operation));
    if (m_credentialBusy) return;
    m_credentialBusy = true;
    m_credentialOperations.dequeue()();
}
void DeveloperManager::finishCredentialOperation()
{
    m_credentialBusy = false;
    if (m_credentialOperations.isEmpty()) return;
    m_credentialBusy = true;
    m_credentialOperations.dequeue()();
}

void DeveloperManager::restoreSavedKey()
{
    if (!m_useCredentialStore || m_verifying || authenticated()) return;
    m_expiryTimer.stop();
    m_authenticated = false;
    const quint64 generation = ++m_authGeneration;
    m_verifying = true; emit changed();
    enqueueCredentialOperation([this, generation] {
        m_credentials->read([this, generation, lifetime = QPointer<DeveloperManager>(this)](CredentialResult result) {
            if (!lifetime) return;
            auto done = qScopeGuard([this] { finishCredentialOperation(); });
            if (generation != m_authGeneration) return;
            m_verifying = false;
            if (result.ok && safeKeyFormat(result.value)) {
                m_hasSavedKey = true; verifyApiKey(result.value, false);
            } else { m_hasSavedKey = false; emit changed(); }
        });
    });
}
void DeveloperManager::saveVerifiedKey(const QString &key, quint64 generation)
{
    if (!m_useCredentialStore) return;
    m_verifying = true; emit changed();
    enqueueCredentialOperation([this, key, generation] {
        if (generation != m_authGeneration) { finishCredentialOperation(); return; }
        m_credentials->write(key, [this, generation, lifetime = QPointer<DeveloperManager>(this)](CredentialResult result) {
            if (!lifetime) return;
            auto done = qScopeGuard([this] { finishCredentialOperation(); });
            if (generation != m_authGeneration) return;
            m_verifying = false;
            if (result.ok) {
                m_hasSavedKey = true;
                setStatus(tr("Developer Mode active. API key saved in the system credential store."));
            } else setError(tr("Developer Mode is active, but the system credential store could not save the key. Unlock your keyring and try again."));
            emit changed();
        });
    });
}
void DeveloperManager::forgetSavedKey()
{
    if (!m_useCredentialStore) return;
    const quint64 generation = m_authGeneration;
    enqueueCredentialOperation([this, generation] {
        m_credentials->erase([this, generation, lifetime = QPointer<DeveloperManager>(this)](CredentialResult result) {
            if (!lifetime) return;
            auto done = qScopeGuard([this] { finishCredentialOperation(); });
            if (generation != m_authGeneration) return;
            if (result.ok || result.notFound) { m_hasSavedKey = false; emit changed(); }
            else setError(tr("The saved key could not be removed. Unlock your system keyring and try again."));
        });
    });
}

void DeveloperManager::verifyApiKey(const QString &apiKey, bool remember)
{
    if (m_verifying) return;
    const QString key = apiKey.trimmed();
    if (!safeKeyFormat(key)) { setError(tr("Invalid developer API-key format.")); return; }
    const quint64 generation = ++m_authGeneration;
    m_expiryTimer.stop();
    m_authenticated = false;
    m_verifying = true;
    m_error.clear();
    setStatus(tr("Verifying developer account…"));
    if (generation != m_authGeneration) return;
    QNetworkRequest req(kVerify);
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("Authorization", QByteArrayLiteral("Bearer ") + key.toUtf8());
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("LeoMiniGames/%1 DeveloperLab").arg(QCoreApplication::applicationVersion()));
    req.setTransferTimeout(15000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    QNetworkReply *reply = m_network->get(req);
    m_authReply = reply;
    NetworkSafety::boundJsonReply(reply, kMaxAuthResponse);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, remember, key] {
        reply->deleteLater();
        if (generation != m_authGeneration) return;
        m_authReply.clear();
        m_verifying = false;
        const QByteArray payload = reply->read(kMaxAuthResponse + 1);
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool redirected = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid();
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &error);
        if (redirected || reply->error() != QNetworkReply::NoError || http != 200 ||
            reply->property("lmgResponseTooLarge").toBool() || payload.size() > kMaxAuthResponse ||
            error.error != QJsonParseError::NoError || !doc.isObject()) {
            setStatus(tr("Developer Mode is locked."));
            // Do not echo arbitrary server text or credential-bearing URLs into logs.
            setError(!QSslSocket::supportsSsl() ? tr("TLS support is unavailable. Install a build containing the TLS runtime.") :
                     tr("Developer credential verification failed (HTTP %1).").arg(http));
            if (generation == m_authGeneration && (http == 401 || http == 403)) forgetSavedKey();
            return;
        }
        const QJsonObject data = doc.object().value(QStringLiteral("data")).toObject();
        if (!data.value(QStringLiteral("authenticated")).toBool(false) ||
            !data.value(QStringLiteral("key")).isObject() || !data.value(QStringLiteral("developer")).isObject()) {
            setStatus(tr("Developer Mode is locked."));
            setError(tr("Developer credential response did not match the expected API contract."));
            return;
        }
        constexpr qint64 maxSessionMs = 15 * 60 * 1000;
        const auto expiry = data.value(QStringLiteral("key")).toObject().value(QStringLiteral("expires_at"));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        m_expiresAt = now + maxSessionMs;
        if (!expiry.isUndefined() && !expiry.isNull()) {
            const auto end = QDateTime::fromString(expiry.toString(), Qt::ISODateWithMs);
            if (!end.isValid() || end.timeSpec() == Qt::LocalTime || end.toMSecsSinceEpoch() <= now) {
                setStatus(tr("Developer Mode is locked."));
                return;
            }
            m_expiresAt = qMin(m_expiresAt, end.toMSecsSinceEpoch());
        }
        const int lifetime = static_cast<int>(m_expiresAt - now);
        m_sessionDeadline = QDeadlineTimer(lifetime, Qt::PreciseTimer);
        m_expiryTimer.start(lifetime);
        m_authenticated = true;
        m_error.clear();
        setStatus(tr("Developer Mode active."));
        if (remember && generation == m_authGeneration && authenticated()) saveVerifiedKey(key, generation);
        emit changed();
    });
}
QString DeveloperManager::sha256File(const QString&p){QFile f(p);if(!f.open(QIODevice::ReadOnly))return QString();QCryptographicHash h(QCryptographicHash::Sha256);while(!f.atEnd())h.addData(f.read(1024*1024));return QString::fromLatin1(h.result().toHex());}
bool DeveloperManager::importRcc(const QUrl &sourceFile)
{
    if(!authenticated()){setError(QStringLiteral("Authenticate a developer account before importing local RCC packages."));return false;}if(!sourceFile.isLocalFile()){setError(QStringLiteral("Developer Lab accepts local RCC files only."));return false;}const QString source=sourceFile.toLocalFile();const QFileInfo info(source);if(!info.isFile()||info.size()<=0||info.size()>kMaxRccBytes){setError(QStringLiteral("RCC file is missing, empty, or exceeds 64 MiB."));return false;}
    if (m_clearing) return false;
    const QString digest = sha256File(source);
    if (digest.size() != 64) {
        setError(QStringLiteral("Could not hash local RCC package."));
        return false;
    }
    // Equal bytes may be reimported while an older session still owns its file.
    const QString dir = m_paths->cache() + QStringLiteral("/developer-lab");
    const QString copy = dir + QLatin1Char('/') + QUuid::createUuid().toString(QUuid::WithoutBraces)
        + QStringLiteral(".rcc");
    if (!QDir().mkpath(dir) || !QFile::copy(source, copy)) {
        setError(QStringLiteral("Could not create a session copy of the RCC package."));
        return false;
    }
    auto discard = qScopeGuard([&] { QFile::remove(copy); });
    if (sha256File(copy) != digest) {
        setError(QStringLiteral("Could not create a verified session copy of the RCC package."));
        return false;
    }
    const RccPackageInspection inspection = RccPackageInspector::inspect(copy);
    if (!inspection.valid) {
        setError(QStringLiteral("RCC validation failed: %1").arg(inspection.error));
        return false;
    }
    const QString compatibilityError = PackageCompatibility::error(inspection.manifest);
    if (!compatibilityError.isEmpty()) {
        setError(QStringLiteral("RCC API compatibility failed: %1").arg(compatibilityError));
        return false;
    }
    if (m_games && !m_games->versionFor(inspection.packageId).isEmpty()) {
        setError(QStringLiteral("Local package id collides with an installed or built-in game."));
        return false;
    }
    if (!RccPackageInspector::mount(copy, inspection)) {
        setError(QStringLiteral("Validated RCC could not be mounted."));
        return false;
    }
    if (!retireImported(true)) {
        RccPackageInspector::unmount(copy, inspection);
        return false;
    }
    discard.dismiss();
    m_rccFile=copy;m_inspection=inspection;const QJsonObject m=inspection.manifest;QStringList locales;for(const QJsonValue&v:m.value(QStringLiteral("locales")).toArray())locales<<v.toString();QStringList capabilities;for(const QJsonValue&v:m.value(QStringLiteral("capabilities")).toArray())capabilities<<v.toString();m_packageInfo={{QStringLiteral("id"),inspection.packageId},{QStringLiteral("version"),m.value(QStringLiteral("version")).toString(QStringLiteral("dev"))},{QStringLiteral("packageFormat"),m.value(QStringLiteral("package_format")).toString(QStringLiteral("rcc-v1"))},{QStringLiteral("entry"),inspection.entryPath},{QStringLiteral("apiVersion"),m.value(QStringLiteral("api_version")).toString(QStringLiteral("legacy"))},{QStringLiteral("minApiVersion"),m.value(QStringLiteral("min_api_version")).toString()},{QStringLiteral("capabilities"),capabilities},{QStringLiteral("publisher"),m.value(QStringLiteral("publisher")).toString(m.value(QStringLiteral("author")).toString(QStringLiteral("Local developer")))},{QStringLiteral("publisherTrust"),QStringLiteral("local-unverified")},{QStringLiteral("mountMode"),inspection.legacyLayout?QStringLiteral("legacy"):QStringLiteral("canonical")},{QStringLiteral("resourceCount"),inspection.resources.size()},{QStringLiteral("locales"),locales},{QStringLiteral("defaultLocale"),m.value(QStringLiteral("default_locale")).toString(QStringLiteral("en"))},{QStringLiteral("saveVersion"),qMax(1,m.value(QStringLiteral("save_version")).toInt(1))},{QStringLiteral("nativeRequested"),m.value(QStringLiteral("native")).toBool(false)||m.value(QStringLiteral("plugin_level")).toInt(1)>=3},{QStringLiteral("nativeGranted"),false},{QStringLiteral("sha256"),digest}};m_error.clear();setStatus(QStringLiteral("Local RCC validated and mounted for this session."));emit packageChanged();return true;
}
bool DeveloperManager::launchImported(){if(!authenticated()){setError(tr("Authenticate before running a local package."));return false;}if(m_rccFile.isEmpty()||!m_inspection.valid){setError(QStringLiteral("Import a valid RCC first."));return false;}emit launchRequested(m_inspection.packageId,QUrl(QStringLiteral("qrc:/mods/%1/%2").arg(m_inspection.packageId,m_inspection.entryPath)),m_packageInfo.value(QStringLiteral("version")).toString());return true;}
void DeveloperManager::setPackageCloseGuard(std::function<bool(const QString &)> guard) { m_packageCloseGuard=guard; }
void DeveloperManager::clearImported() { retireImported(); }
bool DeveloperManager::retireImported(bool replacing)
{
    if (m_clearing) return false;
    m_clearing = true;
    if (m_inspection.valid && m_packageCloseGuard && !m_packageCloseGuard(m_inspection.packageId)) {
        m_clearing=false;
        setError(tr("Close the running game successfully before retiring its package."));
        return false;
    }
    if (m_inspection.valid) emit packageClosing(m_inspection.packageId);
    const QString file = m_rccFile;
    const RccPackageInspection inspection = m_inspection;
    // Release the old resource namespace before the next launch. Defer only file deletion.
    if (inspection.valid) RccPackageInspector::unmount(file, inspection);
    if (!file.isEmpty()) QTimer::singleShot(0, QCoreApplication::instance(), [file] {
        QFile::remove(file);
    });
    m_rccFile.clear(); m_inspection=RccPackageInspection{}; m_packageInfo.clear();
    if (!replacing) emit packageChanged();
    m_clearing = false;
    return true;
}

void DeveloperManager::logout()
{
    if (!retireImported()) return;
    m_expiryTimer.stop();
    ++m_authGeneration; // Invalidate any pending network/keychain completion first.
    if (m_authReply) { m_authReply->abort(); m_authReply.clear(); }
    m_authenticated = false;
    m_verifying = false;
    m_error.clear();
    setStatus(tr("Developer Mode is locked."));
    forgetSavedKey();
    emit changed();
}

QVariantMap DeveloperManager::settingsSchemaFor(const QString&id)const{return id==m_inspection.packageId?m_inspection.manifest.value(QStringLiteral("settings_schema")).toObject().toVariantMap():QVariantMap{};} QStringList DeveloperManager::localesFor(const QString&id)const{QStringList r;if(id==m_inspection.packageId)for(const QJsonValue&v:m_inspection.manifest.value(QStringLiteral("locales")).toArray())r<<v.toString();return r;} QString DeveloperManager::defaultLocaleFor(const QString&id)const{return id==m_inspection.packageId?m_inspection.manifest.value(QStringLiteral("default_locale")).toString(QStringLiteral("en")):QStringLiteral("en");} int DeveloperManager::saveVersionFor(const QString&id)const{return id==m_inspection.packageId?qMax(1,m_inspection.manifest.value(QStringLiteral("save_version")).toInt(1)):1;}
