// TSG static-message filter. Some messages get dropped in single-player games, others in multiplayer.
#include "Asura_MemoryManagement_System.h"
#include "Simp_StaticMessage_System.h"
#include "Simp_Settings.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Message flag 0x10000 drops the message in single-player, 0x20000 drops it in multiplayer.
bool Simp_StaticMessage_System::MessageFilterCallback(const Asura_StaticMessage *pxMessage)
{
    unsigned int uMsgFlags = pxMessage->m_uFlags;

    if (uMsgFlags & 0x10000) {
        if (Simp_Settings::s_uNumberOfLocalPlayers == 1)
            return false;
    } else if (uMsgFlags & 0x20000) {
        if (Simp_Settings::s_uNumberOfLocalPlayers > 1)
            return false;
    }
    return true;
}
