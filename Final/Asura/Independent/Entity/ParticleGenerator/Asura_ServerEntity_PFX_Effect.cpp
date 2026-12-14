// Server particle-effect entity: effect template, placement (orientation sent as a compressed quaternion) and a source
// volume. 3 / 4 start and stop it (forwarded to clients), 2 destroys it along with its clients. A freshly loaded active
// effect announces itself with the time since it was last activated.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_PFX_Effect.h"
#include "Asura_Comp_Quat_Fast.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_PFX_Effect::Asura_ServerEntity_PFX_Effect(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_Entity_Server(uGuid), m_fMinRetriggerTime(0.0f), m_fMaxRetriggerTime(0.0f)
{
    Classification = AsuraEntityClass_PFX_Effect;

    int iChunkVersion;
    iChunkVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);

    if (iChunkVersion >= 9) {
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
    }

    if (iChunkVersion >= 8 && iChunkVersion <= 9) {
        Asura_Entity_PFX_Effect_ChunkData xChunkData;
        xChunkData = *(const Asura_Entity_PFX_Effect_ChunkData *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Entity_PFX_Effect_ChunkData);

        m_xPosition = xChunkData.m_xPosition;

        Asura_Quat xTempQuat;
        xChunkData.m_xOrientation.ToQuat(xTempQuat);
        xTempQuat.ToMatrix(m_xOrientation);

        m_uEffectTemplateHash = xChunkData.m_uEffectTemplateHash;

        m_xCollisionPosition = xChunkData.m_xCollisionPosition;
        m_xCollisionDirection = xChunkData.m_xCollisionDirection;

        m_fTimeOfLastActivateMessage = Asura_Timers::s_fLocalScaledTime - xChunkData.m_fTimeSinceLastActivateMessage;

        m_fMinRetriggerTime = xChunkData.m_fMinRetriggerTime;
        m_fMaxRetriggerTime = xChunkData.m_fMaxRetriggerTime;

        m_uFlags = xChunkData.m_uFlags;

        m_xSourceVolume.ProcessFromChunkBuffer(pcChunkBuffer);
    } else if (iChunkVersion == 7) {
        Asura_Entity_PFX_Effect_ChunkData_V7 xChunkData;
        xChunkData = *(const Asura_Entity_PFX_Effect_ChunkData_V7 *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Entity_PFX_Effect_ChunkData_V7);

        m_xPosition = xChunkData.m_xPosition;

        Asura_Quat xTempQuat;
        xChunkData.m_xOrientation.ToQuat(xTempQuat);
        xTempQuat.ToMatrix(m_xOrientation);

        m_uEffectTemplateHash = xChunkData.m_uEffectTemplateHash;

        m_xCollisionPosition = xChunkData.m_xCollisionPosition;
        m_xCollisionDirection = xChunkData.m_xCollisionDirection;

        m_fTimeOfLastActivateMessage = Asura_Timers::s_fLocalScaledTime - xChunkData.m_fTimeSinceLastActivateMessage;

        m_uFlags = xChunkData.m_uFlags;

        m_xSourceVolume.ProcessFromChunkBuffer(pcChunkBuffer);
    }

    if (m_bActive) {
        Asura_Message *pxStartMessage = Asura_Network::CreateMessage(ASURA_MSG_PFX_START, sizeof(float), GetClassification(), 0);
        if (pxStartMessage) {
            float *pfData = (float *)pxStartMessage->m_pData;
            if (pfData) {
                *pfData = Asura_Timers::s_fLocalScaledTime - m_fTimeOfLastActivateMessage;
            }
            pxStartMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxStartMessage->From = Guid;
            pxStartMessage->m_bGuaranteed = true;
            Asura_Network::Send(pxStartMessage, true, true);
        }
    } else {
        Asura_Message *pxStopMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, GetClassification(), 0);
        pxStopMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
        pxStopMessage->From = Guid;
        pxStopMessage->m_bGuaranteed = true;
        Asura_Network::Send(pxStopMessage, true, true);
    }

    SetNeverUpdates(true);
}

Asura_ServerEntity_PFX_Effect::~Asura_ServerEntity_PFX_Effect()
{
}

bool Asura_ServerEntity_PFX_Effect::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_DESTRUCT:
            SetThisAndClientsAsDestroyed();
            return true;

        case ASURA_MSG_ACTIVATE: {
            Asura_Message *pxStartMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
            pxStartMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxStartMessage->From = Guid;
            Asura_Network::Send(pxStartMessage, true, true);

            m_fTimeOfLastActivateMessage = Asura_Timers::s_fLocalScaledTime;

            if (!m_bActive) {
                m_bActive = true;
            }
            return true;
        }

        case ASURA_MSG_DEACTIVATE: {
            Asura_Message *pxStopMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
            pxStopMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxStopMessage->From = Guid;
            Asura_Network::Send(pxStopMessage, true, true);

            m_bActive = false;
            return true;
        }
        }
    }

    return false;
}

int Asura_ServerEntity_PFX_Effect::GetChunkBufferSize()
{
    int iChunkSize = Asura_Entity_Server::GetChunkBufferSize();

    iChunkSize += sizeof(int) + sizeof(Asura_Entity_PFX_Effect_ChunkData);
    iChunkSize += m_xSourceVolume.GetChunkBufferSize();

    return iChunkSize;
}

void Asura_ServerEntity_PFX_Effect::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 9;
    pcChunkBuffer += sizeof(int);

    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);

    Asura_Entity_PFX_Effect_ChunkData xToolsData;

    xToolsData.m_xPosition = m_xPosition;

    Asura_Quat xTempQuat;
    xTempQuat.FromMatrix(m_xOrientation);
    xToolsData.m_xOrientation = Asura_Comp_Quat_Fast(xTempQuat);

    xToolsData.m_uEffectTemplateHash = m_uEffectTemplateHash;

    xToolsData.m_xCollisionPosition = m_xCollisionPosition;

    xToolsData.m_xCollisionDirection = m_xCollisionDirection;

    xToolsData.m_fTimeSinceLastActivateMessage = Asura_Timers::s_fLocalScaledTime - m_fTimeOfLastActivateMessage;

    xToolsData.m_fMinRetriggerTime = m_fMinRetriggerTime;

    xToolsData.m_fMaxRetriggerTime = m_fMaxRetriggerTime;

    xToolsData.m_uFlags = m_uFlags;

    *(Asura_Entity_PFX_Effect_ChunkData *)pcChunkBuffer = xToolsData;
    pcChunkBuffer += sizeof(Asura_Entity_PFX_Effect_ChunkData);

    m_xSourceVolume.FillInChunkBuffer(pcChunkBuffer);
}

void Asura_ServerEntity_PFX_Effect::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_Quat xTempQuat;

    xStream << 9;

    Asura_Entity_Server::WriteToChunkStream(xStream);

    xTempQuat.FromMatrix(m_xOrientation);

    xStream << m_xPosition;
    xStream << Asura_Comp_Quat_Fast(xTempQuat);
    xStream << m_uEffectTemplateHash;
    xStream << m_xCollisionPosition;
    xStream << m_xCollisionDirection;

    xStream << Asura_Timers::s_fLocalScaledTime - m_fTimeOfLastActivateMessage;

    xStream << m_fMinRetriggerTime;
    xStream << m_fMaxRetriggerTime;
    xStream << m_uFlags;

    m_xSourceVolume.WriteToChunkStream(xStream);
}
