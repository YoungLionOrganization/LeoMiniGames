#include "FakeNetwork.h"
#include "core/AppPaths.h"
#include "core/SettingsManager.h"
#include "core/ModManager.h"
#include "core/ThemeCatalogManager.h"
#include "core/ThemeManager.h"
#include "core/UpdateService.h"
#include "core/PackagePaths.h"
#include "core/ExternalGameRuntime.h"
#include "core/GameResources.h"
#include "core/GameRuntime.h"
#include "core/GameThemeFacade.h"
#include "core/PluginDiagnostics.h"
#include <QEventLoop>
#include <QGuiApplication>
#include <QQuickItem>
#include <QTimer>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDebug>
#include <QCryptographicHash>

static void reopenInstalledGame(ModManager &mods, ThemeManager &themes, const QString &id)
{
    GameRuntime api;
    GameResources resources;
    resources.activate(id);
    GameThemeFacade theme(&themes);
    PluginDiagnostics diagnostics;
    diagnostics.activate(id, mods.installedVersion(id), "ExternalRcc");
    QQuickItem container;
    ExternalGameRuntime runtime(&diagnostics);
    runtime.setServices({{"GameRuntime", &api}, {"GameResources", &resources}, {"ThemeRuntime", &theme}});

    QEventLoop loop;
    QObject::connect(&runtime, &ExternalGameRuntime::loaded, &loop, &QEventLoop::quit);
    QObject::connect(&runtime, &ExternalGameRuntime::failed, &loop, &QEventLoop::quit);
    QTimer::singleShot(15000, &loop, &QEventLoop::quit);
    runtime.loadAsync(&container, mods.entryUrl(id), id, false);
    if (runtime.status() == "loading") loop.exec();
    if (!runtime.item() || !diagnostics.lastError().isEmpty())
        qFatal("installed game failed after rejection: %s %s",
               qPrintable(runtime.lastError()), qPrintable(diagnostics.lastError()));
    runtime.unload();
}

int main(int argc,char **argv) {
 QTemporaryDir temp; qputenv("XDG_DATA_HOME",temp.path().toUtf8());qputenv("XDG_CONFIG_HOME",temp.path().toUtf8());
 QGuiApplication app(argc,argv);app.setOrganizationName("LMGTests");app.setApplicationName("CatalogOperations");app.setApplicationVersion("0.7.3");
 int count=0;auto check=[&](bool ok,const char *name){++count;if(!ok)qFatal("FAIL: %s",name);};
 check(argc==2,"fixtures supplied"); AppPaths paths(temp.path()+"/data",temp.path()+"/cache");SettingsManager settings(temp.filePath("settings.ini")); FakeNetwork network;
 const QString id="modern_v07_fixture";const QString folder=paths.mods()+"/"+id+"/old";QDir().mkpath(folder);
 const QString package=folder+"/"+id+".rcc";check(QFile::copy(QString::fromLocal8Bit(argv[1])+"/v0_7_modern.rcc",package),"seed installed package");
 QFile index(paths.mods()+"/installed.json");check(index.open(QIODevice::WriteOnly),"seed index");
 index.write(QJsonDocument(QJsonArray{QJsonObject{{"id",id},{"installed_version","0.7.0"},{"catalog_version","0.7.0"},{"file",package},{"entry","Main.qml"},{"save_version",1},{"api_version","0.7"}}}).toJson());index.close();
 ModManager mods(&paths,&settings,nullptr,&network);check(mods.isInstalled(id),"existing fixture loads");
 mods.refresh();const int requests=network.requests;mods.install(id);check(network.requests==requests,"install blocked during refresh");
 network.last->complete(QJsonDocument(QJsonObject{{"data",QJsonArray{QJsonObject{{"id",id},{"version","0.8.0"},{"save_version",2},{"api_version","0.8"},{"capabilities",QJsonArray{"network"}}}}}}).toJson());
 check(mods.saveVersionFor(id)==1,"catalog cannot promote installed save schema");check(!mods.networkAllowedFor(id),"catalog cannot grant installed network permission");
 mods.refresh();network.last->complete("{\"data\":{}}");check(mods.isInstalled(id)&&mods.count()==1&&!mods.error().isEmpty(),"malformed catalog preserves installed model");
 mods.refresh();network.last->complete(QJsonDocument(QJsonObject{{"data",QJsonArray{QJsonObject{{"id",id}},QJsonObject{{"id",id}}}}}).toJson());check(mods.count()==1&&!mods.error().isEmpty(),"duplicate catalog rejected atomically");
 mods.refresh();network.last->complete(R"({"data":[{"id":"catalog_only"}]})");check(mods.count()==2,"catalog-only entry seed");
 for (const QByteArray &invalid : {QByteArray(R"({"data":[{"id":"replacement"},42]})"),QByteArray(R"({"data":[{"name":"missing id"}]})"),QByteArray(R"({"data":[{"id":"../invalid"}]})")}) {
  mods.refresh();network.last->complete(invalid);check(mods.count()==2&&!mods.error().isEmpty(),"invalid mod row preserves entire catalog");
 }
 // The catalog may select a CDN, but a redirect cannot choose another origin.
 auto download = [&](const QString &url) {
     mods.refresh();
     QJsonObject item{{"id","redirect_fixture"},{"version","1.0.0"},
                      {"sha256",QString(64, 'a')},{"size_bytes",123},{"download_url",url}};
     network.last->complete(QJsonDocument(QJsonObject{{"data",QJsonArray{item}}}).toJson());
     auto *catalog = network.last;
     mods.install("redirect_fixture");
     return network.last == catalog ? nullptr : network.last;
 };
 const QString cdn = "https://cdn.example.invalid/package?token=fixture";
 auto *redirect = download(cdn);
 check(redirect && redirect->request().attribute(QNetworkRequest::RedirectPolicyAttribute).toInt()
       == QNetworkRequest::UserVerifiedRedirectPolicy, "package redirects require approval");
 int approved = 0;
 QObject::connect(redirect, &QNetworkReply::redirectAllowed, &app, [&]{ ++approved; });
 redirect->redirected(QUrl("https://cdn.example.invalid:443/next"));
 check(approved == 1 && !redirect->aborted, "authorized CDN redirect");
 redirect->redirected(QUrl("https://other.example.invalid/elsewhere"));
 check(approved == 1 && redirect->aborted, "cross-origin redirect blocked");
 for (const char *target : {"http://cdn.example.invalid/file", "https://cdn.example.invalid:9443/file",
                            "https://user@cdn.example.invalid/file", "https://127.0.0.1/file"}) {
     auto *reply = download(cdn);
     check(reply != nullptr, "restart after redirect rejection");
     reply->redirected(QUrl(target));
     check(reply->aborted, "unsafe redirect denied");
 }
 auto *failed = download(cdn);
 check(failed && failed->request().maximumRedirectsAllowed() == 5, "bounded redirect chain");
 failed->fail("Error transferring " + cdn);
 auto operationError = [&](const QString &gameId) -> QString {
     for (int row = 0; row < mods.count(); ++row) {
         const auto index = mods.index(row, 0);
         if (mods.data(index, ModManager::IdRole) == gameId)
             return mods.data(index, ModManager::ErrorRole).toString();
     }
     return QString{};
 };
 check(!operationError("redirect_fixture").isEmpty() && !operationError("redirect_fixture").contains("token="), "signed URL omitted from error");
 auto *loop = download(cdn);
 check(loop != nullptr, "start redirect loop fixture");
 loop->redirected(QUrl(cdn));
 check(loop->aborted, "redirect loop aborted");
 for (const char *url : {"https://192.168.1.1/file", "https://[::1]/file", "https://[fd00::1]/file",
                         "https://localhost./file", "https://device.local/file"})
     check(!download(url), "local package address rejected before request");
 const auto readBytes = [&](const QString &path) {
     QFile file(path);
     check(file.open(QIODevice::ReadOnly), "read package or mounted entry");
     return file.readAll();
 };
 ThemeManager installedThemes(&paths);
 const auto installedBytes = readBytes(package);
 const QUrl entry("qrc:/mods/modern_v07_fixture/Main.qml");
 const QString resource = ":" + entry.path();
 const auto originalQml = readBytes(resource);
 check(!originalQml.isEmpty(), "installed entry is readable before update");
 for (const QString &fixture : {QStringLiteral("unsupported_api"), QStringLiteral("unsupported_minimum"),
                                QStringLiteral("unsupported_capability")}) {
     const auto candidate = readBytes(QString::fromLocal8Bit(argv[1]) + "/" + fixture + ".rcc");
     const auto digest = QCryptographicHash::hash(candidate, QCryptographicHash::Sha256).toHex();
     const QJsonObject update{{"id", id}, {"version", "0.8.0"}, {"sha256", QString::fromLatin1(digest)},
                              {"size_bytes", candidate.size()}, {"download_url", "https://example.invalid/package.rcc"}};
     mods.refresh();
     network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{update}}}).toJson());
     const auto previousIndex = readBytes(index.fileName());
     const int before = network.requests;
     mods.install(id);
     check(network.requests == before + 1, "candidate reached package download");
     network.last->complete(candidate);
     const QString reason = fixture == "unsupported_capability" ? "fixture.unknown" : "Unsupported API version";
     check(operationError(id).contains(reason), "candidate rejected for manifest incompatibility");
     check(mods.installedVersion(id) == "0.7.0" && mods.saveVersionFor(id) == 1, "installed metadata preserved");
     check(mods.entryUrl(id) == entry && readBytes(resource) == originalQml, "original QML still mounted");
     check(readBytes(package) == installedBytes, "installed bytes unchanged");
     check(readBytes(index.fileName()) == previousIndex, "installed index unchanged");
     reopenInstalledGame(mods, installedThemes, id);
 }
 mods.setActiveGameId(id);mods.uninstall(id);check(mods.isInstalled(id)&&QFile::exists(package),"running package cannot uninstall");mods.setActiveGameId(QString{});
 QFile::remove(paths.mods()+"/installed.json");QDir().mkdir(paths.mods()+"/installed.json");mods.uninstall(id);check(mods.isInstalled(id)&&QFile::exists(package),"failed index removal restores package");
 QTemporaryDir outside;const QString sentinel=outside.path()+"/keep";QFile keep(sentinel);keep.open(QIODevice::WriteOnly);keep.write("protected");keep.close();
 check(QFile::link(outside.path(),paths.mods()+"/escape"),"symlink fixture");check(PackagePaths::directory(paths.mods(),"escape","key").isEmpty(),"symlink directory rejected");check(QFile::exists(sentinel),"outside sentinel preserved");
 FakeNetwork themesNetwork;ThemeCatalogManager themes(&paths,&settings,&installedThemes,nullptr,&themesNetwork);themes.refresh();themesNetwork.last->complete("{\"data\":[{\"id\":\"test_theme\"}]}");check(themes.count()==1,"theme catalog seed");
 themes.refresh();themesNetwork.last->complete("{\"data\":null}");check(themes.count()==1&&!themes.error().isEmpty(),"bad theme data retains model");
 for (const QByteArray &invalid : {QByteArray(R"({"data":[{"id":"replacement"},null]})"),QByteArray(R"({"data":[{"name":"missing id"}]})"),QByteArray(R"({"data":[{"id":"../invalid"}]})")}) {
  themes.refresh();themesNetwork.last->complete(invalid);check(themes.count()==1&&!themes.error().isEmpty(),"invalid theme row preserves entire catalog");
 }
 themes.refresh();
 QJsonObject theme{{"id","test_theme"},{"version","1.0.0"},{"sha256",QString(64, 'b')},
                   {"size_bytes",123},{"download_url",cdn}};
 themesNetwork.last->complete(QJsonDocument(QJsonObject{{"data",QJsonArray{theme}}}).toJson());
 themes.install("test_theme");
 auto *themeReply = themesNetwork.last;
 check(themeReply->request().attribute(QNetworkRequest::RedirectPolicyAttribute).toInt()
       == QNetworkRequest::UserVerifiedRedirectPolicy, "theme uses package redirect policy");
 themeReply->redirected(QUrl("https://other.example.invalid/theme"));
 check(themeReply->aborted, "theme redirect rejected");
 const auto checkMinimum = [&](auto &catalog, FakeNetwork &transport) {
     const auto attempt = [&](const QJsonValue &minimum, bool allowed) {
         QJsonObject item = theme;
         item.insert("min_app_version", minimum);
         catalog.refresh();
         transport.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{item}}}).toJson());
         const int before = transport.requests;
         catalog.install("test_theme");
         check(transport.requests == before + int(allowed), "catalog minimum enforced before download");
         if (allowed) transport.last->fail("fixture complete");
     };
     attempt("0.7.3suffix", false);
     attempt("bad", false);
     attempt("0.7", false);
     attempt(7, false);
     attempt("", false);
     attempt("0.7.4", false);
     attempt(QJsonValue::Undefined, true);
     attempt("0.7.3+build.1", true);
     app.setApplicationVersion("0.7.3-rc.2");
     attempt("0.7.3", false);
     attempt("0.7.3-rc.10", false);
     attempt("0.7.3-rc.1", true);
     app.setApplicationVersion("0.7.3");
 };
 checkMinimum(mods, network);
 checkMinimum(themes, themesNetwork);
 FakeNetwork updateNetwork;UpdateService updates(&settings,nullptr,&updateNetwork);updates.checkForUpdates();auto *old=updateNetwork.last;
 updates.setChannel("preview");updates.checkForUpdates();auto *newReply=updateNetwork.last;old->lateComplete("{}");check(updates.checking()&&newReply!=old,"stale update cannot consume new request");
 newReply->complete(R"({"ok":true,"data":{"schema":1,"provider_contract":"leominigames-update-v1","release":{"version":"0.7.4-rc.1","page_url":"https://leominigames.younglion.xyz/updates/release"}}})");check(updates.updateAvailable(),"preview accepts valid prerelease");
 updates.setChannel("stable");updates.checkForUpdates();updateNetwork.last->complete(R"({"ok":true,"data":{"schema":1,"provider_contract":"leominigames-update-v1","release":{"version":"0.7.4-rc.1","page_url":"https://leominigames.younglion.xyz/updates/release"}}})");check(!updates.updateAvailable()&&!updates.errorString().isEmpty(),"stable rejects prerelease");check(updates.downloadUrl().isEmpty()&&updates.releaseUrl().isEmpty(),"failed request clears old links");
 qInfo()<<"PASS:"<<count<<"catalog/update assertions";
}
