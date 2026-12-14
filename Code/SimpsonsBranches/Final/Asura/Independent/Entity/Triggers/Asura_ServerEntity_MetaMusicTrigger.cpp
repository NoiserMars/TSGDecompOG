// Meta-music trigger. Plays a track (message 115) or restarts the music (117); then, unless it played track 0, changes
// the music state (116) to ambient, tension or action. Flag bit 0 makes each request high priority. Messages go to
// address 8. Chunk: version word (written as 0), track, flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_MetaMusicTrigger.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_MetaMusicTrigger::Asura_ServerEntity_MetaMusicTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_MetaMusicTrigger;
    pcChunkBuffer += sizeof(int);
    m_uTrackID = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_uFlags = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_ServerEntity_MetaMusicTrigger::OnTrigger()
{
    if (m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_PLAY) {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_METAMUSIC_PLAY, sizeof(Asura_MsgData_MetaMusic_Play), 0, 0);
        Asura_MsgData_MetaMusic_Play *pxData = (Asura_MsgData_MetaMusic_Play *)pxMessage->m_pData;
        pxData->m_uTrackID = m_uTrackID;
        pxData->m_ucHighPriority = m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_HIGH_PRIORITY ? 1 : 0;
        pxMessage->To = ASURA_GUID_ALL_CLIENTMACHINES;
        pxMessage->From = Guid;
        Asura_Network::Send(pxMessage, true, true);
        if (!m_uTrackID)
            return;
    } else if (m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_RESTART) {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_METAMUSIC_RESTARTLASTTRACK, sizeof(Asura_MsgData_MetaMusic_Restart), 0, 0);
        Asura_MsgData_MetaMusic_Restart *pxData = (Asura_MsgData_MetaMusic_Restart *)pxMessage->m_pData;
        pxData->m_ucHighPriority = m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_HIGH_PRIORITY ? 1 : 0;
        pxMessage->To = ASURA_GUID_ALL_CLIENTMACHINES;
        pxMessage->From = Guid;
        Asura_Network::Send(pxMessage, true, true);
    }
    if (m_uFlags & (ASURA_METAMUSICTRIGGER_FLAG_AMBIENT | ASURA_METAMUSICTRIGGER_FLAG_TENSION | ASURA_METAMUSICTRIGGER_FLAG_ACTION)) {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_METAMUSIC_CHANGESTATE, sizeof(Asura_MsgData_MetaMusic_ChangeState), 0, 0);
        Asura_MsgData_MetaMusic_ChangeState *pxData = (Asura_MsgData_MetaMusic_ChangeState *)pxMessage->m_pData;
        if (m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_AMBIENT)
            pxData->m_ucState = ASURA_METAMUSIC_AMBIENT;
        else if (m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_TENSION)
            pxData->m_ucState = ASURA_METAMUSIC_TENSION;
        else
            pxData->m_ucState = ASURA_METAMUSIC_ACTION;
        pxData->m_ucHighPriority = m_uFlags & ASURA_METAMUSICTRIGGER_FLAG_HIGH_PRIORITY ? 1 : 0;
        pxMessage->To = ASURA_GUID_ALL_CLIENTMACHINES;
        pxMessage->From = Guid;
        Asura_Network::Send(pxMessage, true, true);
    }
}

int Asura_ServerEntity_MetaMusicTrigger::GetChunkBufferSize()
{
    return Asura_ServerEntity_Activatable::GetChunkBufferSize() + 3 * sizeof(int);
}

void Asura_ServerEntity_MetaMusicTrigger::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
    *(unsigned int *)pcChunkBuffer = m_uTrackID;
    pcChunkBuffer += sizeof(unsigned int);
    *(unsigned int *)pcChunkBuffer = m_uFlags;
    pcChunkBuffer += sizeof(unsigned int);
}
