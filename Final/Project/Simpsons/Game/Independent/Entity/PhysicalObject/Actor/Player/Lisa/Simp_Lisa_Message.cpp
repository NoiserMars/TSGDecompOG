// Lisa's client update message: the player update plus her Hand of Buddha level and whether she's using it.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Lisa_Message.h"

// Engine-file static; its ctor makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

void Simp_Message_Lisa_ClientUpdate::FillIn_Lisa(const Simp_ServerEntity_Lisa *pxLisa)
{
    FillIn_Player(pxLisa);
    m_sCurrentHandOfBuddhaLevel = pxLisa->GetHandOfBuddhaLevel();
    m_bUsingHoB = pxLisa->m_pxHoBInstance != 0;
}

void Simp_Message_Lisa_ClientUpdate::Extract_Lisa(Simp_ClientEntity_Lisa *pxLisa, float fTime) const
{
    Extract_Player(pxLisa, fTime);
    pxLisa->m_sCurrentHoBLevel = m_sCurrentHandOfBuddhaLevel;
    pxLisa->m_bIsUsingHoB = m_bUsingHoB;
}
