// Server see-saw. Per update: sums tipping torque about the pivot (own weight + every physics body resting on it),
// turns about x and z against springs and drag, clamps to the angle limits (bounces off them), places itself about
// the pivot. A body touching it without resting on it stops it turning towards that body. One sound event on
// start moving, another on stop.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_SeeSaw.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_System.h"
#include "Asura_Collision_Object.h"
#include "Asura_mempool.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Timers.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Asura_Physics_RigidBodyInstance *Asura_Physics_RigidBodyInstance::GetInstancePointer(int iHandle)
{
    return s_xInstancePool.GetPointer(iHandle);
}

// Orientation-scale message payload: how long the change takes, and whether the tilt fades out.
struct Simp_MsgData_SeeSaw_OrientScale {
    float m_fTime;          // 0x00
    bool m_bFadeOut;        // 0x04
};

template <> inline Asura_Hashed_List<Simp_ServerEntity_SeeSaw>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_SeeSaw> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_SeeSaw>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every see-saw, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_SeeSaw> Simp_ServerEntity_SeeSaw::s_xList(5);

// Starts level and active, with an externally controlled physics object that reports its collisions.
Simp_ServerEntity_SeeSaw::Simp_ServerEntity_SeeSaw(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1)
{
    m_uSeeSawFlags = 0;
    m_xPivot.x = 0.0f;
    m_xPivot.y = 0.0f;
    m_xPivot.z = 0.0f;
    m_xPivotWorld.x = 0.0f;
    m_xPivotWorld.y = 0.0f;
    m_xPivotWorld.z = 0.0f;
    m_xOrient.x = 0.0f;
    m_xOrient.y = 0.0f;
    m_xOrient.z = 0.0f;
    m_xCentreOfMass.x = 0.0f;
    m_xCentreOfMass.y = 0.0f;
    m_xCentreOfMass.z = 0.0f;
    m_fMass = 10.0f;
    // Tilt limits are 10 degrees each way.
    m_fMinX = -10.0f * 3.14159265f / 180.0f;
    m_fMaxX = 10.0f * 3.14159265f / 180.0f;
    m_fMinZ = -10.0f * 3.14159265f / 180.0f;
    m_fMaxZ = 10.0f * 3.14159265f / 180.0f;
    m_fXSpeed = 0.0f;
    m_fZSpeed = 0.0f;
    m_fXSpring = 5.0f;
    m_fZSpring = 5.0f;
    m_fXDrag = 5.0f;
    m_fZDrag = 5.0f;
    m_fXDragThreshold = 0.0f;
    m_fZDragThreshold = 0.0f;
    m_fGScale = 1.0f;
    m_fXInertia = 1.0f;
    m_fZInertia = 1.0f;
    m_fXElasticity = 0.0f;
    m_fZElasticity = 0.0f;
    m_xRelativeOrient.x = 0.0f;
    m_xRelativeOrient.y = 0.0f;
    m_xRelativeOrient.z = 0.0f;
    m_fOrientScale = 1.0f;
    m_fOrientScaleRate = 0.0f;
    m_fMovingSoundSpeed = 0.0f;
    m_uStartMovingSoundHash = 0;
    m_uStopMovingSoundHash = 0;
    m_bMoving = false;

    Classification = SIMP_ENTITYCLASS_SEESAW;

    s_xList.AddToList(this);

    m_pxDynamicObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
    m_pxDynamicObject->SetAssociatedEntityGuid(GetGuid());
    m_pxDynamicObject->SetReportObjectCollisions(true);

    m_bActive = true;
}

// Removes the see-saw from the list.
Simp_ServerEntity_SeeSaw::~Simp_ServerEntity_SeeSaw()
{
    s_xList.RemoveFromList(this);
}

// Activate/deactivate switch the see-saw on and off. The orientation-scale message fades the tilt in or out over
// the given time. Anything else goes to the physical object.
bool Simp_ServerEntity_SeeSaw::HandleMessage(const Asura_Message *pxMsg)
{
    if (!pxMsg)
        return false;

    switch (pxMsg->m_usMsgID)
    {
        case ASURA_MSG_ACTIVATE:
            if (!m_bActive)
                SetActive(true);
            return true;

        case ASURA_MSG_DEACTIVATE:
            if (m_bActive)
                SetActive(false);
            return true;

        case SIMP_MSGID_SEESAW_ORIENTSCALE:
        {
            const Simp_MsgData_SeeSaw_OrientScale *pxData = (const Simp_MsgData_SeeSaw_OrientScale *)pxMsg->m_pData;
            if (pxData)
            {
                if (pxData->m_bFadeOut)
                    m_fOrientScaleRate = -1.0f / Asura_Maths::Max(0.0001f, pxData->m_fTime);
                else
                    m_fOrientScaleRate = 1.0f / Asura_Maths::Max(0.0001f, pxData->m_fTime);
            }
            return true;
        }
    }

    return Simp_ServerEntity_PhysicalObject::HandleMessage(pxMsg);
}

void Simp_ServerEntity_SeeSaw::Update()
{
    Simp_ServerEntity_PhysicalObject::Update();

    m_pxDynamicObject->SetUseAsRestFrame(true);

    Asura_Euler_3 xNewOri = m_xRelativeOrient;

    Asura_Vector_3 xDisp = m_xCentreOfMass - m_xPivot;

    float fForce = m_fMass * Asura_Physics_System::GetGravityScalar() * m_fGScale;

    float fXTorque = fForce * AsuraPlatformSqrt(xDisp.y * xDisp.y + xDisp.z * xDisp.z) *
                     sinf(xNewOri.x + Asura_Maths::ArcTangent(xDisp.z, xDisp.y));

    float fZTorque = fForce * AsuraPlatformSqrt(xDisp.x * xDisp.x + xDisp.y * xDisp.y) *
                     sinf(-xNewOri.z + Asura_Maths::ArcTangent(xDisp.x, xDisp.y));

    Asura_Bounding_Box xBB = *GetBB();
    xBB.Grow(0.5f);
    xBB.MaxY = 100.0f;
    xBB.MinY = -100.0f;

    bool bBlockedXPos = false;
    bool bBlockedXNeg = false;
    bool bBlockedZPos = false;
    bool bBlockedZNeg = false;

    Asura_Physics_RigidBodyInstance *pxOurInstance =
        Asura_Physics_RigidBodyInstance::GetInstancePointer(m_pxDynamicObject->GetHandle());

    Asura_Physics_ObjectCollisionReport *pxCollisionReport = m_pxDynamicObject->GetObjectCollisionReportList();
    while (pxCollisionReport)
    {
        Asura_Physics_RigidBodyInstance *pxInstance =
            Asura_Physics_RigidBodyInstance::GetInstancePointer(pxCollisionReport->GetPhysicsHandle());
        if (pxInstance)
        {
            Asura_Vector_3 xPos = Asura_Vector_3(pxInstance->GetCentreOfMass()) - *GetPosition();
            xPos = GetOrientation()->ApplyTranspose(xPos);
            xDisp = xPos - m_xPivot;

            if (pxInstance->HasRestFrameFrom(pxOurInstance))
            {
                fForce = Asura_Physics_System::GetGravityScalar() * (pxInstance->GetGravityScale() / pxInstance->GetInvMass(false));

                fXTorque += fForce * AsuraPlatformSqrt(xDisp.y * xDisp.y + xDisp.z * xDisp.z) *
                            sinf(xNewOri.x + Asura_Maths::ArcTangent(xDisp.z, xDisp.y));

                fZTorque += fForce * AsuraPlatformSqrt(xDisp.x * xDisp.x + xDisp.y * xDisp.y) *
                            sinf(-xNewOri.z + Asura_Maths::ArcTangent(xDisp.x, xDisp.y));
            }
            else
            {
                if (xDisp.x > 0.0f) bBlockedXPos = true;
                if (xDisp.x < 0.0f) bBlockedXNeg = true;
                if (xDisp.z > 0.0f) bBlockedZPos = true;
                if (xDisp.z < 0.0f) bBlockedZNeg = true;
            }
        }

        pxCollisionReport = pxCollisionReport->GetNextReport();
    }

    const float &fOldXSpeedRef = m_fXSpeed;
    float fOldXSpeed = fOldXSpeedRef;
    const float &fOldZSpeedRef = m_fZSpeed;
    float fOldZSpeed = fOldZSpeedRef;

    m_fXSpeed += (-fXTorque / m_fMass / m_fXInertia / m_fXInertia) * Asura_Timers::GetGameTimeSlice();
    m_fZSpeed += (fZTorque / m_fMass / m_fZInertia / m_fZInertia) * Asura_Timers::GetGameTimeSlice();

    m_fXSpeed -= xNewOri.x * m_fXSpring * Asura_Timers::GetGameTimeSlice();
    m_fZSpeed -= xNewOri.z * m_fZSpring * Asura_Timers::GetGameTimeSlice();

    if (m_fXDragThreshold == 0.0f || Asura_Maths::Abs(m_fXSpeed) > m_fXDragThreshold)
    {
        m_fXSpeed -= m_fXDrag * (m_fXSpeed - m_fXDragThreshold * Asura_Maths::Sign(m_fXSpeed)) * Asura_Timers::GetGameTimeSlice();
    }

    if (m_fZDragThreshold == 0.0f || Asura_Maths::Abs(m_fZSpeed) > m_fZDragThreshold)
    {
        m_fZSpeed -= m_fZDrag * (m_fZSpeed - m_fZDragThreshold * Asura_Maths::Sign(m_fZSpeed)) * Asura_Timers::GetGameTimeSlice();
    }

    if ((!bBlockedXPos || m_fXSpeed <= 0.0f) && (!bBlockedXNeg || m_fXSpeed >= 0.0f))
    {
        xNewOri.x += m_fXSpeed * Asura_Timers::GetGameTimeSlice();
        if (xNewOri.x > m_fMaxX || xNewOri.x < m_fMinX)
        {
            xNewOri.x = Asura_Maths::ClampToRange(xNewOri.x, m_fMinX, m_fMaxX);
            m_fXSpeed *= -m_fXElasticity;
        }
    }
    else
    {
        m_fXSpeed = fOldXSpeed;
    }

    if ((!bBlockedZPos || m_fZSpeed <= 0.0f) && (!bBlockedZNeg || m_fZSpeed >= 0.0f))
    {
        xNewOri.z += m_fZSpeed * Asura_Timers::GetGameTimeSlice();
        if (xNewOri.z > m_fMaxZ || xNewOri.z < m_fMinZ)
        {
            xNewOri.z = Asura_Maths::ClampToRange(xNewOri.z, m_fMinZ, m_fMaxZ);
            m_fZSpeed *= -m_fZElasticity;
        }
    }
    else
    {
        m_fZSpeed = fOldZSpeed;
    }

    m_xRelativeOrient = xNewOri;
    xNewOri *= m_fOrientScale;

    if ((m_fOrientScale > 0.0f && m_fOrientScaleRate < 0.0f) || (m_fOrientScale < 1.0f && m_fOrientScaleRate > 0.0f))
    {
        m_fOrientScale = Asura_Maths::ClampToRange(m_fOrientScale + m_fOrientScaleRate * Asura_Timers::GetGameTimeSlice(), 0.0f, 1.0f);
    }

    xNewOri += m_xOrient;

    Asura_Matrix_3x3 xOri;
    xNewOri.ToMatrix(xOri);

    Asura_Vector_3 xPos = -m_xPivot;
    xPos = xPos * xOri;
    xPos += m_xPivotWorld;

    SetPosition(xPos);
    SetOrientation(xOri);

    if (!m_bMoving && (Asura_Maths::Abs(m_fXSpeed) >= m_fMovingSoundSpeed || Asura_Maths::Abs(m_fZSpeed) >= m_fMovingSoundSpeed))
    {
        if (m_uStartMovingSoundHash)
        {
            Asura_Message *pxSoundMsg = Asura_Network::CreateMessage(ASURA_MSG_PLAYSOUNDEVENT, sizeof(unsigned int), 0, 0);
            if (pxSoundMsg)
            {
                *(unsigned int *)pxSoundMsg->m_pData = m_uStartMovingSoundHash;
                Send(pxSoundMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
            }
        }
        m_bMoving = true;
    }
    else if (m_bMoving && Asura_Maths::Abs(m_fXSpeed) < m_fMovingSoundSpeed && Asura_Maths::Abs(m_fZSpeed) < m_fMovingSoundSpeed)
    {
        Asura_Message *pxSoundMsg = Asura_Network::CreateMessage(ASURA_MSG_PLAYSOUNDEVENT, sizeof(unsigned int), 0, 0);
        if (pxSoundMsg)
        {
            *(unsigned int *)pxSoundMsg->m_pData = m_uStopMovingSoundHash;
            Send(pxSoundMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
        m_bMoving = false;
    }
}

// Creates a see-saw for the GUID and fills it from the level chunk.
void Simp_ServerEntity_SeeSaw::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_SeeSaw *pxSeeSaw = new Simp_ServerEntity_SeeSaw(uGUID);
    if (pxSeeSaw)
    {
        pxSeeSaw->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Saves chunk version (5), the physical object's record, flags, geometry and physics, tilt, the physics object's
// collision proxy and the moving sounds.
void Simp_ServerEntity_SeeSaw::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 5u;

    Simp_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);

    xStream << m_uSeeSawFlags;
    xStream << m_xPivot;
    xStream << m_xPivotWorld;
    xStream << m_xOrient;
    xStream << m_xCentreOfMass;
    xStream << m_fMass;
    xStream << m_fMinX;
    xStream << m_fMaxX;
    xStream << m_fMinZ;
    xStream << m_fMaxZ;
    xStream << m_fXSpeed;
    xStream << m_fZSpeed;
    xStream << m_fXSpring;
    xStream << m_fZSpring;
    xStream << m_fXDrag;
    xStream << m_fZDrag;
    xStream << m_fXDragThreshold;
    xStream << m_fZDragThreshold;
    xStream << m_fGScale;
    xStream << m_fXInertia;
    xStream << m_fZInertia;
    xStream << m_fXElasticity;
    xStream << m_fZElasticity;
    xStream << m_xRelativeOrient;
    xStream << m_fOrientScale;
    xStream << m_fOrientScaleRate;
    xStream << (int)GetCollisionProxy();
    xStream << m_uStartMovingSoundHash;
    xStream << m_uStopMovingSoundHash;
    xStream << m_fMovingSoundSpeed;
}

// Version history: elasticities v1, tilt v2, collision proxy v3, drag thresholds v4, moving sounds v5.
void Simp_ServerEntity_SeeSaw::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;

    Asura_ServerEntity_PhysicalObject::ReadFromChunkStream(xStream);

    xStream >> m_uSeeSawFlags;
    SetActive(m_bActive);
    xStream >> m_xPivot;
    xStream >> m_xPivotWorld;
    xStream >> m_xOrient;
    xStream >> m_xCentreOfMass;
    xStream >> m_fMass;
    xStream >> m_fMinX;
    xStream >> m_fMaxX;
    xStream >> m_fMinZ;
    xStream >> m_fMaxZ;
    xStream >> m_fXSpeed;
    xStream >> m_fZSpeed;
    xStream >> m_fXSpring;
    xStream >> m_fZSpring;
    xStream >> m_fXDrag;
    xStream >> m_fZDrag;
    if (uVersion >= 4)
    {
        xStream >> m_fXDragThreshold;
        xStream >> m_fZDragThreshold;
    }
    xStream >> m_fGScale;
    xStream >> m_fXInertia;
    xStream >> m_fZInertia;
    if (uVersion >= 1)
    {
        xStream >> m_fXElasticity;
        xStream >> m_fZElasticity;
    }
    if (uVersion >= 2)
    {
        xStream >> m_xRelativeOrient;
        xStream >> m_fOrientScale;
        xStream >> m_fOrientScaleRate;
    }
    if (uVersion >= 3)
    {
        int iCollisionProxy;
        xStream >> iCollisionProxy;
        SetCollisionProxy((Asura_Physics_Object::COLLISION_PROXY)iCollisionProxy);
    }
    if (uVersion >= 5)
    {
        xStream >> m_uStartMovingSoundHash;
        xStream >> m_uStopMovingSoundHash;
        xStream >> m_fMovingSoundSpeed;
    }
}

// Fills the see-saw from its level chunk, in the same layout as ReadFromChunkStream.
void Simp_ServerEntity_SeeSaw::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);

    unsigned int uVersion;
    xStream >> uVersion;

    Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);

    xStream >> m_uSeeSawFlags;
    SetActive(m_bActive);
    xStream >> m_xPivot;
    xStream >> m_xPivotWorld;
    xStream >> m_xOrient;
    xStream >> m_xCentreOfMass;
    xStream >> m_fMass;
    xStream >> m_fMinX;
    xStream >> m_fMaxX;
    xStream >> m_fMinZ;
    xStream >> m_fMaxZ;
    xStream >> m_fXSpeed;
    xStream >> m_fZSpeed;
    xStream >> m_fXSpring;
    xStream >> m_fZSpring;
    xStream >> m_fXDrag;
    xStream >> m_fZDrag;
    if (uVersion >= 4)
    {
        xStream >> m_fXDragThreshold;
        xStream >> m_fZDragThreshold;
    }
    xStream >> m_fGScale;
    xStream >> m_fXInertia;
    xStream >> m_fZInertia;
    if (uVersion >= 1)
    {
        xStream >> m_fXElasticity;
        xStream >> m_fZElasticity;
    }
    if (uVersion >= 2)
    {
        xStream >> m_xRelativeOrient;
        xStream >> m_fOrientScale;
        xStream >> m_fOrientScaleRate;
    }
    if (uVersion >= 3)
    {
        int iCollisionProxy;
        xStream >> iCollisionProxy;
        SetCollisionProxy((Asura_Physics_Object::COLLISION_PROXY)iCollisionProxy);
    }
    if (uVersion >= 5)
    {
        xStream >> m_uStartMovingSoundHash;
        xStream >> m_uStopMovingSoundHash;
        xStream >> m_fMovingSoundSpeed;
    }
}

// See-saw chunks are only read by the server.
bool Simp_ServerEntity_SeeSaw::IsChunkBufferServerOnly() const
{
    return true;
}

// Active: visible, updates and sends client updates, and its physics object stops being ignored (unless the object
// has no collisions). Inactive: hidden, stops updating, and its physics object is ignored.
void Simp_ServerEntity_SeeSaw::SetActive(const bool bActive)
{
    m_bActive = bActive;
    if (m_bActive)
    {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() & ~0x40);
        SetAlwaysUpdateClient(true);
        SetNeverUpdates(false);
        MakeClientUpdateMessage();
        if (!(GetPhysicalObjectFlags() & 4) && m_pxDynamicObject && m_pxDynamicObject->IsIgnore())
            m_pxDynamicObject->SetIgnore(false);
    }
    else
    {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() | 0x40);
        MakeClientUpdateMessage();
        SetNeverUpdateClient();
        SetNeverUpdates(true);
        if (m_pxDynamicObject && m_pxDynamicObject->IsIgnore())
            m_pxDynamicObject->SetIgnore(true);
    }
}
