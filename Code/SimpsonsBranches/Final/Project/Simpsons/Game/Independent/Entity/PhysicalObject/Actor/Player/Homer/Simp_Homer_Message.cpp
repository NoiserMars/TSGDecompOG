// Homer's messages. The client update carries calories, helium, gummi, the Homerball state and its controls; the
// command message carries his ball, helium and gummi requests.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Homer_Message.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

void Simp_Message_Homer_ClientUpdate::FillIn_Homer(const Simp_ServerEntity_Homer *pxHomer)
{
    m_fHomerCalories = pxHomer->m_fHomerCalories;
    m_fHelium = pxHomer->m_fHelium;
    m_fGummi = pxHomer->m_fGummi;
    m_eBallState = pxHomer->m_eBallState;
    m_iHomerballToggleControl = pxHomer->m_iHomerballToggleControl;
    m_iHomerballSpeedControl = pxHomer->m_iHomerballSpeedControl;
    m_iHomerballCalorieControl = pxHomer->m_iHomerballCalorieControl;
    FillIn_Player(pxHomer);
}

void Simp_Message_Homer_ClientUpdate::Extract_Homer(Simp_ClientEntity_Homer *pxHomer, float fServerTime) const
{
    pxHomer->SetCalories(m_fHomerCalories);
    pxHomer->m_fHelium = m_fHelium;
    pxHomer->SetGummi(m_fGummi);
    if (m_eBallState != pxHomer->m_eBallState) {
        pxHomer->ChangeBallState(m_eBallState, false);
    }
    pxHomer->SetHomerballToggleControl(m_iHomerballToggleControl);
    pxHomer->SetHomerballSpeedControl(m_iHomerballSpeedControl);
    pxHomer->SetHomerballCalorieControl(m_iHomerballCalorieControl);
    Extract_Player(pxHomer, fServerTime);
}

// Ball, helium and gummi toggles aren't sent while a player switch is requested.
void Simp_ClientEntity_Homer_CommandMessage::FillIn_HomerCommand(const Simp_ClientEntity_Homer *pxHomer)
{
    FillIn_Command(pxHomer);
    m_uHomerFlags = 0;
    if (!pxHomer->m_bPlayerSwitchRequested) {
        m_bBallToggle = pxHomer->m_bHomerballRequested;
        m_bHeliumToggle = pxHomer->m_bHeliumRequested;
        m_bGummiToggle = pxHomer->m_bGummiRequested;
    }
    m_bRequestGummiBlast = pxHomer->m_bRequestGummiBlast;
}
