// Server physical object: physics object, health, skin and animation, the waypoint links its bounding box blocks,
// parent-entity linking, and chunk data (reads every older chunk version).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_PhysicalObject.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_Entity_Server.h"
#include "Asura_Physics_Object.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "Asura_AI_Navigation.h"
#include "Asura_Shape_System.h"
#include "Asura_Shape.h"
#include "Asura_Teleport_Messages.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Collision_Object.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Animation.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Maths.h"
#include "Asura_Mem.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_RoundToInt.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_PhysicalObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_PhysicalObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_PhysicalObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_PhysicalObject> Asura_ServerEntity_PhysicalObject::s_xList(5);

// Waypoints inside the box under test and the links found blocked; shared by every object's calculation.
unsigned short Asura_ServerEntity_PhysicalObject::s_usNumWaypoints;
unsigned short *Asura_ServerEntity_PhysicalObject::s_pusWaypoints;
unsigned char Asura_ServerEntity_PhysicalObject::s_ucNumLinksToBlock;
Asura_AI_NavConnection_Index *Asura_ServerEntity_PhysicalObject::s_pxLinksToBlock;
unsigned int Asura_ServerEntity_PhysicalObject::s_uNumWaypointsToInclude = 255;

Asura_ServerEntity_PhysicalObject::Asura_ServerEntity_PhysicalObject(int iBBIndex)
    : Asura_Entity_Server(999), m_pxDynamicObject(0), m_uPhysicalObjectFlags(0), m_uFileID(0), m_uSkinID(0),
      m_uAnimID(0), m_uAnimFileID(0), m_iAnimFlags(1), m_fAnimTimer(0.0f), m_fAnimEndTime(1.0f), m_fHealth(0.0f),
      m_iBBIndex(iBBIndex), m_uParentGuid(ASURA_GUID_UNREGISTERED), m_uParentMarkerHashID(0), m_ePhysicsTypeBeforeAttach(ASURA_PHYSICS_OBJECT_DYNAMIC),
      m_sTextureAnimationSpeed(100), m_ucTextureAnimationSequence(0), m_uFlags(0), m_ucNumLinksToBlock(0),
      m_pxLinksToBlock(0)
{
    s_xList.AddToList(this);
}

Asura_ServerEntity_PhysicalObject::~Asura_ServerEntity_PhysicalObject()
{
    s_xList.RemoveFromList(this);
    if (m_pxDynamicObject)
        Asura_Physics_Object::Destroy(m_pxDynamicObject);
    BlockLinks(false);
    free(m_pxLinksToBlock);
}

bool Asura_ServerEntity_PhysicalObject::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;

    switch (pxMessage->GetMsgID()) {
    case ASURA_MSG_DESTRUCT:
        SendMessagesForEvent(3);
        SetThisAndClientsAsDestroyed();
        return true;
    case ASURA_MSG_CHANGE_ANIMATION: {
        const Asura_Message_PhysicalObject_ChangeAnimation *pxData =
            (const Asura_Message_PhysicalObject_ChangeAnimation *)pxMessage->GetData();
        ChangeAnim(pxData->m_uAnimID, pxData->m_uAnimFileID, pxData->m_iFlags, pxData->m_fTweenDuration,
                   pxData->m_fStartTime, pxData->m_fEndTime);
        return true;
    }
    case ASURA_MSG_TEXTUREANIMATION: {
        const Asura_Message_TextureAnimation *pxData = (const Asura_Message_TextureAnimation *)pxMessage->GetData();
        if (pxData->m_bChangeSequence)
            m_ucTextureAnimationSequence = (unsigned char)pxData->m_uSequence;
        if (pxData->m_bChangeSpeed)
            m_sTextureAnimationSpeed = (short)RoundToInt(100.0f * pxData->m_fSpeed);
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;
    }
    case ASURA_MSG_HIDE:
    case ASURA_MSG_UNHIDE:
        if (pxMessage->GetMsgID() == ASURA_MSG_HIDE)
            SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 0x40);
        else
            SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~0x40);
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;
    case ASURA_MSG_COLLISIONSON:
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~4);
        UpdateWaypointLinkBlocks(false);
        return true;
    case ASURA_MSG_COLLISIONSOFF:
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 4);
        UpdateWaypointLinkBlocks(false);
        return true;
    case ASURA_MSG_HIDEFORCUTSCENE:
        HandleHideForCutscene(*(const unsigned char *)pxMessage->GetData() != 0);
        return true;
    case ASURA_MSG_SET_DESTRUCTIBLE: {
        const unsigned char *pucData = (const unsigned char *)pxMessage->GetData();
        if (pucData)
            m_bIsDestructible = *pucData;
        return true;
    }
    case ASURA_MSG_LINK_TO_PARENT: {
        const Asura_Message_PhysicalObject_LinkToParent *pxData =
            (const Asura_Message_PhysicalObject_LinkToParent *)pxMessage->GetData();
        LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), false);
        return true;
    }
    case ASURA_MSG_LINK_TO_PARENT_WITH_PHYSICS: {
        const Asura_Message_PhysicalObject_LinkToParent *pxData =
            (const Asura_Message_PhysicalObject_LinkToParent *)pxMessage->GetData();
        LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), true);
        return true;
    }
    case ASURA_MSG_LINK_TO_PARENT_BONE_RELATIVE: {
        const Asura_Message_PhysicalObject_LinkToParentBoneRelative *pxData =
            (const Asura_Message_PhysicalObject_LinkToParentBoneRelative *)pxMessage->GetData();
        LinkToParent(pxData->GetParentGuid(), pxData->GetPosition(), pxData->GetOrientation(), pxData->GetBoneID());
        return true;
    }
    case ASURA_MSG_LINK_TO_PARENT_STICKY: {
        const Asura_Message_PhysicalObject_LinkToParentSticky *pxData =
            (const Asura_Message_PhysicalObject_LinkToParentSticky *)pxMessage->GetData();
        LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), pxData->GetBoneID(), pxData->GetPosition());
        return true;
    }
    case ASURA_MSG_UNLINK_FROM_PARENT:
        UnlinkFromParent();
        return true;
    case ASURA_MSG_DIALOGUE_PLAYLINEONENTITY:
        Asura_Network::Forward(pxMessage, ASURA_GUID_ALL_CLIENTMACHINES, GetGuid(), false);
        return true;
    case ASURA_MSGID_TELEPORT: {
        const Asura_Message_Teleport *pxData = (const Asura_Message_Teleport *)pxMessage->GetData();
        if (pxData) {
            Asura_Matrix_3x3 xOrientation;
            Asura_Vector_3 xPosition;
            pxData->GetPosition(xPosition);
            pxData->GetOrientation(xOrientation);
            TeleportTo(xPosition, xOrientation, true);
        }
        return true;
    }
    }
    return Asura_Entity_Server::HandleMessage(pxMessage);
}

void Asura_ServerEntity_PhysicalObject::Update()
{
    if (m_uAnimID)
        m_fAnimTimer += Asura_Timers::GetGameTimeSlice();
    if (m_uParentGuid != ASURA_GUID_UNREGISTERED && !(m_uPhysicalObjectFlags & 0x4000)) {
        Asura_ServerEntity_PhysicalObject *pxParent = s_xList.FindObject(GetParentGuid(), true);
        if (pxParent)
            SetPosition(*pxParent->GetPosition());
    }
    Asura_Entity::Update();
}

void Asura_ServerEntity_PhysicalObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 16;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << *GetPosition();
    Asura_Quat xOrientation;
    xOrientation.FromMatrix(*GetOrientation());
    xOrientation.Normalise();
    xStream << xOrientation;
    xStream << m_fHealth;
    xStream << m_uFileID;
    xStream << m_uSkinID;
    xStream << m_uAnimID;
    xStream << m_uAnimFileID;
    xStream << m_iAnimFlags;
    xStream << m_iBBIndex;
    xStream << m_uFlags;
    xStream << m_uPhysicalObjectFlags;
    xStream << m_fAnimTimer;
    xStream << m_sTextureAnimationSpeed;
    xStream << m_ucTextureAnimationSequence;
    xStream << m_ucNumLinksToBlock;
    xStream << m_fAnimEndTime;
    xStream.WritePadding((4 - xStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
    for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++) {
        xStream << m_pxLinksToBlock[uc].m_usWaypointIndex;
        xStream << m_pxLinksToBlock[uc].m_usConnectionIndex;
    }
}

void Asura_ServerEntity_PhysicalObject::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_Entity_Server::ReadFromChunkStream(xStream);
    Asura_Quat xOrientation;
    Asura_Vector_3 xPosition;
    xStream >> xPosition;
    xStream >> xOrientation;
    xStream >> m_fHealth;
    xStream >> m_uFileID;
    xStream >> m_uSkinID;
    xStream >> m_uAnimID;
    xStream >> m_uAnimFileID;
    xStream >> m_iAnimFlags;
    xStream >> m_iBBIndex;
    ResetCollisionObject();
    xStream >> m_uFlags;
    m_bBlockedLinks = false;
    xStream >> m_uPhysicalObjectFlags;
    xStream >> m_fAnimTimer;
    xStream >> m_sTextureAnimationSpeed;
    xStream >> m_ucTextureAnimationSequence;
    xStream >> m_ucNumLinksToBlock;
    xStream >> m_fAnimEndTime;
    xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
    free(m_pxLinksToBlock);
    m_pxLinksToBlock = (Asura_AI_NavConnection_Index *)malloc(m_ucNumLinksToBlock * sizeof(Asura_AI_NavConnection_Index));
    for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++) {
        xStream >> m_pxLinksToBlock[uc].m_usWaypointIndex;
        xStream >> m_pxLinksToBlock[uc].m_usConnectionIndex;
    }
    Asura_Matrix_3x3 xMat;
    xOrientation.ToMatrix(xMat);
    InitialisePosition(xPosition);
    SetOrientation(xMat);
    UpdateWaypointLinkBlocks(false);
}

void Asura_ServerEntity_PhysicalObject::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_AI_NavConnection_Index xLink;
    ChunkData xData;
    memset(&xData, 0, sizeof(xData));
    *(int *)pcChunkBuffer = 16;
    pcChunkBuffer += sizeof(int);
    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);
    xData.m_xPosition = *GetPosition();
    xData.m_xOrientation.FromMatrix(*GetOrientation());
    xData.m_xOrientation.Normalise();
    xData.m_fHealth = m_fHealth;
    xData.m_uFileID = m_uFileID;
    xData.m_uSkinID = m_uSkinID;
    xData.m_uAnimID = m_uAnimID;
    xData.m_uAnimFileID = m_uAnimFileID;
    xData.m_iAnimFlags = m_iAnimFlags;
    xData.m_iBBIndex = m_iBBIndex;
    xData.m_uFlags = m_uFlags;
    xData.m_uPhysicalObjectFlags = m_uPhysicalObjectFlags;
    xData.m_fAnimTimer = m_fAnimTimer;
    xData.m_sTextureAnimationSpeed = m_sTextureAnimationSpeed;
    xData.m_ucTextureAnimationSequence = m_ucTextureAnimationSequence;
    xData.m_ucNumLinksToBlock = m_ucNumLinksToBlock;
    xData.m_fAnimEndTime = m_fAnimEndTime;
    *(ChunkData *)pcChunkBuffer = xData;
    pcChunkBuffer += sizeof(ChunkData);
    for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++) {
        xLink = m_pxLinksToBlock[uc];
        *(Asura_AI_NavConnection_Index *)pcChunkBuffer = xLink;
        pcChunkBuffer += sizeof(Asura_AI_NavConnection_Index);
    }
}

void Asura_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion >= 15)
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);

    if ((unsigned int)(iVersion - 13) <= 3) {
        ChunkData xData;
        if (iVersion == 13) {
            *(ChunkDataV13 *)&xData =
                *(const ChunkDataV13 *)pcChunkBuffer;
            pcChunkBuffer += sizeof(ChunkDataV13);
        } else {
            xData = *(const ChunkData *)pcChunkBuffer;
            pcChunkBuffer += sizeof(ChunkData);
        }
        m_fHealth = xData.m_fHealth;
        m_uFileID = xData.m_uFileID;
        m_uSkinID = xData.m_uSkinID;
        m_uAnimID = xData.m_uAnimID;
        m_uAnimFileID = xData.m_uAnimFileID;
        m_iAnimFlags = xData.m_iAnimFlags;
        m_uPhysicalObjectFlags = xData.m_uPhysicalObjectFlags;
        if (iVersion == 15 && ((m_uPhysicalObjectFlags & 2) || GetClassification() == 19))
            m_uPhysicalObjectFlags |= 0x2000;
        m_iBBIndex = xData.m_iBBIndex;
        ResetCollisionObject();
        m_uFlags = xData.m_uFlags & ~0x40000000;
        if (iVersion < 15)
            ReadEventsFromChunkBuffer(pcChunkBuffer);
        m_fAnimTimer = xData.m_fAnimTimer;
        if (iVersion >= 14)
            m_fAnimEndTime = xData.m_fAnimEndTime;
        m_sTextureAnimationSpeed = xData.m_sTextureAnimationSpeed;
        m_ucTextureAnimationSequence = xData.m_ucTextureAnimationSequence;
        m_ucNumLinksToBlock = xData.m_ucNumLinksToBlock;
        if (m_ucNumLinksToBlock) {
            if (m_pxLinksToBlock)
                free(m_pxLinksToBlock);
            m_pxLinksToBlock =
                (Asura_AI_NavConnection_Index *)malloc(m_ucNumLinksToBlock * sizeof(Asura_AI_NavConnection_Index));
            for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++) {
                m_pxLinksToBlock[uc] = *(const Asura_AI_NavConnection_Index *)pcChunkBuffer;
                pcChunkBuffer += sizeof(Asura_AI_NavConnection_Index);
            }
        }
        Asura_Matrix_3x3 xOrientation;
        xData.m_xOrientation.ToMatrix(xOrientation);
        InitialisePosition(xData.m_xPosition);
        SetOrientation(xOrientation);
    } else if (iVersion == 12) {
        ChunkDataV12 xData;
        xData = *(const ChunkDataV12 *)pcChunkBuffer;
        pcChunkBuffer += sizeof(ChunkDataV12);
        Asura_Matrix_3x3 xOrientation;
        xData.m_xOrientation.ToMatrix(xOrientation);
        InitialisePosition(xData.m_xPosition);
        SetOrientation(xOrientation);
        m_fHealth = xData.m_fHealth;
        m_uFileID = xData.m_uFileID;
        m_uSkinID = xData.m_uSkinID;
        m_uAnimID = xData.m_uAnimID;
        m_uAnimFileID = xData.m_uAnimFileID;
        m_iAnimFlags = xData.m_iAnimFlags;
        m_uPhysicalObjectFlags = xData.m_uPhysicalObjectFlags;
        m_iBBIndex = xData.m_iBBIndex;
        ResetCollisionObject();
        m_uFlags = xData.m_iFlags;
        ReadEventsFromChunkBuffer(pcChunkBuffer);
        m_fAnimTimer = xData.m_fAnimTimer;
        m_sTextureAnimationSpeed = xData.m_sTextureAnimationSpeed;
        m_ucTextureAnimationSequence = xData.m_ucTextureAnimationSequence;
    } else if (iVersion == 11) {
        ChunkDataV11 xData;
        xData = *(const ChunkDataV11 *)pcChunkBuffer;
        pcChunkBuffer += sizeof(ChunkDataV11);
        Asura_Matrix_3x3 xOrientation;
        xData.m_xOrientation.ToMatrix(xOrientation);
        InitialisePosition(xData.m_xPosition);
        SetOrientation(xOrientation);
        m_fHealth = xData.m_fHealth;
        m_uFileID = xData.m_uFileID;
        m_uSkinID = xData.m_uSkinID;
        m_uAnimID = xData.m_uAnimID;
        m_uAnimFileID = xData.m_uAnimFileID;
        m_iAnimFlags = xData.m_iAnimFlags;
        m_uPhysicalObjectFlags = xData.m_uPhysicalObjectFlags;
        m_iBBIndex = xData.m_iBBIndex;
        ResetCollisionObject();
        m_uFlags = xData.m_iFlags;
        ReadEventsFromChunkBuffer(pcChunkBuffer);
        m_fAnimTimer = xData.m_fAnimTimer;
        m_sTextureAnimationSpeed = xData.m_sTextureAnimationSpeed;
        m_ucTextureAnimationSequence = xData.m_ucTextureAnimationSequence;
    } else if (iVersion == 9 || iVersion == 10) {
        ChunkDataV10 xData;
        xData = *(const ChunkDataV10 *)pcChunkBuffer;
        pcChunkBuffer += sizeof(ChunkDataV10);
        Asura_Matrix_3x3 xOrientation;
        xData.m_xOrientation.ToMatrix(xOrientation);
        InitialisePosition(xData.m_xPosition);
        SetOrientation(xOrientation);
        m_fHealth = xData.m_fHealth;
        m_uFileID = xData.m_uFileID;
        m_uSkinID = xData.m_uSkinID;
        m_uAnimID = xData.m_uAnimID;
        m_uAnimFileID = xData.m_uAnimFileID;
        m_iAnimFlags = xData.m_iAnimFlags;
        m_uPhysicalObjectFlags = xData.m_uPhysicalObjectFlags;
        m_iBBIndex = xData.m_iBBIndex;
        ResetCollisionObject();
        m_uFlags = xData.m_iFlags;
        ReadEventsFromChunkBuffer(pcChunkBuffer);
        m_fAnimTimer = xData.m_fAnimTimer;
        m_sTextureAnimationSpeed = xData.m_sTextureAnimationSpeed;
        m_ucTextureAnimationSequence = xData.m_ucTextureAnimationSequence;
    }

    m_uFlags &= 0xc0000000;
    if (iVersion < 10)
        m_uPhysicalObjectFlags = (m_uPhysicalObjectFlags & 0xff) | ((m_uPhysicalObjectFlags << 8) & 0xffff0000);
    if (iVersion < 7)
        m_uPhysicalObjectFlags |= 1;
    if (iVersion < 8)
        m_uPhysicalObjectFlags &= ~4;
    UpdateSkinPhysicalObjectFlag();
    UpdateWaypointLinkBlocks(false);
}

int Asura_ServerEntity_PhysicalObject::GetChunkBufferSize()
{
    return Asura_Entity_Server::GetChunkBufferSize() + sizeof(int) + sizeof(ChunkData) +
           m_ucNumLinksToBlock * sizeof(Asura_AI_NavConnection_Index);
}

void Asura_ServerEntity_PhysicalObject::MakeDead()
{
    m_fHealth = 0.0f;
    SendMessagesForEvent(3);
}

inline Asura_Shape *Asura_Shape_Handler::GetShape(unsigned int uHash)
{
    return m_xShapeTree.GetDataByHash(uHash, true);
}

void Asura_ServerEntity_PhysicalObject::ResetCollisionObject()
{
    if (GetClassification() != 6 && m_pxDynamicObject) {
    const Asura_Shape *pxShape = 0;
    if (GetShapeFileID())
        pxShape = Asura_Shape_System::s_xHandler.GetShape(GetShapeFileID());
    if ((m_uPhysicalObjectFlags & 0x10) || (m_uPhysicalObjectFlags & 0x80))
        m_pxDynamicObject->SetIgnore(true);
    else if (pxShape && (pxShape->m_uFlags & 2))
        m_pxDynamicObject->SetIgnore(true);
    else if (m_uPhysicalObjectFlags & 4)
        m_pxDynamicObject->SetIgnore(true);
    m_pxDynamicObject->SetCollisionObject(
        Asura_Dynamic_Extents::GetCollisionObject(m_iBBIndex, GetShapeFileID(), Guid));
    }
}

void Asura_ServerEntity_PhysicalObject::SetPhysicalObjectFlags(unsigned int uFlags)
{
    unsigned int uOldFlags = m_uPhysicalObjectFlags;
    m_uPhysicalObjectFlags = uFlags;
    unsigned int uChanged = uOldFlags ^ uFlags;
    UpdateSkinPhysicalObjectFlag();
    if ((uChanged & 4) && m_pxDynamicObject) {
        if (m_uPhysicalObjectFlags & 4) {
            m_pxDynamicObject->SetIgnore(true);
        } else {
            const Asura_Shape *pxShape = 0;
            if (GetShapeFileID())
                pxShape = Asura_Shape_System::s_xHandler.GetShape(GetShapeFileID());
            if (!(m_uPhysicalObjectFlags & 0x10) && (!pxShape || !(pxShape->m_uFlags & 2)))
                m_pxDynamicObject->SetIgnore(false);
        }
    }
    if (uChanged & 0x80) {
        ForceUpdateMessage();
        MakeClientUpdateMessage();
    }
}

void Asura_ServerEntity_PhysicalObject::SetHealth(float fHealth)
{
    m_fHealth = fHealth;
}

void Asura_ServerEntity_PhysicalObject::SetNoCollisionsFlag(bool bNoCollisions)
{
    if (bNoCollisions)
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 4);
    else
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~4);
}

void Asura_ServerEntity_PhysicalObject::SetBlockWaypointExpansionFlag(bool bBlock)
{
    if (bBlock)
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 0x2000);
    else
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~0x2000);
}

void Asura_ServerEntity_PhysicalObject::SetAttachedWithPhysicsFlag(bool bAttachedWithPhysics)
{
    if (bAttachedWithPhysics)
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 0x4000);
    else
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~0x4000);
}

void Asura_ServerEntity_PhysicalObject::SetBlockWaypointLinksFlag(bool bBlock)
{
    if (bBlock)
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 0x200);
    else
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~0x200);
}

void Asura_ServerEntity_PhysicalObject::InitialiseWaypointLinkBlockCalculations(unsigned int uMaxWaypointsToInclude)
{
    if (!s_pxLinksToBlock) {
        s_pusWaypoints = (unsigned short *)malloc(uMaxWaypointsToInclude * sizeof(unsigned short));
        s_pxLinksToBlock = (Asura_AI_NavConnection_Index *)malloc(255 * sizeof(Asura_AI_NavConnection_Index));
        s_uNumWaypointsToInclude = uMaxWaypointsToInclude;
        s_usNumWaypoints = 0;
        s_ucNumLinksToBlock = 0;
    }
}

void Asura_ServerEntity_PhysicalObject::ShutdownWaypointLinkBlockCalculations()
{
    if (s_pxLinksToBlock) {
        free(s_pusWaypoints);
        s_pusWaypoints = 0;
        free(s_pxLinksToBlock);
        s_pxLinksToBlock = 0;
    }
}

bool Asura_ServerEntity_PhysicalObject::CalculateWaypointLinkBlocks(bool bForceUpdate)
{
    if (!s_pxLinksToBlock)
        return false;
    if (!HasBlockWaypointLinksFlag()) {
        if (m_ucNumLinksToBlock) {
            m_ucNumLinksToBlock = 0;
            free(m_pxLinksToBlock);
            m_pxLinksToBlock = 0;
            return true;
        }
        return false;
    }
    if (HasBlockedLinks() && !bForceUpdate)
        return false;
    unsigned char ucOldCount = m_ucNumLinksToBlock;
    Asura_AI_NavConnection_Index *pxOldList = m_pxLinksToBlock;
    m_ucNumLinksToBlock = 0;
    m_pxLinksToBlock = 0;
    s_usNumWaypoints = 0;
    s_ucNumLinksToBlock = 0;
    Asura_AI_Navigation_System::s_xHandler.TestWaypointsInBB(m_pxDynamicObject->GetBoundingBox(), WaypointCallback);
    TestForBlockedLinks();
    if (s_ucNumLinksToBlock) {
        m_ucNumLinksToBlock = s_ucNumLinksToBlock;
        m_pxLinksToBlock = (Asura_AI_NavConnection_Index *)malloc(s_ucNumLinksToBlock * sizeof(Asura_AI_NavConnection_Index));
        Asura_Mem::Platform_Copy(m_pxLinksToBlock, s_pxLinksToBlock,
                                 s_ucNumLinksToBlock * sizeof(Asura_AI_NavConnection_Index));
    }
    if (ucOldCount != m_ucNumLinksToBlock) {
        free(pxOldList);
        return true;
    }
    bool bDifferent = false;
    for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++) {
        if (pxOldList[uc] != m_pxLinksToBlock[uc]) {
            bDifferent = true;
            break;
        }
    }
    free(pxOldList);
    return bDifferent;
}

void Asura_ServerEntity_PhysicalObject::TestForBlockedLinks()
{
    const Asura_AI_NavVertex *pxWaypoint;
    const Asura_AI_NavVertex *pxOther;
    s_ucNumLinksToBlock = 0;
    for (unsigned short us = 0; us < s_usNumWaypoints; us++) {
        unsigned int uWaypoint = s_pusWaypoints[us];
        pxWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(uWaypoint);
        for (unsigned char uc = 0; uc < pxWaypoint->m_ucNumConnections; uc++) {
            unsigned int uOther = pxWaypoint->m_pxConnections[uc].m_usIndex;
            pxOther = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(uOther);
            for (float fHeight = 0.0f; fHeight < 1.99f; fHeight += 0.5f) {
                Asura_Vector_3 xStart = pxWaypoint->m_xPosition;
                xStart.y -= fHeight;
                Asura_Vector_3 xDirection = pxOther->m_xPosition - pxWaypoint->m_xPosition;
                float fLength = xDirection.Magnitude();
                xDirection *= 1.0f / fLength;
                float fDistance;
                if (Asura_Maths::RayIntersectsBoundingBox(xStart, xDirection, m_pxDynamicObject->GetBoundingBox(), &fDistance,
                                                         0, 0, 0) &&
                    fDistance <= fLength) {
                    if (s_ucNumLinksToBlock < 255) {
                        s_pxLinksToBlock[s_ucNumLinksToBlock].m_usWaypointIndex = uWaypoint;
                        s_pxLinksToBlock[s_ucNumLinksToBlock].m_usConnectionIndex = uc;
                        s_ucNumLinksToBlock++;
                    }
                    bool bBlockLinkComingOtherWay = true;
                    for (unsigned short usTest = 0; usTest < s_usNumWaypoints && bBlockLinkComingOtherWay; usTest++) {
                        if (uOther == s_pusWaypoints[usTest])
                            bBlockLinkComingOtherWay = false;
                    }
                    if (bBlockLinkComingOtherWay) {
                        for (unsigned char ucBack = 0; ucBack < pxOther->m_ucNumConnections; ucBack++) {
                            if (uWaypoint == pxOther->m_pxConnections[ucBack].m_usIndex) {
                                if (s_ucNumLinksToBlock < 255) {
                                    s_pxLinksToBlock[s_ucNumLinksToBlock].m_usWaypointIndex = uOther;
                                    s_pxLinksToBlock[s_ucNumLinksToBlock].m_usConnectionIndex = ucBack;
                                    s_ucNumLinksToBlock++;
                                }
                                break;
                            }
                        }
                    }
                    break;
                }
            }
        }
    }
}

bool Asura_ServerEntity_PhysicalObject::WaypointCallback(unsigned short usWaypointIndex)
{
    if (s_usNumWaypoints < s_uNumWaypointsToInclude) {
        s_pusWaypoints[s_usNumWaypoints++] = usWaypointIndex;
        return true;
    }
    return false;
}

void Asura_ServerEntity_PhysicalObject::UpdateWaypointLinkBlocks(bool bForceRemoval)
{
    bool bShouldBlockLinks = false;
    if (!bForceRemoval && HasBlockWaypointLinksFlag() && !HasNoCollisionsFlag())
        bShouldBlockLinks = true;
    BlockLinks(bShouldBlockLinks);
}

void Asura_ServerEntity_PhysicalObject::BlockLinks(bool bBlock)
{
    if (bBlock != m_bBlockedLinks) {
        for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++)
            Asura_AI_Navigation_System::s_xHandler.MarkConnectionAsBlocked(m_pxLinksToBlock[uc], bBlock);
        m_bBlockedLinks = bBlock;
    }
}

void Asura_ServerEntity_PhysicalObject::ChangeAnim(unsigned int uAnimID, unsigned int uAnimFileID, int iAnimFlags,
                                                   float fTweenDuration, float fStartTime, float fEndTime)
{
    m_uAnimID = uAnimID;
    m_iAnimFlags = iAnimFlags;
    m_fAnimTimer = 0.0f;
    m_fAnimEndTime = fEndTime;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(8, sizeof(Asura_Message_PhysicalObject_ChangeAnimation), 0, 0);
    if (pxMessage) {
        Asura_Message_PhysicalObject_ChangeAnimation *pxData =
            (Asura_Message_PhysicalObject_ChangeAnimation *)pxMessage->m_pData;
        pxData->m_uAnimID = uAnimID;
        pxData->m_uAnimFileID = uAnimFileID;
        pxData->m_iFlags = iAnimFlags;
        pxData->m_fTweenDuration = fTweenDuration;
        pxData->m_fStartTime = fStartTime;
        pxData->m_fEndTime = fEndTime;
        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

void Asura_ServerEntity_PhysicalObject::SendOnDestructionMessages()
{
    SendMessagesForEvent(3);
}

void Asura_ServerEntity_PhysicalObject::SetBBIndex(int iBBIndex)
{
    m_iBBIndex = iBBIndex;
    ResetCollisionObject();
}

bool Asura_ServerEntity_PhysicalObject::LOSTest(const Asura_LOS_InputData *pxInputData,
                                                Asura_LOS_OutputData *pxOutputData) const
{
    if (pxInputData->m_uEntityToIgnore == GetGuid())
        return false;
    if (m_uPhysicalObjectFlags & 0x10)
        return false;
    if (IsIgnoreForLOS())
        return false;
    if (!m_pxDynamicObject)
        return false;
    const Asura_Collision_Object *pxCollisionObject = m_pxDynamicObject->GetCollisionObject();
    if (!pxCollisionObject)
        return false;
    if (!pxCollisionObject->LOSTest(*GetPosition(), *GetOrientation(), pxInputData, pxOutputData))
        return false;
    pxOutputData->m_uHitEntity = GetGuid();
    return true;
}

void Asura_ServerEntity_PhysicalObject::HideForCutscene(bool bHide)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(103, sizeof(bool), 0, 0);
    *(bool *)pxMessage->m_pData = bHide;
    pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
    pxMessage->From = GetGuid();
    Asura_Network::Send(pxMessage, true, true);
    HandleHideForCutscene(bHide);
}

bool Asura_ServerEntity_PhysicalObject::LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash,
                                                     const bool bWithPhysics)
{
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
    Asura_Message_PhysicalObject_LinkToParent *pxData;
    unsigned short usMsgID = 130;
    if (bWithPhysics)
        usMsgID = 131;
    Asura_Message *pxMessage =
        Asura_Network::CreateMessage(usMsgID, sizeof(Asura_Message_PhysicalObject_LinkToParent), 0, 0);
    if (!pxMessage)
        return false;
    pxData = (Asura_Message_PhysicalObject_LinkToParent *)pxMessage->GetData();
    if (!pxData)
        return false;
    m_uParentGuid = uParentGuid;
    m_uParentMarkerHashID = uMarkerHash;
    SetAttachedWithPhysicsFlag(bWithPhysics);
    if (m_pxDynamicObject) {
        if (bWithPhysics) {
            m_ePhysicsTypeBeforeAttach = m_pxDynamicObject->GetType();
            m_pxDynamicObject->ChangeType(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
            Asura_ServerEntity_PhysicalObject *pxParent = FindEntity(uParentGuid);
            if (pxParent)
                m_pxDynamicObject->SetHandleToIgnore(pxParent->GetPhysicsObjectHandle());
        } else {
            m_pxDynamicObject->SetIgnore(true);
        }
    }
    pxData->SetParentGuid(uParentGuid);
    pxData->SetMarkerHash(uMarkerHash);
    pxMessage->UseGuaranteedDelivery();
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    return true;
    }
    return false;
}

bool Asura_ServerEntity_PhysicalObject::LinkToParent(const unsigned int uParentGuid, const Asura_Vector_3 &xPosition,
                                                     const Asura_Quat &xOrientation, const unsigned int uBoneID)
{
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
    Asura_Message_PhysicalObject_LinkToParentBoneRelative *pxData;
    Asura_Message *pxMessage =
        Asura_Network::CreateMessage(132, sizeof(Asura_Message_PhysicalObject_LinkToParentBoneRelative), 0, 0);
    if (!pxMessage)
        return false;
    pxData = (Asura_Message_PhysicalObject_LinkToParentBoneRelative *)pxMessage->GetData();
    if (!pxData)
        return false;
    m_uParentGuid = uParentGuid;
    m_pxDynamicObject->SetIgnore(true);
    pxData->SetParentGuid(uParentGuid);
    pxData->SetBoneID(uBoneID);
    pxData->SetPosition(xPosition);
    pxData->SetOrientation(xOrientation);
    pxMessage->UseGuaranteedDelivery();
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    return true;
    }
    return false;
}

bool Asura_ServerEntity_PhysicalObject::LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash,
                                                     const unsigned int uBoneID, const Asura_Vector_3 &xPosition)
{
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
    Asura_Message_PhysicalObject_LinkToParentSticky *pxData;
    Asura_Message *pxMessage =
        Asura_Network::CreateMessage(133, sizeof(Asura_Message_PhysicalObject_LinkToParentSticky), 0, 0);
    if (!pxMessage)
        return false;
    pxData = (Asura_Message_PhysicalObject_LinkToParentSticky *)pxMessage->GetData();
    if (!pxData)
        return false;
    m_uParentGuid = uParentGuid;
    m_pxDynamicObject->SetIgnore(true);
    pxData->SetParentGuid(uParentGuid);
    pxData->SetMarkerHash(uMarkerHash);
    pxData->SetBoneID(uBoneID);
    pxData->SetPosition(xPosition);
    pxMessage->UseGuaranteedDelivery();
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    return true;
    }
    return false;
}

bool Asura_ServerEntity_PhysicalObject::UnlinkFromParent()
{
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED)
        return false;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(134, 0, 0, 0);
    if (!pxMessage)
        return false;
    // The client copy knows where the animation left the object.
    Asura_ClientEntity_PhysicalObject *pxClient = Asura_ClientEntity_PhysicalObject::FindEntity(GetGuid());
    if (pxClient) {
        Asura_Animation *pxAnimation = pxClient->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation) {
            Asura_Matrix_3x3 xOrientation;
            pxAnimation->m_xOrient.ToMatrix(xOrientation);
            SetPosition(pxAnimation->m_xPosition);
            SetOrientation(xOrientation);
        }
    }
    m_uParentGuid = ASURA_GUID_UNREGISTERED;
    m_uParentMarkerHashID = 0;
    if (m_uPhysicalObjectFlags & 0x4000) {
        m_pxDynamicObject->ChangeType(m_ePhysicsTypeBeforeAttach);
        m_pxDynamicObject->SetHandleToIgnore(-1);
    } else {
        m_pxDynamicObject->SetIgnore(false);
    }
    SetAttachedWithPhysicsFlag(false);
    pxMessage->m_uFlags |= 0x80000000;
    Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    return true;
}

void Asura_ServerEntity_PhysicalObject::InitialisePosition(const Asura_Vector_3 &xInitialPosition)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->TeleportTo(xInitialPosition);
    SetPosition(xInitialPosition);
}

void Asura_ServerEntity_PhysicalObject::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                                   bool bInformClients)
{
    if (m_pxDynamicObject) {
        m_pxDynamicObject->TeleportTo(xPosition);
        m_pxDynamicObject->SetOrientation(xOrientation);
    }
    if (bInformClients) {
        Asura_Message *pxMessage =
            Asura_Network::CreateMessage(ASURA_MSGID_TELEPORT, sizeof(Asura_Message_Teleport), 0, 0);
        if (pxMessage) {
            Asura_Message_Teleport *pxData = (Asura_Message_Teleport *)pxMessage->GetData();
            if (pxData) {
                pxData->SetPosition(xPosition);
                pxData->SetOrientation(xOrientation);
                pxMessage->From = GetGuid();
                pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                pxMessage->UseGuaranteedDelivery();
                Asura_Network::Send(pxMessage, true, true);
            }
        }
    }
}

