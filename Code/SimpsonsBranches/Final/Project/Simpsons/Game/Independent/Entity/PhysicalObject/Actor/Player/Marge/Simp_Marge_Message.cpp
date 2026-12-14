// Marge's messages. Her client update is just the player update; her command message adds Maggie's state.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Marge_Message.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Marge adds nothing to the player client update.
void Simp_Message_Marge_ClientUpdate::FillIn_Marge(const Simp_ServerEntity_Marge *pxMarge)
{
    FillIn_Player(pxMarge);
}

void Simp_Message_Marge_ClientUpdate::Extract_Marge(Simp_ClientEntity_Marge *pxMarge, float fTime) const
{
    Extract_Player(pxMarge, fTime);
}

// The player command plus Maggie's state.
void Simp_ClientEntity_Marge_CommandMessage::FillIn_MargeCommand(const Simp_ClientEntity_Marge *pxMarge)
{
    FillIn_Command(pxMarge);
    m_eMaggieState = pxMarge->m_eMaggieState;
}
