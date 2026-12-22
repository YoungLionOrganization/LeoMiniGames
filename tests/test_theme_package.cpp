#include "core/ThemeManager.h"
#include "core/ThemeCatalogManager.h"
#include "core/SettingsManager.h"
#include "FakeNetwork.h"
#include <QJsonDocument>
#include <QJsonArray>
#include "core/AppPaths.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QSettings>
#include <QFile>
#include <QDir>
#include <QCryptographicHash>
#include <QDebug>
#include <QUrl>
int main(int argc,char **argv) {
 QTemporaryDir data;qputenv("XDG_DATA_HOME",data.path().toUtf8());QCoreApplication app(argc,argv);app.setOrganizationName("LMGTests");app.setApplicationName("ThemePackage");
 int count=0;auto check=[&](bool ok,const char *name){++count;if(!ok)qFatal("FAIL: %s",name);};check(argc==2,"fixtures supplied");
 QSettings::setDefaultFormat(QSettings::IniFormat);
 QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,data.path());
 AppPaths paths(data.path()+"/data",data.path()+"/cache");ThemeManager themes(&paths);const QString source=QString::fromLocal8Bit(argv[1])+"/valid.rcc";
 check(themes.number("metric.duration.fast")==110,"duration is milliseconds rather than a substring ratio");
 check(themes.number("alias.motion.standard.duration")==180,"aliased animation duration retains milliseconds");
 check(themes.number("alias.game.reaction.pulseDuration")==300,"game animation duration retains milliseconds");
 check(themes.number("alias.modCard.progressHeight")==5,"progress geometry is not a normalized progress value");
 check(themes.number("alias.progress.maxHeight")==1024,"progress maximum height retains layout units");
 check(themes.number("metric.ratio.50")==0.5,"actual ratios remain normalized");
 QFile file(source);check(file.open(QIODevice::ReadOnly),"fixture bytes");const QString hash=QString::fromLatin1(QCryptographicHash::hash(file.readAll(),QCryptographicHash::Sha256).toHex());
 const QString mounted=":/__lmgtheme/"+hash.left(24)+"/theme/theme.json";
 check(!themes.installThemeRcc(source,hash,"other_theme","1.0.0",1),"catalog ID mismatch rejected");check(!QFile::exists(mounted),"rejected identity unmounts exact resource root");
 check(!themes.installThemeRcc(source,hash,"test_theme","2.0.0",1),"catalog version mismatch rejected");
 check(!themes.installThemeRcc(source,hash,"test_theme","1.0.0",2),"catalog API mismatch rejected");
 check(themes.installThemeRcc(source,hash,"test_theme","1.0.0",1),"matching candidate installed");check(QFile::exists(mounted),"installed resources mounted");
 check(themes.installedVersion("test_theme")=="1.0.0","installed version truthful");
 {
   SettingsManager settings(data.filePath("settings.ini"));
   FakeNetwork network;
   ThemeCatalogManager catalog(&paths, &settings, &themes, nullptr, &network);
   const auto offersUpdate = [&](const QString &version) {
       catalog.refresh();
       const QJsonObject row{{"id", "test_theme"}, {"version", version}};
       network.last->complete(QJsonDocument(QJsonObject{{"data", QJsonArray{row}}}).toJson());
       return catalog.updateAvailable("test_theme");
   };
   check(!offersUpdate("1.0.0-rc.1"), "prerelease precedes installed release");
   check(!offersUpdate("1.0.0+build.2"), "build metadata does not change precedence");
   check(!offersUpdate("2.0.0suffix"), "malformed theme update ignored");
   check(offersUpdate("1.0.1-rc.1"), "newer prerelease recognized");
 }
 check(!themes.installThemeRcc(source,hash,"other_theme","1.0.0",1),"cached hash still validates identity");
 check(!themes.installThemeRcc(QString::fromLocal8Bit(argv[1])+"/outside.rcc"),"resources outside theme namespace rejected");
 for(const QString &name:{QStringLiteral("cycle"),QStringLiteral("bad_api"),QStringLiteral("bad_version")})
   check(!themes.installThemeRcc(QString::fromLocal8Bit(argv[1])+"/"+name+".rcc"),"bad aliases, API types and versions rejected");
 check(themes.applyTheme("test_theme"),"apply installed theme");
 const QString asset=themes.stringValue("alias.asset.test");
 check(asset.startsWith("qrc:/__lmgtheme/")&&QFile::exists(QString(":")+QUrl(asset).path()),"aliased theme asset resolves relative to owning RCC");
 const QVariantMap surface=themes.surface("surface.card");
 check(surface.contains("radius")&&surface.contains("borderWidth"),"partial surface inherits default geometry");
 check(surface.value("gradient").toMap().value("start")=="#112233"&&surface.value("gradient").toMap().contains("end"),"partial nested gradient inherits default stops");
 check(surface.value("texture")==asset,"surface token asset uses resolved RCC URL");
 check(themes.color("color.background")==QColor("#112233"),"active token applied");
 check(themes.removeTheme("test_theme"),"remove theme");
 check(themes.activeThemeId()=="younglion.bronze-espresso"&&themes.number("alias.card.radius")>0,"active removal returns to complete built-in theme");check(!QFile::exists(mounted)&&!themes.isInstalled("test_theme"),"remove actually unmounts and updates model");
 for(const QString &name:{QStringLiteral("legacy_outside"),QStringLiteral("legacy_bad_id"),QStringLiteral("legacy_bad_data"),QStringLiteral("qml_payload")})
   check(!themes.installThemeRcc(QString::fromLocal8Bit(argv[1])+"/"+name+".rcc"),"legacy boundaries, identity, literal data and canonical no-code policy remain enforced");
 check(themes.installThemeRcc(QString::fromLocal8Bit(argv[1])+"/legacy_data.rcc",{},"legacy_data","1.0.1",1),"legacy JSON is adapted without loading companion QML");
 check(themes.applyTheme("legacy_data"),"legacy theme can be selected");
 check(themes.color("color.primary")==QColor("#2468ac")&&themes.color("color.background")==QColor("#102030"),"legacy semantic colors drive current host aliases");
 check(themes.number("metric.radius.md")==17&&themes.number("alias.motion.standard.duration")==180,"legacy geometry overrides preserve complete default timing");
 check(themes.surface("surface.app").value("fillType")=="solid","legacy colors do not inherit an unrelated default gradient");
 check(themes.removeTheme("legacy_data"),"legacy theme unmounts using the same servicing path");
 const QString updated=QString::fromLocal8Bit(argv[1])+"/updated.rcc";
 QFile next(updated);
 check(next.open(QIODevice::ReadOnly),"second generation fixture");
 const QString nextHash=QString::fromLatin1(QCryptographicHash::hash(next.readAll(),QCryptographicHash::Sha256).toHex());
 const QString firstPath=paths.themes()+"/"+hash.left(24)+".rcc";
 const QString nextPath=paths.themes()+"/"+nextHash.left(24)+".rcc";
 {
   ThemeManager writer(&paths);
   check(writer.installThemeRcc(source),"install before interruption");
   check(QFile::copy(updated,nextPath),"simulate crash after candidate copy");
 }
 {
   ThemeManager writer(&paths);
   check(writer.installedVersion("test_theme")=="1.0.0","uncommitted copy ignored");
#ifdef Q_OS_UNIX
   // Keep the mapped inode alive but make QFile::remove fail at its old path.
   check(QFile::rename(firstPath, firstPath+".held") && QDir().mkdir(firstPath),"inject cleanup failure");
#endif
   check(writer.updateThemeRcc(updated),"commit replacement");
#ifdef Q_OS_UNIX
   check(QDir().rmdir(firstPath) && QFile::remove(firstPath+".held"),"restore fixture directory");
#endif
   check(QFile::copy(source,firstPath),"simulate old file left after commit");
 }
 {
   ThemeManager reader(&paths);
   check(!themes.installThemeRcc(source),"stale manager cannot overwrite changed generation");
   check(reader.installedVersion("test_theme")=="2.0.0" && reader.themeCount()==2,"committed version wins over stale file");
   check(reader.removeTheme("test_theme"),"remove committed theme");
 }
 {
   ThemeManager reader(&paths);
   check(!reader.isInstalled("test_theme"),"orphan cannot resurrect removed theme");
 }

 const QString index=paths.themes()+"/installed-v1.json";
 QFile broken(index);
 check(broken.open(QIODevice::WriteOnly) && broken.write("{") == 1,"corrupt index fixture");
 broken.close();
 {
   ThemeManager reader(&paths);
   check(!reader.isInstalled("test_theme") && !reader.installThemeRcc(updated),"broken index cannot activate or overwrite orphans");
 }
 check(QFile::remove(index),"prepare pre-index directory");
 {
   ThemeManager legacy(&paths);
   check(legacy.installedVersion("test_theme")=="1.0.0","legacy directory still discovered");
   check(legacy.installThemeRcc(updated),"migrate legacy on update");
 }
 const auto singleActive = [](const ThemeManager &manager, const QString &expected) {
   int active = 0;
   for (const auto &entry : manager.themes()) {
     const auto row = entry.toMap();
     if (!row.value("active").toBool()) continue;
     if (row.value("id").toString() != expected) return false;
     ++active;
   }
   return active == 1 && manager.activeThemeId() == expected;
 };
 {
   ThemeManager reader(&paths);
   check(reader.installedVersion("test_theme")=="2.0.0","migrated update persists");
   check(reader.applyTheme("test_theme") && singleActive(reader,"test_theme"),"only selected package active");
 }
 {
   ThemeManager restart(&paths);
   check(singleActive(restart,"test_theme"),"selection survives manager restart");
 }
 // Damage the selected package only after the last reader has unmounted it.
 QFile damaged(nextPath);
 check(damaged.exists() && damaged.open(QIODevice::WriteOnly) && damaged.write("bad")==3,"damage selected RCC");
 damaged.close();
 {
   ThemeManager recovered(&paths);
   check(!recovered.isInstalled("test_theme") && !recovered.applyTheme("test_theme"),"bad RCC cannot reactivate");
   check(singleActive(recovered,"younglion.bronze-espresso") && recovered.number("alias.card.radius")>0
         && recovered.color("color.background").isValid(),"exactly one usable built-in theme after failed restore");
 }
 qInfo()<<"PASS:"<<count<<"theme package assertions";
}
