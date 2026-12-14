// Server advanced light. Destructible light that fades / pulses between two colours and radii on random timings; can
// follow a master entity (its position + an offset, optionally rotated by the master's orientation). 3 / 4 switch it
// on and off; 94 asks it to send its full state to one machine.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ServerEntity_AdvancedLight.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Maths.h"
#include "Asura_Attractor_EntityViews.h"   // Asura_ServerEntity_PhysicalObject::FindEntity
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_AdvancedLight>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_AdvancedLight> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_AdvancedLight>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_AdvancedLight> Asura_ServerEntity_AdvancedLight::s_xList;

Asura_ServerEntity_AdvancedLight::Asura_ServerEntity_AdvancedLight()
    : Asura_Entity_Server(999), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true)
{
    m_uAdvLightFlags = 0;

    m_fMinTimeOff = -1.0f;
    m_fMaxTimeOff = -1.0f;
    m_fMinTimeOn = -1.0f;
    m_fMaxTimeOn = -1.0f;

    m_fEndColourR = 0.0f;
    m_fEndColourG = 0.0f;
    m_fEndColourB = 0.0f;

    m_fStartColourR = 255.0f;
    m_fStartColourG = 255.0f;
    m_fStartColourB = 255.0f;

    m_fMaxFadeDownDuration = 1.0f;
    m_fMinFadeDownDuration = 1.0f;
    m_fMaxFadeUpDuration = 1.0f;
    m_fMinFadeUpDuration = 1.0f;

    m_fMinStartColourTime = -1.0f;
    m_fMaxStartColourTime = -1.0f;
    m_fMinEndColourTime = -1.0f;
    m_fMaxEndColourTime = -1.0f;

    m_uLoopFade = true;

    m_fStartRadius = 10.0f;
    m_fEndRadius = 10.0f;

    m_fMaxRadiusDownDuration = 1.0f;
    m_fMinRadiusDownDuration = 1.0f;
    m_fMaxRadiusUpDuration = 1.0f;
    m_fMinRadiusUpDuration = 1.0f;

    m_fMinStartRadiusTime = -1.0f;
    m_fMaxStartRadiusTime = -1.0f;
    m_fMinEndRadiusTime = -1.0f;
    m_fMaxEndRadiusTime = -1.0f;

    m_uLoopRadius = true;

    Classification = AsuraEntityClass_AdvancedLight;

    m_uMasterEntity = 999;
    m_xOffsetFromMaster = Asura_Maths::ZeroVector3;
    m_uMasterMarker = 0;
    m_uUseMasterOrient = true;
    m_uActive = true;

    s_xList.AddToList(this);
}

Asura_ServerEntity_AdvancedLight::~Asura_ServerEntity_AdvancedLight()
{
    s_xList.RemoveFromList(this);
}

void Asura_ServerEntity_AdvancedLight::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << ChunkData::CURRENT_VERSION;

    xStream << m_fMinTimeOff;
    xStream << m_fMaxTimeOff;
    xStream << m_fMinTimeOn;
    xStream << m_fMaxTimeOn;

    xStream << m_fEndColourR;
    xStream << m_fEndColourG;
    xStream << m_fEndColourB;

    xStream << m_fStartColourR;
    xStream << m_fStartColourG;
    xStream << m_fStartColourB;

    xStream << m_fMaxFadeDownDuration;
    xStream << m_fMinFadeDownDuration;
    xStream << m_fMaxFadeUpDuration;
    xStream << m_fMinFadeUpDuration;

    xStream << m_fMinStartColourTime;
    xStream << m_fMaxStartColourTime;
    xStream << m_fMinEndColourTime;
    xStream << m_fMaxEndColourTime;

    xStream << m_fStartRadius;
    xStream << m_fEndRadius;

    xStream << m_fMaxRadiusDownDuration;
    xStream << m_fMinRadiusDownDuration;
    xStream << m_fMaxRadiusUpDuration;
    xStream << m_fMinRadiusUpDuration;

    xStream << m_fMinStartRadiusTime;
    xStream << m_fMaxStartRadiusTime;
    xStream << m_fMinEndRadiusTime;
    xStream << m_fMaxEndRadiusTime;

    xStream << m_uAdvLightFlags;

    xStream << m_uMasterEntity;
    xStream << m_xOffsetFromMaster;
    xStream << m_uMasterMarker;

    Asura_ServerEntity_DestructibleLight::WriteToChunkStream(xStream);
}

void Asura_ServerEntity_AdvancedLight::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;

    xStream >> iVersion;

    xStream >> m_fMinTimeOff;
    xStream >> m_fMaxTimeOff;
    xStream >> m_fMinTimeOn;
    xStream >> m_fMaxTimeOn;

    xStream >> m_fEndColourR;
    xStream >> m_fEndColourG;
    xStream >> m_fEndColourB;

    xStream >> m_fStartColourR;
    xStream >> m_fStartColourG;
    xStream >> m_fStartColourB;

    xStream >> m_fMaxFadeDownDuration;
    xStream >> m_fMinFadeDownDuration;
    xStream >> m_fMaxFadeUpDuration;
    xStream >> m_fMinFadeUpDuration;

    xStream >> m_fMinStartColourTime;
    xStream >> m_fMaxStartColourTime;
    xStream >> m_fMinEndColourTime;
    xStream >> m_fMaxEndColourTime;

    xStream >> m_fStartRadius;
    xStream >> m_fEndRadius;

    xStream >> m_fMaxRadiusDownDuration;
    xStream >> m_fMinRadiusDownDuration;
    xStream >> m_fMaxRadiusUpDuration;
    xStream >> m_fMinRadiusUpDuration;

    xStream >> m_fMinStartRadiusTime;
    xStream >> m_fMaxStartRadiusTime;
    xStream >> m_fMinEndRadiusTime;
    xStream >> m_fMaxEndRadiusTime;

    if (iVersion >= 3) {
        ChunkData xChunk;
        unsigned int &uFlags = xChunk.m_uFlags;

        if (m_fEndColourR <= 1.0f && m_fEndColourG <= 1.0f && m_fEndColourB <= 1.0f) {
            m_fEndColourR *= 255.0f;
            m_fEndColourG *= 255.0f;
            m_fEndColourB *= 255.0f;
        }

        if (m_fStartColourR <= 1.0f && m_fStartColourG <= 1.0f && m_fStartColourB <= 1.0f) {
            m_fStartColourR *= 255.0f;
            m_fStartColourG *= 255.0f;
            m_fStartColourB *= 255.0f;
        }

        xStream >> uFlags;

        m_uLoopFade = xChunk.m_uLoopFade;
        m_uLoopRadius = xChunk.m_uLoopRadius;
        m_uUseMasterOrient = xChunk.m_uUseMasterOrient;
        m_uActive = xChunk.m_uActive;

        xStream >> m_uMasterEntity;

        xStream >> m_xOffsetFromMaster;

        if (iVersion >= 4) {
            xStream >> m_uMasterMarker;
        }
    }

    Asura_ServerEntity_DestructibleLight::ReadFromChunkStream(xStream);
}

void Asura_ServerEntity_AdvancedLight::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_ServerEntity_AdvancedLight::WriteToChunkStream(xStream);
}

void Asura_ServerEntity_AdvancedLight::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_ServerEntity_AdvancedLight::ReadFromChunkStream(xStream);
}

bool Asura_ServerEntity_AdvancedLight::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;

    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENT_REQUESTCREATEMSG:
        MakeCreateMessage(pxMessage->From);
        return true;
    case ASURA_MSG_ACTIVATE:
        m_uActive = true;
        return true;
    case ASURA_MSG_DEACTIVATE:
        m_uActive = false;
        return true;
    }

    return false;
}

void Asura_ServerEntity_AdvancedLight::Update()
{
    if (m_uMasterEntity != 999) {
        Asura_ServerEntity_PhysicalObject *pxMaster = Asura_ServerEntity_PhysicalObject::FindEntity(m_uMasterEntity);
        if (pxMaster) {
            if (m_uUseMasterOrient) {
                Asura_Vector_3 xOffset = m_xOffsetFromMaster;
                xOffset = xOffset * *pxMaster->GetOrientation();
                SetPosition(*pxMaster->GetPosition() + xOffset);
            } else {
                SetPosition(*pxMaster->GetPosition() + m_xOffsetFromMaster);
            }
        }
    }
}

void Asura_ServerEntity_AdvancedLight::MakeClientUpdateMessage()
{
    Asura_Message_AdvancedLight_ClientUpdate *pxData;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Asura_Message_AdvancedLight_ClientUpdate),
                                                            GetClassification(), 0);

    if (pxMessage) {
        pxData = (Asura_Message_AdvancedLight_ClientUpdate *)pxMessage->m_pData;

        if (pxData) {
            pxData->FillAdvancedLight(this);

            if (pxData->m_fHealth == 0.0f) {
                pxMessage->m_bGuaranteed = true;
            }
        }

        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

void Asura_ServerEntity_AdvancedLight::MakeCreateMessage(unsigned int uRequestingClientGUID)
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(109, sizeof(Asura_Message_AdvancedLight_Create),
                                                        GetClassification(), 0);

    if (pxMsg) {
        ((Asura_Message_AdvancedLight_Create *)pxMsg->m_pData)->FillAdvancedLight(this);

        pxMsg->To = ASURA_GUID_MY_CLIENT_ENTITIES;
        pxMsg->From = Guid;
        Asura_Network::SendToSpecificMachine(pxMsg, uRequestingClientGUID);
    }
}
