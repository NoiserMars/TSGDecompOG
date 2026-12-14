// Bart's messages. The client update carries the cape's max fall speed and the slingshot ammo counts; the command
// message says whether he's Bartman.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Bart_Message.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// The 12 slingshot ammo counts are the projectiles from SIMP_PROJECTILE_EGG on.
void Simp_Message_Bart_ClientUpdate::FillIn_Bart(const Simp_ServerEntity_Bart *pxBart)
{
    FillIn_Player(pxBart);
    m_fMaxCapeFallSpeed = pxBart->m_fMaxCapeFallSpeed;
    for (unsigned int u = 0; u < 12; ++u) {
        m_aucAmmoCounts[u] = pxBart->GetAmmoCount((SIMP_PROJECTILE)(u + SIMP_PROJECTILE_EGG));
    }
}

void Simp_Message_Bart_ClientUpdate::Extract_Bart(Simp_ClientEntity_Bart *pxBart, float fTime) const
{
    Extract_Player(pxBart, fTime);
    pxBart->m_fMaxCapeFallSpeed = m_fMaxCapeFallSpeed;
    for (unsigned int u = 0; u < 12; ++u) {
        pxBart->SetAmmoCount(m_aucAmmoCounts[u], (SIMP_PROJECTILE)(u + SIMP_PROJECTILE_EGG));
    }
}

// Bart counts as Bartman while his Bartman time hasn't run out.
void Simp_ClientEntity_Bart_CommandMessage::FillIn_BartCommand(const Simp_ClientEntity_Bart *pxBart)
{
    FillIn_Command(pxBart);
    m_bIsBartman = pxBart->m_fBartmanRemainingTime > 0.0f;
}
