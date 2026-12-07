// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "AppController.h"
#include "GameRegistry.h"
#include <QDebug>
#include <utility>
AppController::AppController(GameRegistry *registry,QObject *parent):QObject(parent),m_registry(registry){}
QObject *AppController::currentGame() const{return m_currentGame.data();}
QUrl AppController::currentGameUrl() const{return m_currentGameUrl;}
QString AppController::currentGameId() const{return m_currentGameId;}
QString AppController::currentGameVersion() const{return m_currentGameVersion;}
QString AppController::currentGameSource() const{return m_currentGameSource;}
bool AppController::openGame(const QString &id)
{
    if (!m_registry) return false;
    if (m_closing) return false;
    const QUrl url=m_registry->entryUrl(id);
    const QString source=m_registry->sourceFor(id);
    QObject *game=m_registry->createGame(id,this);
    const bool needsNativeObject=source!=QStringLiteral("ExternalRcc");
    if(!url.isValid()||url.isEmpty()||(needsNativeObject&&!game)){
        if(game)game->deleteLater();emit openFailed(QStringLiteral("Could not open game: %1").arg(id));return false;
    }
    if (!requestCloseGame()) { if (game) game->deleteLater(); return false; }
    const quint64 generation=++m_generation;
    m_currentGame=game;m_currentGameUrl=url;m_currentGameId=id;m_currentGameVersion=m_registry->versionFor(id);m_currentGameSource=source;
    emit currentGameChanged();if(generation!=m_generation)return false;
    emit gameOpened();return generation==m_generation;
}
bool AppController::openExternalSession(const QString &id,const QUrl &url,const QString &version)
{
    if(m_closing||id.isEmpty()||!url.isValid()||url.scheme()!=QStringLiteral("qrc"))return false;
    if (!requestCloseGame()) return false;
    const quint64 generation=++m_generation;
    m_currentGame.clear();m_currentGameUrl=url;m_currentGameId=id;m_currentGameVersion=version.isEmpty()?QStringLiteral("dev"):version;m_currentGameSource=QStringLiteral("DeveloperRcc");
    emit currentGameChanged();if(generation!=m_generation)return false;
    emit gameOpened();return generation==m_generation;
}
void AppController::setCloseGuard(std::function<QString()> guard) { m_closeGuard=std::move(guard); }
void AppController::closeGame() { requestCloseGame(); }
bool AppController::requestCloseGame() { return tryCloseGame(); }
void AppController::discardAndCloseGame() { if(m_closeBlocked) tryCloseGame(true); }
void AppController::shutdownGame() { tryCloseGame(false,true); }
bool AppController::tryCloseGame(bool discard, bool shutdown)
{
    if (m_closing) return false;
    if (!m_currentGame && m_currentGameId.isEmpty()) return true;
    m_closing = true;
    const QString error = !discard && m_closeGuard ? m_closeGuard() : QString{};
    if (!error.isEmpty() && !shutdown) {
        m_closeBlocked = true;
        emit closeBlocked(error);
        m_closing = false;
        return false;
    }
    if (!error.isEmpty()) qWarning().noquote() << "Shutdown checkpoint failed:" << error;
    m_closeBlocked = false;
    ++m_generation;
    emit gameClosing();
    emit gameRetiring();
    if (m_currentGame) m_currentGame->deleteLater();
    m_currentGame.clear(); m_currentGameUrl = QUrl{};
    m_currentGameId.clear(); m_currentGameVersion.clear(); m_currentGameSource.clear();
    emit currentGameChanged();
    emit gameClosed();
    m_closing = false;
    return true;
}
