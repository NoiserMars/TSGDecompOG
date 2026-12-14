// Server cutscene controller: plays its cutscene on the server, or tells the clients to if it doesn't play there.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_CutsceneController.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Cutscene_Messages.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Hash.h"
#include "Asura_Timers.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static inline char *WriteChunkString(char *pcBuffer, const Asura_String &xString)
{
    if (xString.Buffer) {
        int iWords = xString.MemoryAllocatedInBytes == 0 ? 1 : (xString.MemoryAllocatedInBytes + 3) / 4;
        for (int i = 0; i < iWords; i++)
            ((int *)pcBuffer)[i] = 0;
        strcpy(pcBuffer, xString.Buffer);
        return pcBuffer + iWords * 4;
    }
    *(unsigned int *)pcBuffer = 0x00ffff00;
    return pcBuffer + sizeof(unsigned int);
}

Asura_ServerEntity_CutsceneController::Asura_ServerEntity_CutsceneController(unsigned int guid, const char *&chunkBuffer)
    : Asura_Entity_Server(guid)
{
    Classification = AsuraEntityClass_CutsceneController;
    unsigned int uVersion = *(const unsigned int *)chunkBuffer;
    chunkBuffer += sizeof(unsigned int);
    if (uVersion >= 7)
        Asura_Entity_Server::InitialiseFromChunkBuffer(chunkBuffer);
    if (*(const unsigned int *)chunkBuffer == 0x00ffff00)
        CutsceneName.Clear();
    else
        CutsceneName = chunkBuffer;
    chunkBuffer += (CutsceneName.MemoryAllocatedInBytes == 0 ? 1 : (CutsceneName.MemoryAllocatedInBytes + 3) / 4) * 4;
    m_uStateFlags = 0;
    if (uVersion >= 1) {
        m_uStateFlags = *(const unsigned int *)chunkBuffer;
        chunkBuffer += sizeof(unsigned int);
        if (uVersion == 1) {
            bool bStartActive = m_uCheckStartActiveFlag;
            m_uStateFlags = 0;
            m_uCheckStartActiveFlag = bStartActive;
        } else if (uVersion == 2) {
            m_uManuallyDisabled = 0;
        }
    } else {
        m_uCheckStartActiveFlag = 1;
    }
    if (uVersion >= 4) {
        m_fTimer = *(const float *)chunkBuffer;
        chunkBuffer += sizeof(float);
    } else {
        m_fTimer = 0.0f;
    }
    if (uVersion >= 5) {
        m_uEnabledEvents = *(const unsigned int *)chunkBuffer;
        chunkBuffer += sizeof(unsigned int);
    }
    if (uVersion < 6)
        m_uEnabledEvents = 0xffffffff;
    Asura_Cutscene *pxCutscene =
        Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(Asura_GetHashID(CutsceneName.Buffer));
    if (pxCutscene)
        pxCutscene->m_uEnabledEvents = m_uEnabledEvents;
    m_uCheckForCutsceneRestartAfterLoad = m_uPlaying;
    m_uSkipMessagesAfterLoad = 0;
}

Asura_ServerEntity_CutsceneController::~Asura_ServerEntity_CutsceneController()
{
    if (m_uPlaying) {
        Asura_Cutscene *pxCutscene =
            Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(Asura_GetHashID(CutsceneName.Buffer));
        if (pxCutscene && pxCutscene->PlaysOnServer && pxCutscene->Playing)
            pxCutscene->Finish();
    }
}

bool Asura_ServerEntity_CutsceneController::HandleMessage(const Asura_Message *pxMessage)
{
    const void *pData;
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CUTSCENECONTROLLER_REQ_PROFILE_CUTSCENE: {
        unsigned int uCutsceneHash = Asura_GetHashID(CutsceneName.Buffer);
        Asura_Cutscene *pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(uCutsceneHash);
        if (!pxCutscene)
            break;
        if (!pxCutscene || !pxCutscene->PlaysOnServer) {
            Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CUTSCENECONTROLLER_PROFILE_CUTSCENE, sizeof(Asura_Msg_ActivateCutscene), 0, 0);
            if (!pxMsg)
                break;
            Asura_Msg_ActivateCutscene *pxData = (Asura_Msg_ActivateCutscene *)pxMsg->m_pData;
            if (pxData) {
                pxData->m_uHash = uCutsceneHash;
                pxData->m_ucFlags = 0;
                if (pxCutscene->m_iCutsceneFlags & 8)
                    pxData->m_ucFlags |= Asura_Msg_ActivateCutscene::FLAG_STARTS_ACTIVE;
                pxData->m_fTimer = 0.0f;
                pxData->m_uEnabledEvents = pxCutscene->m_uEnabledEvents;
            }
            pxMsg->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxMsg->From = Guid;
            Asura_Network::Send(pxMsg, true, true);
        }
        return true;
    }
    case ASURA_MSG_ACTIVATECUTSCENEWITHTIME: {
        pData = pxMessage->m_pData;
        if (!m_uDisabled) {
            UpdatePlayingFlag();
            if (!m_uPlaying)
                Activate(false, *(const float *)pData);
        }
        return true;
    }
    case ASURA_MSG_ACTIVATE:
        if (!m_uDisabled) {
            UpdatePlayingFlag();
            if (!m_uPlaying)
                Activate(false, 0.0f);
        }
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (!m_uDisabled) {
            Asura_Cutscene *pxCutscene =
                Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(Asura_GetHashID(CutsceneName.Buffer));
            if (pxCutscene && pxCutscene->PlaysOnServer) {
                pxCutscene->Finish();
            } else {
                Asura_Message *m = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
                m->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                m->From = Guid;
                Asura_Network::Send(m, true, true);
            }
            m_uPlaying = 0;
        }
        return true;
    case ASURA_MSG_CUTSCENE_ENABLEEVENT:
    case ASURA_MSG_CUTSCENE_DISABLEEVENT: {
        unsigned int uEventBit = 1 << (*(const unsigned int *)pxMessage->m_pData - 1);
        if (pxMessage->m_usMsgID == ASURA_MSG_CUTSCENE_ENABLEEVENT)
            m_uEnabledEvents |= uEventBit;
        else
            m_uEnabledEvents &= ~uEventBit;
        Asura_Cutscene *pxCutscene =
            Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(Asura_GetHashID(CutsceneName.Buffer));
        if (pxCutscene && pxCutscene->PlaysOnServer) {
            pxCutscene->m_uEnabledEvents = m_uEnabledEvents;
        } else {
            Asura_Message *m = Asura_Network::CreateMessage(ASURA_MSG_CUTSCENECONTROLLER_UPDATEEVENTSTATE, sizeof(unsigned int), 0, 0);
            *(unsigned int *)m->m_pData = m_uEnabledEvents;
            m->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            m->From = Guid;
            Asura_Network::Send(m, true, true);
        }
        return true;
    }
    case ASURA_MSG_CUTSCENE_SETCAMERA: {
        pData = pxMessage->m_pData;
        Asura_Cutscene *pxCutscene =
            Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(Asura_GetHashID(CutsceneName.Buffer));
        if (pxCutscene && pxCutscene->PlaysOnServer) {
            if (pxCutscene->Playing && *(const unsigned int *)pData)
                pxCutscene->SetActiveCameraByHash(*(const unsigned int *)pData);
        } else {
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        }
        return true;
    }
    }
    return false;
}

void Asura_ServerEntity_CutsceneController::Activate(bool bCutsceneStartsActive, float fTimer)
{
    if (m_uDisabled)
        return;
    unsigned int uCutsceneHash = Asura_GetHashID(CutsceneName.Buffer);
    Asura_Cutscene *pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(uCutsceneHash);
    if (!pxCutscene)
        return;
    if (m_uTriggerMessagesOnly) {
        if (pxCutscene) {
            pxCutscene->m_uEnabledEvents = m_uEnabledEvents;
            pxCutscene->SendAllMessages();
        }
    } else {
        if (pxCutscene && pxCutscene->PlaysOnServer) {
            if (!pxCutscene->Playing) {
                pxCutscene->Initialise();
                pxCutscene->m_uEnabledEvents = m_uEnabledEvents;
                if (fTimer)
                    pxCutscene->AdvanceToTime(fTimer);
            }
        } else {
            Asura_Message *m = Asura_Network::CreateMessage(ASURA_MSG_CUTSCENECONTROLLER_ACTIVATE, sizeof(Asura_Msg_ActivateCutscene), 0, 0);
            Asura_Msg_ActivateCutscene *pxData = (Asura_Msg_ActivateCutscene *)m->m_pData;
            pxData->m_uHash = uCutsceneHash;
            pxData->m_ucFlags = 0;
            if (bCutsceneStartsActive)
                pxData->m_ucFlags |= Asura_Msg_ActivateCutscene::FLAG_STARTS_ACTIVE;
            if (m_uSkipMessagesAfterLoad)
                pxData->m_ucFlags |= Asura_Msg_ActivateCutscene::FLAG_SKIP_MESSSAGES_AFTER_LOAD;
            pxData->m_fTimer = fTimer;
            pxData->m_uEnabledEvents = m_uEnabledEvents;
            m->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            m->From = Guid;
            Asura_Network::Send(m, true, true);
        }
        m_uPlaying = 1;
        if (pxCutscene)
            m_fTimer = pxCutscene->Timer;
        else
            m_fTimer = fTimer;
    }
    m_uCheckForCutsceneRestartAfterLoad = 0;
    m_uSkipMessagesAfterLoad = 0;
}

void Asura_ServerEntity_CutsceneController::MakeClientUpdateMessage()
{
}

void Asura_ServerEntity_CutsceneController::Update()
{
    if (m_uPlaying)
        m_fTimer += Asura_Timers::GetGameTimeSlice();
    if (m_uCheckStartActiveFlag) {
        m_uCheckStartActiveFlag = 0;
        unsigned int uCutsceneHash = Asura_GetHashID(CutsceneName.Buffer);
        Asura_Cutscene *pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(uCutsceneHash);
        if (!pxCutscene)
            return;
        if (pxCutscene->m_iCutsceneFlags & 8)
            Activate(true, 0.0f);
    }
    if (m_uCheckForCutsceneRestartAfterLoad) {
        m_uCheckForCutsceneRestartAfterLoad = 0;
        if (m_uPlaying)
            Activate(false, m_fTimer);
        m_uSkipMessagesAfterLoad = 0;
    }
}

int Asura_ServerEntity_CutsceneController::GetChunkBufferSize()
{
    int iChunkSize = Asura_Entity_Server::GetChunkBufferSize() + sizeof(unsigned int);
    iChunkSize += (CutsceneName.MemoryAllocatedInBytes == 0 ? 1 : (CutsceneName.MemoryAllocatedInBytes + 3) / 4) * 4;
    iChunkSize += 3 * sizeof(unsigned int);
    return iChunkSize;
}

void Asura_ServerEntity_CutsceneController::FillInChunkBuffer(char *&pcChunkBuffer)
{
    UpdatePlayingFlag();
    *(unsigned int *)pcChunkBuffer = 7;
    pcChunkBuffer += sizeof(unsigned int);
    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);
    pcChunkBuffer = WriteChunkString(pcChunkBuffer, CutsceneName);
    *(unsigned int *)pcChunkBuffer = m_uStateFlags;
    pcChunkBuffer += sizeof(unsigned int);
    *(float *)pcChunkBuffer = m_fTimer;
    pcChunkBuffer += sizeof(float);
    *(unsigned int *)pcChunkBuffer = m_uEnabledEvents;
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_ServerEntity_CutsceneController::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    const_cast<Asura_ServerEntity_CutsceneController *>(this)->UpdatePlayingFlag();
    xStream << (unsigned int)7;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << CutsceneName;
    xStream << m_uStateFlags;
    xStream << m_fTimer;
    xStream << m_uEnabledEvents;
}

void Asura_ServerEntity_CutsceneController::UpdatePlayingFlag()
{
    if (m_uPlaying && !m_uCheckForCutsceneRestartAfterLoad) {
        unsigned int uCutsceneHash = Asura_GetHashID(CutsceneName.Buffer);
        Asura_Cutscene *pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(uCutsceneHash);
        if (!pxCutscene)
            return;
        if (pxCutscene->PlaysOnServer) {
            m_uPlaying = pxCutscene->Playing;
            if (pxCutscene->Playing)
                m_fTimer = pxCutscene->Timer;
        } else if (Asura_Network::s_pfnProject_ClientMessageHandler) {
            m_uPlaying = pxCutscene->Playing;
            if (pxCutscene->Playing)
                m_fTimer = pxCutscene->Timer;
        } else if (!pxCutscene->WouldCutsceneBePlayingAtThisTime(m_fTimer)) {
            m_uPlaying = 0;
        }
        if (!m_uPlaying)
            m_fTimer = 0.0f;
    }
}
