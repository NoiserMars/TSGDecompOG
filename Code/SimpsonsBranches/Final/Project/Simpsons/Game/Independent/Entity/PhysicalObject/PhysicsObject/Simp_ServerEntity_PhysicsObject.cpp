// Server physics object: TSG physical object moved by physics, carryable by Lisa's Hand of Buddha (drop, pick up,
// snap to a snap point). Snap search: box sweep towards the nearest snap point decides if it can get there, then it
// slides/turns into place over a time from distance and snap speed. While picked up, environment contacts are
// checked for a puddle (splash effect + sound). A dynamic object that falls asleep goes back to externally
// controlled and its blocked waypoint links get recalculated.
// Chunk record (version 5): physics object record, TSG physical object record, alpha, flags. Client update adds
// alpha + two flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_PhysicsObject.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ServerEntity_HandOfBuddha_SnapToPoint.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_Material_System.h"
#include "Simp_Material_Enums.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_OBB.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The list's constructor and destructor, as for the usable object.
template <> inline Asura_Hashed_List<Simp_ServerEntity_PhysicsObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_PhysicsObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_PhysicsObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server physics object, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_PhysicsObject> Simp_ServerEntity_PhysicsObject::s_xList(5);

float Simp_ServerEntity_PhysicsObject::s_fHoBSnapSpeed = 30.0f;

// The velocity an object is given when the hand drops it.
static Asura_Vector_3 dbg_xHOBObjectInitialDropVelocity(0.0f, 5.0f, 0.0f);

// Most-derived ctor builds the virtual bases. New object: opaque, no hand holding it, no snap point; joins the
// list. Resists damage type 8.
Simp_ServerEntity_PhysicsObject::Simp_ServerEntity_PhysicsObject(unsigned int uGuid, bool bAllocateDynamicsBlock)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1),
      Asura_ServerEntity_PhysicsObject(bAllocateDynamicsBlock), m_fAlpha(1.0f), m_uAllSimpPhysicsObjectFlags(0),
      m_uHandAttachedTo(999), m_pxNearestSnapPoint(0), m_xSnapDisplacement(0.0f, 0.0f, 0.0f), m_fHoBSnapStartTime(0.0f),
      m_fHoBSnapDistance(0.0f)
{
    s_xList.AddToList(this);
    m_uResistance |= 8;
    m_bLOSTreatsAsActor = true;
}

// Removes the object from the list.
Simp_ServerEntity_PhysicsObject::~Simp_ServerEntity_PhysicsObject()
{
    s_xList.RemoveFromList(this);
}

// Creates a dynamic physics object and sends its first client update.
Simp_ServerEntity_PhysicsObject *Simp_ServerEntity_PhysicsObject::Create()
{
    Simp_ServerEntity_PhysicsObject *pxPhysicsObject = new Simp_ServerEntity_PhysicsObject(999, true);
    pxPhysicsObject->SetupPhysicsObject(ASURA_PHYSICS_OBJECT_DYNAMIC, true);
    pxPhysicsObject->MakeClientUpdateMessage();
    return pxPhysicsObject;
}

bool Simp_ServerEntity_PhysicsObject::HandleMessage(const Asura_Message *pxMessage)
{
    bool bHandled = true;
    if (!Simp_ServerEntity_PhysicalObject::HandleMessage(pxMessage))
    {
        bHandled = false;
    }

    return bHandled;
}

void Simp_ServerEntity_PhysicsObject::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"HandOfBuddha.ObjectSnapSpeed", &s_fHoBSnapSpeed, 1.0f, 500.0f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
}

// Reached a permanent snap point: stops looking for one and collides with group 8 only.
void Simp_ServerEntity_PhysicsObject::OnHoBPermanentSnap()
{
    m_pxNearestSnapPoint = 0;
    m_bCheckingForHoBSnapPoints = false;
    m_bIsSnappedToHoBSnapPoint = true;
    SendMessagesForEvent(10013);
    if (m_pxDynamicObject)
    {
        m_pxDynamicObject->SetCollisionGroups(8);
    }
}

void Simp_ServerEntity_PhysicsObject::OnHoBTemporarySnap()
{
    m_pxNearestSnapPoint = 0;
    m_bCheckingForHoBSnapPoints = false;
    m_bIsSnappedToHoBSnapPoint = true;
    SendMessagesForEvent(10014);
    if (m_pxDynamicObject)
    {
        m_pxDynamicObject->SetCollisionGroups(8);
    }
}

void Simp_ServerEntity_PhysicsObject::OnHoBTemporaryUnsnap()
{
    m_pxNearestSnapPoint = 0;
    m_bCheckingForHoBSnapPoints = false;
    m_bIsSnappedToHoBSnapPoint = false;
    SendMessagesForEvent(10015);
    if (m_pxDynamicObject)
    {
        m_pxDynamicObject->SetCollisionGroups(1);
    }
}

// Picked up by a hand. From now on it reports environment contacts (to find puddles) and plays impact sounds.
void Simp_ServerEntity_PhysicsObject::OnHoBPickedUp(unsigned int uHandAttachedTo)
{
    m_pxNearestSnapPoint = 0;
    m_bCheckingForHoBSnapPoints = false;
    SendMessagesForEvent(10016);
    m_bHasBeenPickedUpByHandOfBuddha = true;
    m_uHandAttachedTo = uHandAttachedTo;
    SetSoundEventImpactEnabled(true);
    m_bCheckingForPuddleSplash = true;
    m_pxDynamicObject->SetReportEnvironmentCollisions(true);
}

// Dropped: it looks for snap points again and falls with the drop velocity.
void Simp_ServerEntity_PhysicsObject::OnHoBDropped()
{
    m_bCheckingForHoBSnapPoints = true;
    m_pxNearestSnapPoint = 0;
    SendMessagesForEvent(10017);
    m_uHandAttachedTo = 999;
    if (m_pxDynamicObject)
    {
        m_pxDynamicObject->SetLinVelocity(dbg_xHOBObjectInitialDropVelocity);
    }
}

#pragma dont_inline on
void Simp_ServerEntity_PhysicsObject::Update()
{
    Asura_ServerEntity_PhysicsObject::Update();
    Simp_ServerEntity_PhysicalObject::Update();

    if (m_bCanBePickedUpByHandOfBuddha)
    {
        Asura_Physics_Object *pxPhysicsObject = GetPhysicsObject();

        // Look for the nearest snap point and check that the object can move there in a straight line.
        if (m_bCheckingForHoBSnapPoints)
        {
            pxPhysicsObject->SetReportObjectCollisions(true);
            m_pxNearestSnapPoint = Simp_ServerEntity_HandOfBuddha_SnapToPoint::GetDistanceSquaredAndNearestSnapToPosition(
                *GetPosition(), m_fHoBSnapDistance, GetGuid());
            if (m_pxNearestSnapPoint)
            {
                Asura_OBB xOBB(*GetBB(), Asura_Maths::ZeroAVector3,
                               Asura_AMatrix3x3(*m_pxNearestSnapPoint->GetOrientation()));
                Asura_Physics_MovementQuery xQuery(
                    Asura_AVector3(*pxPhysicsObject->GetPosition()),
                    Asura_AVector3(*m_pxNearestSnapPoint->GetPosition() - *pxPhysicsObject->GetPosition()), xOBB,
                    Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, pxPhysicsObject->GetFlagsOfPolysToIgnore(), true,
                    false, true, true, false, true, 0xFFFFFFF0, 0xFFFFFFF0);
                xQuery.SetHandleToIgnore(GetPhysicsObjectHandle());
                Asura_Physics_MovementQuery_Results xResults(xQuery);

                if (xResults.GetEndPosition().ApproximatelyEquals(Asura_AVector3(*m_pxNearestSnapPoint->GetPosition()),
                                                                  0.000001f))
                {
                    m_fHoBSnapStartTime = Asura_Timers::GetLocalScaledTime();
                    m_xSnapDisplacement = *m_pxNearestSnapPoint->GetPosition() - *GetPosition();
                    pxPhysicsObject->ChangeType(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
                    m_fHoBSnapDistance /= s_fHoBSnapSpeed;
                    m_fHoBSnapDistance = Asura_Maths::Min(5.0f, m_fHoBSnapDistance);
                    m_xHoBSnapRotation.FromMatrix(*GetOrientation());
                    SetSoundEventImpactEnabled(false);
                }
                else
                {
                    m_pxNearestSnapPoint = 0;
                }

                m_bCheckingForHoBSnapPoints = false;
            }
        }

        // Splash when the object lands in a puddle.
        if (m_bCheckingForPuddleSplash)
        {
            const Asura_Physics_EnvironmentCollisionReport *pxReport = pxPhysicsObject->GetEnvironmentCollisionReportList();
            while (pxReport)
            {
                if (pxReport->GetPolyFlags() & 0x2000)
                {
                    pxReport = pxReport->GetNextReport();
                    continue;
                }

                Asura_Vector_3 xCentre;
                xCentre.Zero();
                Asura_AVector3 axSupport[4];
                for (int i = 0; i < 4; ++i)
                {
                    axSupport[i].Zero();
                }

                int iNumSupport = GetPhysicsObject()->GetSupportFeature(axSupport, Asura_AVector3(0.0f, -1.0f, 0.0f));
                for (int j = 0; j < 4; ++j)
                {
                    xCentre += Asura_Vector_3(axSupport[j]);
                }
                xCentre /= (float)iNumSupport;

                Asura_LOS_InputData xInput(xCentre + Asura_Vector_3(0.0f, -0.15f, 0.0f), Asura_Vector_3(0.0f, 1.0f, 0.0f),
                                           Guid, 0.5f);
                if (Simp_Material_System::GetMaterialTypeFromMaterialID(
                        Asura_LOS::TestAgainstEnvironment(&xInput)->m_sMaterialID) == SIMP_MATERIAL_TYPE_PUDDLE)
                {
                    Asura_Vector_3 xDown(0.0f, -1.0f, 0.0f);
                    PlayPFXOnClients(0x5cae98a4, 0, false, &xCentre, &xDown);    // "Gen_Boatdrop_E"
                    PlaySoundEventOnClients(0x084ca3b6, &xCentre);    // "obj_water_impact"
                    pxPhysicsObject->SetReportEnvironmentCollisions(false);
                    m_bCheckingForPuddleSplash = false;
                }

                pxReport = pxReport->GetNextReport();
            }
        }

        // Move towards the snap point, and snap once the time is up.
        bool bHasSnapped = false;
        if (pxPhysicsObject->GetType() == ASURA_PHYSICS_OBJECT_EXTERNALCONTROL && m_pxNearestSnapPoint)
        {
            if (Asura_Timers::GetLocalScaledTime() > m_fHoBSnapStartTime + m_fHoBSnapDistance)
            {
                SetPosition(*m_pxNearestSnapPoint->GetPosition());
                SetOrientation(*m_pxNearestSnapPoint->GetOrientation());
                if (m_pxNearestSnapPoint->DoObjectsSnapPermanently())
                {
                    SetCanBePickedUpByHandOfBuddha(false);
                    m_pxNearestSnapPoint->OnPermanentSnap(GetGuid());
                    OnHoBPermanentSnap();
                }
                else
                {
                    m_pxNearestSnapPoint->OnTemporarySnap(GetGuid());
                    OnHoBTemporarySnap();
                }

                m_pxNearestSnapPoint = 0;
                bHasSnapped = true;
            }
            else
            {
                float fPercent = (Asura_Timers::GetLocalScaledTime() - m_fHoBSnapStartTime) / m_fHoBSnapDistance;
                SetPosition(*m_pxNearestSnapPoint->GetPosition() - m_xSnapDisplacement * (1.0f - fPercent));
                Asura_Matrix_3x3 xMat(*GetOrientation());
                Asura_Quat xQuatTo(*m_pxNearestSnapPoint->GetOrientation());
                Asura_Quat xQuatCurRot(m_xHoBSnapRotation);
                xQuatCurRot.Slerp(xQuatCurRot, xQuatTo, fPercent);
                xQuatCurRot.ToMatrix(xMat);
                SetOrientation(xMat);
            }
        }

        // A dynamic object touched by an actor wakes up. Once asleep it goes back to external control.
        bool bNeedToRecalcLinkBlocking = false;
        if (pxPhysicsObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC)
        {
            Asura_Physics_ObjectCollisionReport *pxReport = pxPhysicsObject->GetObjectCollisionReportList();
            while (pxReport)
            {
                if (Simp_ServerEntity_Actor::FindEntity(pxReport->GetEntityGuid()))
                {
                    pxPhysicsObject->WakeUp();
                }

                pxReport = pxReport->GetNextReport();
            }

            if (pxPhysicsObject->IsAsleep())
            {
                pxPhysicsObject->SetReportObjectCollisions(false);
                pxPhysicsObject->ChangeType(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
                m_bCheckingForPuddleSplash = false;
                bNeedToRecalcLinkBlocking = true;
                SetSoundEventImpactEnabled(false);
            }
        }
        else if (bHasSnapped)
        {
            bNeedToRecalcLinkBlocking = true;
        }

        if (bNeedToRecalcLinkBlocking)
        {
            BlockLinks(false);
            Asura_ServerEntity_PhysicalObject::InitialiseWaypointLinkBlockCalculations(255);
            CalculateWaypointLinkBlocks(true);
            Asura_ServerEntity_PhysicalObject::ShutdownWaypointLinkBlockCalculations();
            BlockLinks(true);
            m_bCheckingForHoBSnapPoints = false;
        }
    }
}
#pragma dont_inline reset

void Simp_ServerEntity_PhysicsObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 5u;
    Asura_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);
    Simp_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);
    xStream << m_fAlpha;
    xStream << m_uAllSimpPhysicsObjectFlags;
}

// Reads the record. Never mid-snap after a load. If the hand can carry it: ignores the 0x2000 polygons unless
// destructible, and before version 1 it was externally controlled and blocked waypoint links.
void Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion;
    xStream >> uVersion;

    Asura_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);
    Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion > 1)
    {
        xStream >> m_fAlpha;
    }
    if (uVersion > 2)
    {
        xStream >> m_uAllSimpPhysicsObjectFlags;
    }

    m_bCheckingForHoBSnapPoints = false;
    m_bHasBeenPickedUpByHandOfBuddha = false;
    m_bIsSnappedToHoBSnapPoint = false;
    m_bCheckingForPuddleSplash = false;

    if (m_bCanBePickedUpByHandOfBuddha)
    {
        if (uVersion < 1)
        {
            SetupPhysicsObject(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL, false);
            SetBlockWaypointLinksFlag(true);
        }

        if (!Simp_ServerEntity_DestructibleObject::FindEntity(GetGuid()))
        {
            Asura_Physics_Object *pxPhysicsObject = GetPhysicsObject();
            if (pxPhysicsObject)
            {
                pxPhysicsObject->SetFlagsOfPolysToIgnore(pxPhysicsObject->GetFlagsOfPolysToIgnore() & ~0x2000);
            }
        }
    }

    if (uVersion < 4)
    {
        m_bLOSTreatsAsActor = true;
    }
    if (uVersion <= 4)
    {
        m_bActorsDontPushMe = m_bCanBePickedUpByHandOfBuddha;
    }
}

void Simp_ServerEntity_PhysicsObject::PostLoadInitialise()
{
    if (m_pxDynamicObject)
    {
        if (m_bDontCollideWithGroup1)
        {
            m_pxDynamicObject->SetCollisionGroupsToCollideWith(m_pxDynamicObject->GetCollisionGroupsToCollideWith() & ~2);
        }
        else
        {
            m_pxDynamicObject->SetCollisionGroupsToCollideWith(m_pxDynamicObject->GetCollisionGroupsToCollideWith() | 2);
        }

        m_pxDynamicObject->SetActorsDontPushMe(m_bActorsDontPushMe);
    }
}

bool Simp_ServerEntity_PhysicsObject::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_PhysicsObject::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_PhysicsObject::GetChunkBufferSize()
{
    return 0;
}

void Simp_ServerEntity_PhysicsObject::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_PhysicsObject *pxPhysicsObject = new Simp_ServerEntity_PhysicsObject(uGUID, true);
    if (pxPhysicsObject)
    {
        pxPhysicsObject->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Sends the client update. A static object stops updating its clients unless an external network is active.
void Simp_ServerEntity_PhysicsObject::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_MsgData_PhysicsObject_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg)
    {
        ((Simp_MsgData_PhysicsObject_ClientUpdate *)pxMsg->m_pData)->FillPhysics(this);
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);

        if (IsStatic() && !Asura_Network::s_bExternalNetworkActive)
        {
            SetNeverUpdateClient();
        }
    }
}

void Simp_ServerEntity_PhysicsObject::MakeDeadByMessage(const Simp_Msg_Damage *pxDamage)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxDamage);
    RequestClientUpdate();
}

// A carried object is where the hand holds it.
Asura_Vector_3 *Simp_ServerEntity_PhysicsObject::GetPosition() const
{
    Simp_ServerEntity_HandOfBuddha *pxHand = Simp_ServerEntity_HandOfBuddha::FindEntity(m_uHandAttachedTo);
    if (pxHand)
    {
        return pxHand->GetHeldObjectPosition();
    }

    if (m_pxDynamicObject)
    {
        return m_pxDynamicObject->GetPosition();
    }

    return &Asura_Maths::ZeroVector3;
}
