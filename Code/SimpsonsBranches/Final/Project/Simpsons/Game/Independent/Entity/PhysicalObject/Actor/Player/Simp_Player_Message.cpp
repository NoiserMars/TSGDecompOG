// Player messages: the power value carried in the client update, and the client's command message (position,
// orientation, use target, and the switch, punch and berserk requests).
#include "Asura_MemoryManagement_System.h"
#include "Simp_Player_Message.h"
#include "Simp_PlayerEntityViews.h"
#include "Simp_ServerEntity_Player.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

void Simp_Message_Player_ClientUpdate::FillIn_Player(const Simp_ServerEntity_Player *pxPlayer)
{
    m_fPower = pxPlayer->m_fPower;
    FillIn_Actor(pxPlayer);
}

void Simp_Message_Player_ClientUpdate::Extract_Player(Simp_ClientEntity_Player *pxPlayer, float fServerTime) const
{
    pxPlayer->UpdateRenderingPosition();
    pxPlayer->m_fPower = m_fPower;
    Extract_Actor(pxPlayer, fServerTime);
}

// Position, orientation and use target, then the three request flags. Any of the three punches counts as a punch.
void Simp_ClientEntity_Player_CommandMessage::FillIn_Command(const Simp_ClientEntity_Player *pxPlayer)
{
    m_xPosition = *pxPlayer->GetCurrentPosition();
    m_fOrientY = pxPlayer->m_fOrientY;
    m_uUseTargetGuid = pxPlayer->m_uUseTargetGuid;
    m_bPlayerSwitch = pxPlayer->m_bPlayerSwitchRequested;
    m_bPunchRequested = pxPlayer->IsPlayerPunch1Requested() || pxPlayer->IsPlayerPunch2Requested() ||
                        pxPlayer->IsPlayerPunch3Requested();
    m_bBerserkRequested = pxPlayer->IsBerserkRequested();
}
