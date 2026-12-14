// Server half of Lisa's Hand of Buddha. Snap points, the hand it moves over the level, and picking objects up,
// carrying them and letting them go where they can rest.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_HandOfBuddha_SnapToPoint.h"
#include "Asura_ServerEntity_ActivatableWithPosition.h"
#include "Simp_ServerEntity_HandOfBuddha_Hand.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Asura_Network.h"
#include "Simp_HandOfBuddha_Message.h"
#include "Simp_ServerEntity_PhysicsObject.h"
#include "Asura_Timers.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Asura_Physics_Object.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Animation_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_OrientedVolume.h"
#include "Asura_Classified_List.h"
#include "Simp_ServerEntity_Actor.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_Bounding_Box.h"
#include "Asura_OBB.h"
#include "Asura_HashedList.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Physics_Zone.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Maths.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ServerEntity_HandOfBuddha>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_HandOfBuddha> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_HandOfBuddha>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Classified_List<Simp_ServerEntity_HandOfBuddha_SnapToPoint>
    Simp_ServerEntity_HandOfBuddha_SnapToPoint::s_xBuddhaSnapToList;
Asura_Hashed_List<Simp_ServerEntity_HandOfBuddha> Simp_ServerEntity_HandOfBuddha::s_xList;

// A new snap point is enabled and active, snap distance 1, no objects or volumes. Reads its chunk, joins the snap
// list and never updates.
Simp_ServerEntity_HandOfBuddha_SnapToPoint::Simp_ServerEntity_HandOfBuddha_SnapToPoint(unsigned int uGuid,
                                                                                       const char *&pcChunkBuffer)
    : Asura_Entity_Server(uGuid), m_pxAssignedSnapObjectList(0), m_iGuidCount(0), m_fSnapDistance(1.0f), m_iNumVolumes(0),
      m_pxVolumes(0), m_uSnappedToGuid(ASURA_GUID_UNREGISTERED)
{
    Classification = SIMP_ENTITYCLASS_HANDOFBUDDHA_SNAPTOPOINT;
    m_uSnapToFlags = 0;
    m_bEnabled = true;
    m_bActive = true;
    m_bIsSnappingPermanent = false;
    InitialiseFromChunkBuffer(pcChunkBuffer);
    s_xBuddhaSnapToList.AddToList(this);
    SetNeverUpdates(true);
    SetNeverUpdateClient();
}

Simp_ServerEntity_HandOfBuddha_SnapToPoint::~Simp_ServerEntity_HandOfBuddha_SnapToPoint()
{
    s_xBuddhaSnapToList.RemoveFromList(this);
    free(m_pxAssignedSnapObjectList);
    delete[] m_pxVolumes;
}

void Simp_ServerEntity_HandOfBuddha_SnapToPoint::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    new Simp_ServerEntity_HandOfBuddha_SnapToPoint(uGuid, pcChunkBuffer);
}

// Activation switches the point on and off.
bool Simp_ServerEntity_HandOfBuddha_SnapToPoint::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_ACTIVATE:
            m_bActive = true;
            return true;
        case ASURA_MSG_DEACTIVATE:
            m_bActive = false;
            return true;
        }
    }
    return false;
}

bool Simp_ServerEntity_HandOfBuddha_SnapToPoint::DoObjectsSnapPermanently()
{
    return m_bIsSnappingPermanent;
}

void Simp_ServerEntity_HandOfBuddha_SnapToPoint::OnPermanentSnap(unsigned int uGuid)
{
    m_uSnappedToGuid = uGuid;
    m_bEnabled = false;
    SendMessagesForEvent(10013);
}

void Simp_ServerEntity_HandOfBuddha_SnapToPoint::OnTemporarySnap(unsigned int uGuid)
{
    m_uSnappedToGuid = uGuid;
    m_bEnabled = false;
    SendMessagesForEvent(10014);
}

// Re-enables the snap point the object with the given guid was snapped to (one at most). False if there isn't one.
bool Simp_ServerEntity_HandOfBuddha_SnapToPoint::OnUnsnap(unsigned int uUnsnappedGuid)
{
    Asura_Classified_List_It<Simp_ServerEntity_HandOfBuddha_SnapToPoint> xIt(&s_xBuddhaSnapToList);
    while (!xIt.Done()) {
        Simp_ServerEntity_HandOfBuddha_SnapToPoint *pxPoint = xIt.GetCurrent();
        xIt.Next();
        if (pxPoint && pxPoint->m_uSnappedToGuid == uUnsnappedGuid) {
            pxPoint->m_bEnabled = true;
            pxPoint->SendMessagesForEvent(10015);
            pxPoint->m_uSnappedToGuid = ASURA_GUID_UNREGISTERED;
            return true;
        }
    }
    return false;
}

void Simp_ServerEntity_HandOfBuddha_SnapToPoint::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    int iVersion;
    xStream >> iVersion;
    xStream >> m_xPosition;
    xStream >> m_xOrientation;
    if (iVersion > 0) {
        xStream >> m_iGuidCount;
        m_pxAssignedSnapObjectList = static_cast<unsigned int *>(malloc(m_iGuidCount * sizeof(unsigned int)));
        for (int i = 0; i < m_iGuidCount; i++)
            xStream >> m_pxAssignedSnapObjectList[i];
    }
    if (iVersion > 1)
        xStream >> m_fSnapDistance;
    if (iVersion > 2)
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
    if (iVersion > 3) {
        xStream >> m_uSnapToFlags;
        if (iVersion < 6)
            m_bActive = true;
    }
    if (iVersion > 4) {
        xStream >> m_iNumVolumes;
        if (m_iNumVolumes > 0) {
            m_pxVolumes = new Asura_OrientedVolume[m_iNumVolumes];
            for (int i = 0; i < m_iNumVolumes; i++) {
                xStream >> m_pxVolumes[i].m_xBox;
                xStream >> m_pxVolumes[i].m_xOrient;
            }
        }
    }
    if (iVersion > 6)
        xStream >> m_uSnappedToGuid;
}

void Simp_ServerEntity_HandOfBuddha_SnapToPoint::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 7;
    xStream << m_xPosition;
    xStream << m_xOrientation;
    xStream << m_iGuidCount;
    for (int i = 0; i < m_iGuidCount; i++)
        xStream << m_pxAssignedSnapObjectList[i];
    xStream << m_fSnapDistance;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_uSnapToFlags;
    int iNumOfVolumesToWriteOut = m_bUseAdvancedVolumes ? m_iNumVolumes : 0;
    xStream << iNumOfVolumesToWriteOut;
    for (int i = 0; i < iNumOfVolumesToWriteOut; i++) {
        xStream << m_pxVolumes[i].m_xBox;
        xStream << m_pxVolumes[i].m_xOrient;
    }
    xStream << m_uSnappedToGuid;
}

// Nearest enabled, active snap point the object can use (any point with no assigned objects, or one it's assigned
// to) whose volumes contain the position or whose snap distance reaches it. -1 in fDistanceSquared means no limit.
Simp_ServerEntity_HandOfBuddha_SnapToPoint *Simp_ServerEntity_HandOfBuddha_SnapToPoint::
    GetDistanceSquaredAndNearestSnapToPosition(const Asura_Vector_3 &xPos, float &fSmallestDistance, unsigned int uGuidToSnapTo)
{
    Asura_Classified_List_It<Simp_ServerEntity_HandOfBuddha_SnapToPoint> xSnapToListIt(&s_xBuddhaSnapToList);
    fSmallestDistance = -1.0f;
    Simp_ServerEntity_HandOfBuddha_SnapToPoint *pxSnapTo = 0;
    while (!xSnapToListIt.Done()) {
        Simp_ServerEntity_HandOfBuddha_SnapToPoint *pxPoint = xSnapToListIt.GetCurrent();
        xSnapToListIt.Next();
        if (pxPoint && pxPoint->m_bEnabled && pxPoint->m_bActive && pxPoint->CanSnapObject(uGuidToSnapTo)) {
            float fMagSquared = (pxPoint->m_xPosition - xPos).MagnitudeSquared();
            if (pxPoint->m_bUseAdvancedVolumes) {
                for (int i = 0; i < pxPoint->m_iNumVolumes; i++) {
                    if (pxPoint->m_pxVolumes[i].Contains(xPos)) {
                        if (fMagSquared < fSmallestDistance || -1.0f == fSmallestDistance) {
                            fSmallestDistance = fMagSquared;
                            pxSnapTo = pxPoint;
                        }
                    }
                }
            } else {
                float fSnapDistance = pxPoint->m_fSnapDistance;
                if (fMagSquared - fSnapDistance * fSnapDistance <= 0.0f) {
                    if (fMagSquared < fSmallestDistance || -1.0f == fSmallestDistance) {
                        fSmallestDistance = fMagSquared;
                        pxSnapTo = pxPoint;
                    }
                }
            }
        }
    }
    return pxSnapTo;
}

// Makes the shared hand a weightless actor with the hand skin. Ignores dynamic and external-control objects, keeps
// upright, sits in collision group 8, collides with groups 0..2 and 4, and reports what it runs into in the level.
void Simp_ServerEntity_HandOfBuddha_Hand::InitialiseHandPhysics()
{
    s_pxTheHand->SetupPhysicsObject(ASURA_PHYSICS_OBJECT_ACTOR, true);
    if (s_pxTheHand->GetPhysicsObject())
        s_pxTheHand->GetPhysicsObject()->SetGravityScale(0.0f);
    s_pxTheHand->SetSkinAndAnimID(0x4F2E3687, 0);    // "lisa_HOB"
    Asura_Physics_Object *pxPhysicsObject = s_pxTheHand->GetPhysicsObject();
    if (pxPhysicsObject) {
        pxPhysicsObject->SetIgnoreDynamicObjects(true);
        pxPhysicsObject->SetIgnoreExternalControlObjects(true);
        pxPhysicsObject->SetAxisConstraint(Asura_Physics_Object::AXIS_CONSTRAINT_Y_AXIS);
        pxPhysicsObject->SetCollisionGroups(8);
        pxPhysicsObject->SetCollisionGroupsToCollideWith(23);
        pxPhysicsObject->SetReportEnvironmentCollisions(true);
        pxPhysicsObject->SetActorIsSuperSlidy(false);
    }
}

Simp_ServerEntity_HandOfBuddha_Hand *Simp_ServerEntity_HandOfBuddha_Hand::s_pxTheHand;

// The hand ignores message 0x804F. Everything else goes to the physics object.
bool Simp_ServerEntity_HandOfBuddha_Hand::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == SIMP_MSGID_DAMAGE)
        return true;
    return Simp_ServerEntity_PhysicsObject::HandleMessage(pxMessage);
}

void Simp_ServerEntity_HandOfBuddha_Hand::Update()
{
    Simp_ServerEntity_PhysicsObject::Update();
}

Simp_ServerEntity_HandOfBuddha_Hand::Simp_ServerEntity_HandOfBuddha_Hand(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true)
{
    SetPhysicalObjectFlags(GetPhysicalObjectFlags() | 0x1000);
}

Simp_ServerEntity_HandOfBuddha_Hand::~Simp_ServerEntity_HandOfBuddha_Hand()
{
    s_pxTheHand = 0;
}

bool Simp_ServerEntity_HandOfBuddha::s_bAnyHoBActive;
unsigned int Simp_ServerEntity_HandOfBuddha::s_uPlayerLastUsedAPortGuid;

// New Hand of Buddha: no hand, hover height and movement scale of 10, nothing held. Joins the list and reads its
// chunk (v1: hover height, v2: a fixed-camera byte, v3: save flags, v4: movement scale).
Simp_ServerEntity_HandOfBuddha::Simp_ServerEntity_HandOfBuddha(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ServerEntity_ActivatableWithPosition(uGuid, pcChunkBuffer)
{
    unsigned char ucFixedCameraRotation;
    m_pxTheHand = 0;
    m_fMarkerYOffset = 0.0f;
    m_fHandHoverHeight = 10.0f;
    m_fHandYPosition = 0.0f;
    m_fHandMovementScale = 10.0f;
    m_fStartTime = 0.0f;
    m_fBoundaryEffectTimer = 0.0f;
    m_uLisaGuid = 0;
    m_uHoldingObjectGuid = ASURA_GUID_UNREGISTERED;
    m_uObjectToPickUpGuid = ASURA_GUID_UNREGISTERED;
    m_pxObjectHolding = 0;
    m_uCurrentAnimHash = 0;
    m_uLastClientAnimPlayed = 0;
    m_xHandVelocity.x = 0.0f;
    m_xHandVelocity.y = 0.0f;
    m_xHandVelocity.z = 0.0f;
    m_uSaveFlags = 0;
    Classification = SIMP_ENTITYCLASS_HANDOFBUDDHA;
    m_uBuddhaFlags = 0;
    m_bObjectDropEnabled = true;
    m_bObjectPickupEnabled = true;
    s_xList.AddToList(this);
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion > 0) {
        m_fHandHoverHeight = *(const float *)pcChunkBuffer;
        pcChunkBuffer += sizeof(float);
    }
    if (iVersion == 2) {
        ucFixedCameraRotation = *(const unsigned char *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned char);
        m_bFixedCameraRotation = ucFixedCameraRotation;
    } else if (iVersion > 2) {
        m_uSaveFlags = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
    }
    if (iVersion > 3) {
        m_fHandMovementScale = *(const float *)pcChunkBuffer;
        pcChunkBuffer += sizeof(float);
    }
}

Simp_ServerEntity_HandOfBuddha::~Simp_ServerEntity_HandOfBuddha()
{
    s_bAnyHoBActive = false;
    s_xList.RemoveFromList(this);
}

// Creates the one shared hand the first time (weightless actor, ignores dynamic and external-control objects, keeps
// upright, collides with groups 0..2 and 4), takes it, and places it the hover height below the ceiling over the
// Hand of Buddha (at the Hand of Buddha itself if there's none within 50).
void Simp_ServerEntity_HandOfBuddha::Start()
{
    if (!Simp_ServerEntity_HandOfBuddha_Hand::s_pxTheHand) {
        Simp_ServerEntity_HandOfBuddha_Hand::s_pxTheHand = new Simp_ServerEntity_HandOfBuddha_Hand(999);
        if (Simp_ServerEntity_HandOfBuddha_Hand::s_pxTheHand)
            Simp_ServerEntity_HandOfBuddha_Hand::InitialiseHandPhysics();
    }
    m_pxTheHand = Simp_ServerEntity_HandOfBuddha_Hand::s_pxTheHand;
    if (m_pxTheHand) {
        Asura_Physics_Object *pxPhysicsObject = m_pxTheHand->GetPhysicsObject();
        if (pxPhysicsObject) {
            unsigned short usFlagsToIgnore = pxPhysicsObject->GetFlagsOfPolysToIgnore();
            pxPhysicsObject->SetFlagsOfPolysToIgnore(usFlagsToIgnore & ~0x2000);
        }
    }
    Asura_Vector_3 xMarkerPosition;
    xMarkerPosition.Zero();
    Asura_Hierarchy_Skin *pxSkin = Asura_Animation_System::s_xHandler.GetSkinByHash(0x4F2E3687);    // "lisa_HOB"
    if (pxSkin)
        pxSkin->GetMarkerPositionInRestPose(97723, &xMarkerPosition, 0);
    m_fMarkerYOffset = xMarkerPosition.y;
    Asura_LOS_InputData xLOSInput;
    Asura_Vector_3 xUp(0.0f, 1.0f, 0.0f);
    xLOSInput.Initialise(m_xPosition, xUp, 999, 50.0f);
    const Asura_LOS_OutputData *xLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
    if (xLOSOutput->m_bHitEnvironment) {
        Asura_Vector_3 xHandPosition(m_xPosition.x,
                                     m_xPosition.y + xLOSOutput->m_fDistanceToIntersection - m_fHandHoverHeight -
                                         m_fMarkerYOffset,
                                     m_xPosition.z);
        m_pxTheHand->TeleportTo(xHandPosition, *m_pxTheHand->GetOrientation(), true);
    } else {
        m_pxTheHand->TeleportTo(m_xPosition, *m_pxTheHand->GetOrientation(), true);
    }
}

unsigned int Simp_ServerEntity_HandOfBuddha::GetDisplayHandGuid() const
{
    if (m_pxTheHand)
        return m_pxTheHand->GetGuid();
    return 999;
}

// Turns the hand to face the given heading (half a turn from the Hand of Buddha's own).
void Simp_ServerEntity_HandOfBuddha::SetYRotation(float fYRotation)
{
    Asura_Euler_3 xEuler(0.0f, 3.1415927f + fYRotation, 0.0f);
    Asura_Matrix_3x3 xMatrix;
    xEuler.ToMatrix(xMatrix);
    if (m_pxTheHand)
        m_pxTheHand->SetOrientation(xMatrix);
}

inline Asura_Hashed_List<Simp_ServerEntity_Actor> *Simp_ServerEntity_Actor::GetList()
{
    return &s_xList;
}

// Picks the object the hand would pick up: the nearest pick-up-able physics object under the hand that can rise
// one unit freely and has no active actor standing on it. Its accessors are called out of line.
#pragma dont_inline on
void Simp_ServerEntity_HandOfBuddha::SetObjectPickupGuid()
{
    m_uObjectToPickUpGuid = ASURA_GUID_UNREGISTERED;
    if (m_pxTheHand && !m_pxObjectHolding) {
        if (m_uCurrentAnimHash == 0x7C4D1019)    // "lisa_hog_active"
            m_uCurrentAnimHash = 0x1795F9A7;    // "lisa_hog_idle"
        unsigned int uNearestGuid = ASURA_GUID_UNREGISTERED;
        float fNearestDistanceSquared = -1.0f;
        Asura_Vector_3 xHandPosition(*m_pxTheHand->GetPosition());
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicsObject> xIt(Simp_ServerEntity_PhysicsObject::GetList());
             !xIt.Done(); xIt.Next()) {
            const Simp_ServerEntity_PhysicsObject *pxObject = xIt.GetCurrent();
            if (pxObject && pxObject->CanBePickedUpByHandOfBuddha() && !(pxObject->GetPhysicalObjectFlags() & 0x40)) {
                Asura_Bounding_Box xBox(*pxObject->GetBB());
                xBox.FromOBB(*pxObject->GetBB(), *pxObject->GetOrientation(), false);
                xBox.Displace(*pxObject->GetPosition());
                xHandPosition.y = xBox.GetMax().GetY();
                if (!(xBox.GetSqdMinDistFromPoint(xHandPosition) > 5.0f)) {
                    Asura_OBB xOBB(*pxObject->GetBB(), Asura_AVector3(pxObject->GetBB()->CalculateCentre()),
                                   Asura_AMatrix3x3(*pxObject->GetOrientation()));
                    Asura_AVector3 xStart(*pxObject->GetPosition());
                    Asura_AVector3 xMove(0.0f, -1.0f, 0.0f);
                    bool bNotPickedUp = !pxObject->HasBeenPickedUpByHandOfBuddha();
                    Asura_Physics_MovementQuery xQuery(xStart, xMove, xOBB,
                                                       Asura_Physics_MovementQuery::ASURA_PMQCP_OBB,
                                                       pxObject->GetPhysicsObject()->GetFlagsOfPolysToIgnore(), true,
                                                       bNotPickedUp, bNotPickedUp, false, false, bNotPickedUp,
                                                       (unsigned int)-1, (unsigned int)-1);
                    xQuery.SetHandleToIgnore(pxObject->GetPhysicsObject()->GetHandle());
                    Asura_Physics_MovementQuery_Results xResults(xQuery);
                    if (xResults.GetEndPosition().ApproximatelyEquals(xStart + xMove, 0.1f)) {
                        bool bClear = true;
                        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xActorIt(Simp_ServerEntity_Actor::GetList());
                             !xActorIt.Done(); xActorIt.Next()) {
                            const Simp_ServerEntity_Actor *pxActor = xActorIt.GetCurrent();
                            if (pxActor && pxActor->IsActive()) {
                                Asura_Bounding_Box xActorBox(*pxActor->GetBB());
                                xActorBox.FromOBB(*pxActor->GetBB(), *pxActor->GetOrientation(), false);
                                xActorBox.Displace(*pxActor->GetPosition());
                                if (xBox.GetSqdMinDistFromBB(xActorBox) < 0.1f &&
                                    xActorBox.GetMax().GetY() < xBox.GetMax().GetY() - 0.1f &&
                                    ((xActorBox.GetMin().GetX() <= xBox.GetMax().GetX() &&
                                      xActorBox.GetMin().GetX() >= xBox.GetMin().GetX()) ||
                                     (xActorBox.GetMax().GetX() <= xBox.GetMax().GetX() &&
                                      xActorBox.GetMax().GetX() >= xBox.GetMin().GetX())) &&
                                    ((xActorBox.GetMin().GetZ() <= xBox.GetMax().GetZ() &&
                                      xActorBox.GetMin().GetZ() >= xBox.GetMin().GetZ()) ||
                                     (xActorBox.GetMax().GetZ() <= xBox.GetMax().GetZ() &&
                                      xActorBox.GetMax().GetZ() >= xBox.GetMin().GetZ()))) {
                                    Asura_Vector_3 xBoxTop(xBox.CalculateCentre().x, xBox.GetMax().y,
                                                           xBox.CalculateCentre().z);
                                    Asura_Vector_3 xActorTop(xActorBox.CalculateCentre().x, xActorBox.GetMax().y,
                                                             xActorBox.CalculateCentre().z);
                                    Asura_Vector_3 xToTop = xBoxTop - xActorTop;
                                    Asura_Vector_3 xToCentre =
                                        Asura_Vector_3(xBoxTop.x, xBox.CalculateCentre().y, xBoxTop.z) - xActorTop;
                                    if (xToTop.MagnitudeSquared() > xToCentre.MagnitudeSquared())
                                        bClear = false;
                                }
                            }
                        }
                        if (bClear) {
                            float fDistanceSquared = xBox.GetSqdMinDistFromPoint(*m_pxTheHand->GetPosition());
                            if (fDistanceSquared < fNearestDistanceSquared || fNearestDistanceSquared < 0.0f) {
                                fNearestDistanceSquared = fDistanceSquared;
                                uNearestGuid = pxObject->GetGuid();
                            }
                        }
                    }
                }
            }
        }
        if (fNearestDistanceSquared >= 0.0f) {
            m_uObjectToPickUpGuid = uNearestGuid;
            m_uCurrentAnimHash = 0x7C4D1019;    // "lisa_hog_active"
        }
    }
}
#pragma dont_inline reset

// Plain matrix's columns as the aligned matrix's columns.
inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

unsigned int Simp_ServerEntity_HandOfBuddha::GetObjectPickupGuid()
{
    return m_uObjectToPickUpGuid;
}

// Lets go of the held object. It goes back to being a normal dynamic object (a destructible one explodes on its next
// collision), wakes, and gets told it was dropped.
void Simp_ServerEntity_HandOfBuddha::DropObject()
{
    m_pxObjectHolding = Simp_ServerEntity_PhysicsObject::FindEntity(m_uHoldingObjectGuid);
    if (m_pxObjectHolding) {
        Asura_Physics_Object *pxPhysicsObject = m_pxObjectHolding->GetPhysicsObject();
        if (pxPhysicsObject) {
            pxPhysicsObject->ChangeType(ASURA_PHYSICS_OBJECT_DYNAMIC);
            pxPhysicsObject->SetIgnoreDynamicObjects(false);
            pxPhysicsObject->SetIgnoreExternalControlObjects(false);
            Simp_ServerEntity_DestructibleObject *pxDestructible =
                Simp_ServerEntity_DestructibleObject::FindEntity(m_pxObjectHolding->GetGuid());
            if (pxDestructible)
                pxDestructible->m_bExplodeOnNextCollision = true;
        }
        m_pxObjectHolding->WakePhysicsObject();
        m_pxObjectHolding->OnHoBDropped();
        m_pxObjectHolding = 0;
        m_uHoldingObjectGuid = ASURA_GUID_UNREGISTERED;
        m_uCurrentAnimHash = 0x1793E8C2;    // "lisa_hog_drop"
        m_bDropObject = true;
    }
}

// Picks up the chosen object. If it was carried before, objects touching it get woken (an externally controlled
// one that isn't snapped turns dynamic again).
// Then the object: externally controlled, ignores dynamic and external objects, leaves its snap point, keeps only
// its heading (unless object rotation is off), wakes, is told it was picked up, stops. Hand plays its pick-up anim.
void Simp_ServerEntity_HandOfBuddha::PickupObject()
{
    m_pxObjectHolding = Simp_ServerEntity_PhysicsObject::FindEntity(m_uHoldingObjectGuid);
    if (!m_pxObjectHolding || !m_pxObjectHolding->CanBePickedUpByHandOfBuddha()) {
        m_bPickupObject = false;
    } else {
        Asura_Physics_Object *pxPhysicsObject = m_pxObjectHolding->GetPhysicsObject();
        if (pxPhysicsObject) {
            if (m_pxObjectHolding->HasBeenPickedUpByHandOfBuddha()) {
                for (Asura_Hashed_List_It<Simp_ServerEntity_PhysicsObject> xIt(&Simp_ServerEntity_PhysicsObject::s_xList);
                     !xIt.Done(); xIt.Next()) {
                    Simp_ServerEntity_PhysicsObject *pxObject = xIt.GetCurrent();
                    if (pxObject && pxObject->CanBePickedUpByHandOfBuddha() &&
                        pxObject->GetGuid() != m_pxObjectHolding->GetGuid()) {
                        Asura_Bounding_Box xBox(*m_pxObjectHolding->GetBB());
                        Asura_Bounding_Box xTestBox(*pxObject->GetBB());
                        xBox.FromOBB(*m_pxObjectHolding->GetBB(), *m_pxObjectHolding->GetOrientation(), false);
                        xBox.Displace(*m_pxObjectHolding->GetPosition());
                        xTestBox.FromOBB(*pxObject->GetBB(), *pxObject->GetOrientation(), false);
                        xTestBox.Displace(*pxObject->GetPosition());
                        if (xBox.GetSqdMinDistFromBB(xTestBox) < 1.0f) {
                            if (pxObject->GetPhysicsObject()->GetType() == ASURA_PHYSICS_OBJECT_EXTERNALCONTROL &&
                                !pxObject->m_bIsSnappedToHoBSnapPoint) {
                                pxObject->GetPhysicsObject()->ChangeType(ASURA_PHYSICS_OBJECT_DYNAMIC);
                                Asura_Physics_Object *pxTestPhysics = pxObject->GetPhysicsObject();
                                pxTestPhysics->SetIgnoreDynamicObjects(false);
                                pxTestPhysics->SetIgnoreExternalControlObjects(false);
                            }
                            pxObject->WakePhysicsObject();
                        }
                    }
                }
            }
            if (pxPhysicsObject->GetType() != ASURA_PHYSICS_OBJECT_EXTERNALCONTROL)
                pxPhysicsObject->ChangeType(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
            pxPhysicsObject->SetIgnoreDynamicObjects(true);
            pxPhysicsObject->SetIgnoreExternalControlObjects(true);
            if (Simp_ServerEntity_HandOfBuddha_SnapToPoint::OnUnsnap(m_pxObjectHolding->GetGuid()))
                m_pxObjectHolding->OnHoBTemporaryUnsnap();
            Asura_Matrix_3x3 xObjectOrientation(*m_pxObjectHolding->GetOrientation());
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(xObjectOrientation);
            xEuler.x = 0.0f;
            xEuler.z = 0.0f;
            xEuler.ToMatrix(xObjectOrientation);
            if (!m_bNoObjectRotation)
                m_pxObjectHolding->SetOrientation(xObjectOrientation);
            m_pxObjectHolding->WakePhysicsObject();
            m_pxObjectHolding->OnHoBPickedUp(GetGuid());
            pxPhysicsObject->ZeroMomentum();
            m_pxObjectHolding->UpdateWaypointLinkBlocks(true);
            m_uCurrentAnimHash = 0x96329B8F;    // "lisa_hog_pickup"
            m_bPickupObject = true;
        }
    }
}

// After the start time: a pending start runs, the pick-up candidate is chosen, and a held object resting on
// something (can't sink one unit freely) is dropped. Hand anim follows the client's last one. Held object follows
// the hand (turning with it unless object rotation is off). Hand keeps its hover height over the ground; a move
// into the level boundary plays the boundary-collision effect (at most twice a second).
void Simp_ServerEntity_HandOfBuddha::Update()
{
    if (m_fStartTime < Asura_Timers::GetLocalScaledTime()) {
        if (m_bStartPending) {
            m_bStartPending = false;
            Start();
        }
    } else {
        return;
    }
    SetObjectPickupGuid();
    if (m_uHoldingObjectGuid != ASURA_GUID_UNREGISTERED && m_pxObjectHolding) {
        m_pxObjectHolding = Simp_ServerEntity_PhysicsObject::FindEntity(m_uHoldingObjectGuid);
        Asura_OBB xOBB(*m_pxObjectHolding->GetBB(), Asura_Maths::ZeroAVector3,
                       Asura_AMatrix3x3(*m_pxObjectHolding->GetOrientation()));
        Asura_AVector3 xStart(*m_pxObjectHolding->GetPosition());
        Asura_AVector3 xDown(0.0f, -1.0f, 0.0f);
        Asura_Physics_MovementQuery xQuery(xStart, xDown, xOBB,
                                           Asura_Physics_MovementQuery::ASURA_PMQCP_OBB,
                                           m_pxObjectHolding->GetPhysicsObject()->GetFlagsOfPolysToIgnore(), true,
                                           false, false, true, false, false, 23, 23);
        xQuery.SetHandleToIgnore(m_pxObjectHolding->GetPhysicsObject()->GetHandle());
        Asura_Physics_MovementQuery_Results xResults(xQuery);
        if (!xResults.GetEndPosition().ApproximatelyEquals(xStart + xDown, 1e-06f)) {
            CheckIfObjectCanBeDropped();
            if (m_bDropObject)
                m_pxObjectHolding = 0;
        }
    }
    if ((!m_pxObjectHolding || !m_pxTheHand) && m_uLastClientAnimPlayed == 0x1793E8C2)    // "lisa_hog_drop"
        m_uCurrentAnimHash = 0x1795F9A7;    // "lisa_hog_idle"
    else if (m_pxObjectHolding && m_pxTheHand && m_uLastClientAnimPlayed == 0x96329B8F)    // "lisa_hog_pickup"
        m_uCurrentAnimHash = 0x1795AE92;    // "lisa_hog_hold"
    if (m_pxTheHand) {
        if (m_pxObjectHolding) {
            Asura_Vector_3 xHeldPosition(*m_pxTheHand->GetPosition());
            if (m_pxObjectHolding->GetBB()) {
                Asura_Vector_3 xCentre = m_pxObjectHolding->GetBB()->CalculateCentre();
                xHeldPosition -= xCentre * *m_pxObjectHolding->GetOrientation();
            }
            m_pxObjectHolding->SetPosition(xHeldPosition);
            if (!m_bNoObjectRotation) {
                Asura_Matrix_3x3 xMatrix(*m_pxTheHand->GetOrientation());
                m_pxObjectHolding->SetOrientation(xMatrix);
            }
        }
        if (!m_bNoHoverHeight) {
            Asura_Vector_3 xUp(0.0f, 1.0f, 0.0f);
            Asura_LOS_InputData xLOSInput;
            xLOSInput.Initialise(*m_pxTheHand->GetPosition(), xUp, 999, 50.0f, true, 0);
            const Asura_LOS_OutputData *xLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
            if (xLOSOutput->m_bHitEnvironment)
                m_xHandVelocity.y = (xLOSOutput->m_fDistanceToIntersection - m_fHandHoverHeight) - m_fMarkerYOffset;
            else
                m_xHandVelocity.y = 0.0f;
        }
        m_pxTheHand->SetLinVelocity(m_xHandVelocity);
        if (m_fBoundaryEffectTimer <= 0.0f) {
            if (m_pxTheHand->GetPhysicsObject()) {
                const Asura_Physics_EnvironmentCollisionReport *pxReport =
                    m_pxTheHand->GetPhysicsObject()->GetEnvironmentCollisionReportList();
                Asura_AVector3 xHandPosition(*m_pxTheHand->GetPosition());
                const Asura_Physics_EnvironmentCollisionReport *pxNearest = 0;
                float fNearest = 1e+30f;
                Asura_Vector_3 xMove = m_xHandVelocity;
                xMove.y = 0.0f;
                Asura_AVector3 xDirection(xMove);
                while (pxReport) {
                    unsigned int uFaceID = pxReport->GetFaceID();
                    const Asura_AVector3 &xV0 = Asura_Physics_Environment::GetFaceVertex(uFaceID, 0);
                    const Asura_AVector3 &xV1 = Asura_Physics_Environment::GetFaceVertex(uFaceID, 1);
                    const Asura_AVector3 &xV2 = Asura_Physics_Environment::GetFaceVertex(uFaceID, 2);
                    bool bHit = true;
                    m_pxTheHand->GetPosition();
                    float fT = Asura_Maths::RayIntersectsTri(xHandPosition, xDirection, xV0, xV1, xV2, bHit);
                    if (bHit && fT > 0.0f && fT < fNearest) {
                        pxNearest = pxReport;
                        fNearest = fT;
                    }
                    pxReport = pxReport->GetNextReport();
                }
                if (pxNearest && fNearest < 1e+30f) {
                    if (pxNearest) {
                        xDirection.Normalise();
                        Asura_Vector_3 xEffectPosition = *m_pxTheHand->GetPosition() + xMove * fNearest;
                        Asura_Vector_3 xNormal(pxNearest->GetFaceNormal());
                        Asura_PFX_Entity_Effect::Create(xEffectPosition, xNormal, 0x530F10B6, 0, 15);    // "Hob_BoundaryCollide_E"
                        m_fBoundaryEffectTimer += 0.5f;
                    }
                }
            }
        } else {
            m_fBoundaryEffectTimer -= Asura_Timers::s_fGameTime;
        }
    }
}

void Simp_ServerEntity_HandOfBuddha::OnTrigger()
{
    SetAlwaysUpdateClient(true);
    SetNeverUpdates(false);
    m_bHoBActive = true;
    s_bAnyHoBActive = true;
    m_bDeactivating = false;
    m_fStartTime = 1.0f + Asura_Timers::GetLocalScaledTime();
    m_bStartPending = true;
    Simp_ServerEntity_Lisa *pxLisa = Simp_ServerEntity_Lisa::FindEntity(m_uLisaGuid);
    if (pxLisa)
        pxLisa->StartUsingHandOfBuddha(this);
    m_uCurrentAnimHash = 0x1795F9A7;    // "lisa_hog_idle"
}

void Simp_ServerEntity_HandOfBuddha::SetHandDirection(const Asura_Vector_3 &xDirection)
{
    if (m_pxTheHand) {
        m_xHandVelocity.x = xDirection.x;
        m_xHandVelocity.z = xDirection.z;
    }
}

void Simp_ServerEntity_HandOfBuddha::SetPosition(const Asura_Vector_3 &xPosition)
{
    if (m_bHoBActive && !m_bStartPending)
        m_xPosition = xPosition;
}

// Switches the Hand of Buddha off. No more client updates, hand destroyed, any held object dropped.
inline void Simp_ServerEntity_HandOfBuddha::StopHandOfBuddha()
{
    SetAlwaysUpdateClient(false);
    SetNeverUpdates(true);
    m_bStartPending = false;
    m_bHoBActive = false;
    s_bAnyHoBActive = false;
    if (m_pxTheHand) {
        m_pxTheHand->SetThisAndClientsAsDestroyed();
        m_pxTheHand = 0;
    }
    if (m_pxObjectHolding)
        DropObject();
    RequestClientUpdate();
}

// Client hand updates (while active), Lisa's request to start (0x8008: the player's guid and a value passed back),
// and the drop-enable and bit-6 settings, which get passed on to the clients.
bool Simp_ServerEntity_HandOfBuddha::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage) {
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_HANDOFBUDDHA_CLIENT_TO_SERVER:
        if (m_bActive && m_bHoBActive) {
            static_cast<const Simp_HandOfBuddha_ClientToServer_Message *>(pxMessage->GetData())
                ->Extract_Buddha(this, pxMessage->GetSentTime());
            if (!m_bHoBActive)
                StopHandOfBuddha();
        }
        return true;
    case SIMP_MSGID_ACTIVATE_HANDOFBUDDHA:
        if (m_bActive && !m_bHoBActive) {
            const unsigned int *puData = static_cast<const unsigned int *>(pxMessage->GetData());
            if (s_uPlayerLastUsedAPortGuid) {
                m_uLisaGuid = s_uPlayerLastUsedAPortGuid;
                s_uPlayerLastUsedAPortGuid = 0;
            } else {
                m_uLisaGuid = puData[0];
            }
            Simp_ServerEntity_Lisa *pxLisa = Simp_ServerEntity_Lisa::FindEntity(m_uLisaGuid);
            if (pxLisa && (!pxLisa->m_bIsActive || Simp_ServerEntity_Player::s_ePlayerSwitchState))
                return true;
            OnTrigger();
            Asura_Message *pxUpdate = Asura_Network::CreateMessage(0x5B, 0x14, Classification, 0);
            if (pxUpdate) {
                pxUpdate->m_bGuaranteed = true;
                static_cast<Simp_HandOfBuddha_ServerToClient_Message *>(pxUpdate->m_pData)->FillIn_Buddha(this);
                Send(pxUpdate, ASURA_GUID_MY_CLIENT_ENTITIES);
            }
            Asura_Message *pxReply = Asura_Network::CreateMessage(SIMP_MSGID_ACTIVATE_HANDOFBUDDHA, 8, 0, 0);
            if (pxReply) {
                unsigned int *puReply = static_cast<unsigned int *>(pxReply->m_pData);
                puReply[1] = puData[1];
                puReply[0] = m_uLisaGuid;
                pxReply->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                pxReply->From = GetGuid();
                pxReply->m_bGuaranteed = true;
                Asura_Network::Send(pxReply, true, true);
            }
        }
        return true;
    case SIMP_MSGID_SET_OBJECT_DROP_ENABLED:
        m_bObjectDropEnabled = *static_cast<const unsigned char *>(pxMessage->GetData());
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), true);
        return true;
    case SIMP_MSGID_SET_OBJECT_PICKUP_ENABLED:
        m_bObjectPickupEnabled = *static_cast<const unsigned char *>(pxMessage->GetData());
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), true);
        return true;
    }
    }
    return false;
}

// Lisa can only leave once the object she's holding has gone.
void Simp_ServerEntity_HandOfBuddha::RequestExitHandOfBuddha()
{
    if (!Simp_ServerEntity_PhysicsObject::FindEntity(m_uHoldingObjectGuid))
        ExitHandOfBuddha();
}

void Simp_ServerEntity_HandOfBuddha::CheckIfObjectCanBePickedUp()
{
    SetObjectPickupGuid();
    Simp_ServerEntity_PhysicsObject *pxObject = Simp_ServerEntity_PhysicsObject::FindEntity(m_uObjectToPickUpGuid);
    if (pxObject && pxObject->m_bCanBePickedUpByHandOfBuddha) {
        m_uHoldingObjectGuid = m_uObjectToPickUpGuid;
        PickupObject();
    }
}

// Can the held object be let go? Destructible: always. Otherwise not while it's within reach of an active player's
// respawn position (level with it). Otherwise yes if nothing is below it within 50 units, or if it can move down
// onto what's below without hitting anything on the way.
void Simp_ServerEntity_HandOfBuddha::CheckIfObjectCanBeDropped()
{
    Simp_ServerEntity_PhysicsObject *pxObject = Simp_ServerEntity_PhysicsObject::FindEntity(m_uHoldingObjectGuid);
    if (pxObject) {
        m_bDropObject = false;
        if (Simp_ServerEntity_DestructibleObject::FindEntity(pxObject->GetGuid()))
            DropObject();
        for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done();
             xIt.Next()) {
            Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->IsActive() && pxPlayer->m_bRespawnPositionValid) {
                Asura_Vector_3 xRespawnPosition(pxPlayer->GetRespawnPosition());
                Asura_Vector_3 xObjectPosition(*pxObject->GetPosition());
                xRespawnPosition.y = xObjectPosition.y;
                if (xRespawnPosition.ApproximatelyEquals(xObjectPosition, 2.0f))
                    return;
            }
        }
        Asura_Vector_3 xUp(0.0f, 1.0f, 0.0f);
        Asura_LOS_InputData xLOSInput(*pxObject->GetPosition(), xUp, m_pxTheHand->GetGuid(), 50.0f);
        const Asura_LOS_OutputData *pxLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
        if (pxLOSOutput->m_bHitEnvironment) {
            Asura_OBB xOBB(*pxObject->GetBB(), Asura_Maths::ZeroAVector3,
                           Asura_AMatrix3x3(*pxObject->GetOrientation()));
            Asura_AVector3 xStart(*pxObject->GetPosition());
            Asura_AVector3 xMove(0.0f, 1.0f + pxLOSOutput->m_fDistanceToIntersection, 0.0f);
            Asura_Physics_MovementQuery xQuery(xStart, xMove, xOBB,
                                               Asura_Physics_MovementQuery::ASURA_PMQCP_OBB,
                                               pxObject->GetPhysicsObject()->GetFlagsOfPolysToIgnore(), true, true,
                                               true, true, false, true, 23, 23);
            xQuery.SetHandleToIgnore(pxObject->GetPhysicsObject()->GetHandle());
            Asura_Physics_MovementQuery_Results xResults(xQuery);
            if (xResults.GetEndPosition().ApproximatelyEquals(xStart + xMove, 1e-06f))
                DropObject();
        } else {
            DropObject();
        }
    }
}

void Simp_ServerEntity_HandOfBuddha::MakeClientUpdateMessage()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(0x5B, 0x14, Classification, 0);
    if (pxMessage) {
        static_cast<Simp_HandOfBuddha_ServerToClient_Message *>(pxMessage->m_pData)->FillIn_Buddha(this);
        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

void Simp_ServerEntity_HandOfBuddha::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    new Simp_ServerEntity_HandOfBuddha(uGuid, pcChunkBuffer);
}

bool Simp_ServerEntity_HandOfBuddha::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_HandOfBuddha::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_ActivatableWithPosition::WriteToChunkStream(xStream);
    xStream << 4;
    xStream << m_fHandHoverHeight;
    xStream << m_uSaveFlags;
    xStream << m_fHandMovementScale;
}

// Where the held object goes: hand position minus the object's bounding-box centre turned by its orientation (the
// Hand of Buddha's own position if there's no hand).
Asura_Vector_3 *Simp_ServerEntity_HandOfBuddha::GetHeldObjectPosition() const
{
    if (m_pxTheHand) {
        m_xHeldObjectPosition = *m_pxTheHand->GetPosition();
        Simp_ServerEntity_PhysicalObject *pxObject = Simp_ServerEntity_PhysicalObject::FindEntity(m_uHoldingObjectGuid);
        if (pxObject && pxObject->GetBB()) {
            Asura_Vector_3 xCentre = pxObject->GetBB()->CalculateCentre();
            m_xHeldObjectPosition -= xCentre * *m_pxObjectHolding->GetOrientation();
        }
        return &m_xHeldObjectPosition;
    }
    return const_cast<Asura_Vector_3 *>(&m_xPosition);
}

void Simp_ServerEntity_HandOfBuddha::ExitHandOfBuddha()
{
    m_bDeactivating = true;
    StopHandOfBuddha();
}
