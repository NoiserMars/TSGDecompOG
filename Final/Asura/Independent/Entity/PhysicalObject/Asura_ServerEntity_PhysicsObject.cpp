// Server physics object (server physical object, classification 7). Owns a dynamic physics object of a type set by its
// chunk; version 5 writes the type, the collision proxy and the six physics parameters. A static one sends its client
// update once, unless it has no health or an external network is active.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ServerEntity_PhysicsObject.h"
#include "Asura_PhysicalObject_Message.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_PhysicsObject>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_PhysicsObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_PhysicsObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The physics-object list has 32 buckets.
Asura_Hashed_List<Asura_ServerEntity_PhysicsObject> Asura_ServerEntity_PhysicsObject::s_xList(5);

Asura_ServerEntity_PhysicsObject::Asura_ServerEntity_PhysicsObject(bool bAllocateDynamicsBlock)
    : Asura_Entity_Server(999), Asura_ServerEntity_PhysicalObject(-1)
{
    Classification = AsuraEntityClass_PhysicsObject;
    s_xList.AddToList(this);
    m_bClientUpdated = false;
    m_uPhysicalObjectFlags |= 1;
    m_pxDynamicObject = 0;
}

Asura_ServerEntity_PhysicsObject::~Asura_ServerEntity_PhysicsObject()
{
    s_xList.RemoveFromList(this);
}

void Asura_ServerEntity_PhysicsObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    unsigned int uPhysicsObjectType;
    if (m_pxDynamicObject)
        uPhysicsObjectType = m_pxDynamicObject->GetType();
    else
        uPhysicsObjectType = IsStatic() ? ASURA_PHYSICS_OBJECT_STATIC : ASURA_PHYSICS_OBJECT_DYNAMIC;

    int iCollisionProxy = GetCollisionProxy();
    float fGravityScale = GetGravityScale();
    float fElasticity = GetElasticity();
    float fFriction = GetFriction();
    float fDrag = GetDrag();
    float fInvMass = GetInvMass(false);
    float fAngularDrag = GetAngularDrag();

    xStream << 5u;
    xStream << uPhysicsObjectType;
    xStream << iCollisionProxy;
    xStream << fGravityScale;
    xStream << fElasticity;
    xStream << fFriction;
    xStream << fDrag;
    xStream << fInvMass;
    xStream << fAngularDrag;
}

void Asura_ServerEntity_PhysicsObject::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    bool bUpdateWaypointBlocking = uVersion == 0;
    if (uVersion > 1) {
        ASURA_PHYSICS_OBJECT_TYPE ePhysicsObjectType;
        if (uVersion > 4) {
            unsigned int uPhysicsObjectType;
            xStream >> uPhysicsObjectType;
            ePhysicsObjectType = (ASURA_PHYSICS_OBJECT_TYPE)uPhysicsObjectType;
        } else {
            unsigned int uIsStatic;
            xStream >> uIsStatic;
            ePhysicsObjectType = uIsStatic ? ASURA_PHYSICS_OBJECT_STATIC : ASURA_PHYSICS_OBJECT_DYNAMIC;
        }
        SetupPhysicsObject(ePhysicsObjectType, bUpdateWaypointBlocking);
        if (uVersion > 2) {
            int iCollisionProxy;
            xStream >> iCollisionProxy;
            SetCollisionProxy((Asura_Physics_Object::COLLISION_PROXY)iCollisionProxy);
            float fGravityScale, fElasticity, fFriction, fDrag, fInvMass;
            xStream >> fGravityScale;
            xStream >> fElasticity;
            xStream >> fFriction;
            xStream >> fDrag;
            xStream >> fInvMass;
            if (fInvMass <= 0.0f)
                fInvMass = 1.0f;
            SetGravityScale(fGravityScale);
            SetElasticity(fElasticity);
            SetFriction(fFriction);
            SetDrag(fDrag);
            SetInvMass(fInvMass);
            if (uVersion > 3) {
                float fAngularDrag;
                xStream >> fAngularDrag;
                SetAngularDrag(fAngularDrag);
            }
        }
    } else {
        SetupPhysicsObject(ASURA_PHYSICS_OBJECT_STATIC, bUpdateWaypointBlocking);
    }
}

void Asura_ServerEntity_PhysicsObject::FillInChunkBuffer(char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    Asura_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);
}

int Asura_ServerEntity_PhysicsObject::GetChunkBufferSize()
{
    return 76;
}

void Asura_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    Asura_ServerEntity_PhysicsObject::ReadFromChunkStream(xStream);
}

void Asura_ServerEntity_PhysicsObject::MakeClientUpdateMessage()
{
    if (IsStatic()) {
        bool bSendUpdate = true;
        bool bForceUpdate = true;
        float fHealth = m_fHealth;
        if (fHealth != 0.0f && !Asura_Network::s_bExternalNetworkActive)
            bForceUpdate = false;
        if (!bForceUpdate && GetClientUpdated())
            bSendUpdate = false;
        if (!bSendUpdate)
            return;
    }
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Asura_MsgData_PhysicsObject_ClientUpdate),
                                                        GetClassification(), 0);
    if (!pxMsg)
        return;
    m_bClientUpdated = true;
    ((Asura_MsgData_PhysicsObject_ClientUpdate *)pxMsg->m_pData)->FillPhysics(this);
    Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
}

void Asura_ServerEntity_PhysicsObject::SetupPhysicsObject(ASURA_PHYSICS_OBJECT_TYPE ePhysicsObjectType, bool bUpdateWaypointBlocking)
{
    bool bChanging;
    if (m_pxDynamicObject) {
        bChanging = m_pxDynamicObject->GetType() != ePhysicsObjectType;
    } else {
        bChanging = true;
    }
    bool bIsStatic = ePhysicsObjectType == ASURA_PHYSICS_OBJECT_STATIC;
    if (bChanging) {
        if (m_pxDynamicObject) {
            m_pxDynamicObject->ChangeType(ePhysicsObjectType);
        } else {
            m_pxDynamicObject = Asura_Physics_Object::Create(ePhysicsObjectType);
        }
        m_pxDynamicObject->SetAssociatedEntityGuid(Guid);
        if (bIsStatic) {
            m_uPhysicalObjectFlags |= 2;
            m_bClientUpdated = false;
            SetBlockWaypointExpansionFlag(true);
        } else {
            m_uPhysicalObjectFlags &= ~2;
        }
    }
    if (bUpdateWaypointBlocking) {
        SetBlockWaypointLinksFlag(bIsStatic);
    }
}
