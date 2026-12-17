// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#include "LegacyAppFacade.h"
#include "AppController.h"
LegacyAppFacade::LegacyAppFacade(AppController *controller,QObject *parent):QObject(parent),m_controller(controller)
{
    if(m_controller) connect(m_controller,&AppController::currentGameChanged,this,&LegacyAppFacade::currentGameChanged);
}
LegacyAppFacade *LegacyAppFacade::createSession(QObject *owner) const
{
    auto *session = new LegacyAppFacade(m_controller.data(), owner);
    if (m_controller)
        connect(m_controller, &AppController::gameRetiring, session, &LegacyAppFacade::retire);
    return session;
}

void LegacyAppFacade::retire()
{
    if (!m_controller) return;
    disconnect(m_controller, nullptr, this, nullptr);
    m_controller.clear();
}

QUrl LegacyAppFacade::currentGameUrl() const { return m_controller ? m_controller->currentGameUrl() : QUrl(); }
QString LegacyAppFacade::currentGameId() const { return m_controller ? m_controller->currentGameId() : QString(); }
QString LegacyAppFacade::currentGameVersion() const { return m_controller ? m_controller->currentGameVersion() : QString(); }
QString LegacyAppFacade::currentGameSource() const { return m_controller ? m_controller->currentGameSource() : QString(); }
void LegacyAppFacade::closeGame(){ if(m_controller) m_controller->closeGame(); }
