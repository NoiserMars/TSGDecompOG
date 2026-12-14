// Gamescene attractor node; pulls entities towards itself. About every quarter second sends an attraction pulse
// (message 63) to its target (one entity, or a quarter of all physical objects in turn, by guid). Keeps pulsing the
// entity that locked it until it arrives; cancels (message 64) when deactivated.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerNode_GamesceneAttractor.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Timers.h"
#include "RVL_Mtx.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool (*Asura_ServerNode_GamesceneAttractor::s_pfnProjectAttractServerEntity)(
    const unsigned int uGuidToAttract, const Asura_ServerNode_GamesceneAttractor *pxAttractor);

static inline bool IsAtAttractor(const Asura_Vector_3 &xAttractorPosition, const Asura_Vector_3 &xEntityPosition)
{
    return PSVECSquareDistance((const Vec *)&xAttractorPosition, (const Vec *)&xEntityPosition) < 0.1f;
}

// NOTE: CreateFromChunkBuffer inlines this ctor, so the game keeps no separate copy.
Asura_ServerNode_GamesceneAttractor::Asura_ServerNode_GamesceneAttractor(unsigned int uGuid)
    : Asura_ServerNode_GamesceneNode(uGuid), m_uTargetType(0), m_uTargetGuid(ASURA_GUID_UNREGISTERED), m_uTargetCondition(0),
      m_fTargetRange(0.0f), m_fAttractionSpeed(1.0f), m_uAttractorFlags(0),
      m_fCheckTimer(Asura_Random::GetFloat(0.0f, 0.25f)), m_uEntityMaskingCount(0), m_uLockedByGuid(ASURA_GUID_UNREGISTERED)
{
    Classification = AsuraEntityClass_AttractorNode;
    SetNeverUpdates(false);
}

Asura_ServerNode_GamesceneAttractor::~Asura_ServerNode_GamesceneAttractor()
{
}

bool Asura_ServerNode_GamesceneAttractor::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_ARRIVED:
        if (!m_bRemainActiveAfterArrival) {
            m_bIsActive = false;
            m_uLockedByGuid = ASURA_GUID_UNREGISTERED;
        }
        return true;
    }
    return Asura_ServerNode_GamesceneNode::HandleMessage(pxMessage);
}

void Asura_ServerNode_GamesceneAttractor::OnActivation()
{
    SendAttractionPulse();
}

void Asura_ServerNode_GamesceneAttractor::OnDeactivation()
{
    CancelAttraction();
}

void Asura_ServerNode_GamesceneAttractor::Update()
{
    if (!m_bIsActive)
        return;

    if (!IsAttactorLocked()) {
        m_fCheckTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fCheckTimer < 0.0f) {
            SendAttractionPulse();
            m_fCheckTimer = Asura_Random::GetFloat(0.225f, 0.275f);
        }
    } else {
        const Asura_ServerEntity_PhysicalObject *pxLockedEntity =
            Asura_ServerEntity_PhysicalObject::FindEntity(m_uLockedByGuid);
        if (pxLockedEntity && !IsAtAttractor(m_xPosition, *pxLockedEntity->GetPosition()))
            SendAttractionPulseToEntity(pxLockedEntity);
    }
}

void Asura_ServerNode_GamesceneAttractor::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerNode_GamesceneAttractor *pxAttractorNode = new Asura_ServerNode_GamesceneAttractor(uGuid);
    if (pxAttractorNode) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxAttractorNode->ReadFromChunkStream(xStream);
    }
}

void Asura_ServerNode_GamesceneAttractor::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion == 2) {
        Asura_ServerNode_GamesceneNode::ReadFromChunkStream(xStream);
        xStream >> m_uTargetType;
        xStream >> m_uTargetGuid;
        xStream >> m_uTargetCondition;
        xStream >> m_fTargetRange;
        xStream >> m_fAttractionSpeed;
        xStream >> m_uAttractorFlags;
    } else if (iVersion == 1) {
        Asura_ServerNode_GamesceneNode::ReadFromChunkStream(xStream);
        xStream >> m_uTargetType;
        xStream >> m_uTargetGuid;
        xStream >> m_uTargetCondition;
        xStream >> m_fTargetRange;
        m_fAttractionSpeed = 1.0f;
        xStream >> m_uAttractorFlags;
    } else if (iVersion == 0) {
        Asura_ServerNode_GamesceneNode::ReadFromChunkStream(xStream);
        xStream >> m_uTargetType;
        xStream >> m_uTargetGuid;
        xStream >> m_uTargetCondition;
        xStream >> m_fTargetRange;
        m_fAttractionSpeed = 1.0f;
    }
}

void Asura_ServerNode_GamesceneAttractor::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2;
    Asura_ServerNode_GamesceneNode::WriteToChunkStream(xStream);
    xStream << m_uTargetType;
    xStream << m_uTargetGuid;
    xStream << m_uTargetCondition;
    xStream << m_fTargetRange;
    xStream << m_fAttractionSpeed;
    xStream << m_uAttractorFlags;
}

void Asura_ServerNode_GamesceneAttractor::SendAttractionPulse()
{
    switch (m_uTargetType) {
    case 0: {
        if (s_pfnProjectAttractServerEntity && s_pfnProjectAttractServerEntity(m_uTargetGuid, this))
            return;
        Asura_ServerEntity_PhysicalObject *pxPhysicalObject = Asura_ServerEntity_PhysicalObject::FindEntity(m_uTargetGuid);
        if (pxPhysicalObject) {
            if (!pxPhysicalObject->IsDead())
                SendAttractionPulseToEntity(pxPhysicalObject);
        }
        break;
    }
    case 1: {
        if (++m_uEntityMaskingCount > 3)
            m_uEntityMaskingCount = 0;
        Asura_Hashed_List_ConstIt<Asura_ServerEntity_PhysicalObject> xPhyObjIter(&Asura_ServerEntity_PhysicalObject::s_xList);
        while (!xPhyObjIter.Done()) {
            const Asura_ServerEntity_PhysicalObject *pxPhyObj = xPhyObjIter.GetCurrent();
            xPhyObjIter.Next();
            if ((pxPhyObj->Guid & 3) == m_uEntityMaskingCount) {
                SendAttractionPulseToEntity(pxPhyObj);
                if (m_uLockedByGuid != ASURA_GUID_UNREGISTERED)
                    return;
            }
        }
        break;
    }
    }
}

void Asura_ServerNode_GamesceneAttractor::SendAttractionPulseToEntity(
    const Asura_ServerEntity_PhysicalObject *const pxPhysicalObject) const
{
    if (pxPhysicalObject->IsDead())
        return;
    if (m_uTargetCondition == 0) {
        if ((*pxPhysicalObject->GetPosition() - m_xPosition).MagnitudeSquared() > m_fTargetRange * m_fTargetRange)
            return;
    }

    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE, sizeof(Axon_Msg_Gamescene_Attractor_Node_Pulse), 0, 0);
    if (pxMessage) {
        Axon_Msg_Gamescene_Attractor_Node_Pulse *pxData = (Axon_Msg_Gamescene_Attractor_Node_Pulse *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uAttractorGuid = Guid;
            pxData->m_xAttractorPosition = m_xPosition;
            pxData->m_uAttractorCondition = m_uTargetCondition;
            pxData->m_fSpeed = m_fAttractionSpeed;
            Send(pxMessage, pxPhysicalObject->Guid);
        }
    }
}

void Asura_ServerNode_GamesceneAttractor::CancelAttraction()
{
    if (m_uLockedByGuid != ASURA_GUID_UNREGISTERED) {
        Asura_ServerEntity_PhysicalObject *pxPhysicalObject = Asura_ServerEntity_PhysicalObject::FindEntity(m_uLockedByGuid);
        if (pxPhysicalObject && !pxPhysicalObject->IsDead()) {
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_CANCEL, sizeof(Axon_Msg_Gamescene_Attractor_Node_Cancel), 0, 0);
            if (!pxMessage)
                return;
            Axon_Msg_Gamescene_Attractor_Node_Cancel *pxData = (Axon_Msg_Gamescene_Attractor_Node_Cancel *)pxMessage->m_pData;
            if (!pxData)
                return;
            pxData->m_uAttractorGuid = Guid;
            Send(pxMessage, pxPhysicalObject->Guid);
        }
        m_uLockedByGuid = ASURA_GUID_UNREGISTERED;
    }
}

bool Asura_ServerNode_GamesceneAttractor::IsBaseOrDerivativeOf(unsigned short usClassification) const
{
    if (usClassification == AsuraEntityClass_AttractorNode)
        return true;
    return Asura_ServerNode_GamesceneNode::IsBaseOrDerivativeOf(usClassification);
}
