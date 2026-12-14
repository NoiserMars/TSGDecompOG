// Server lift. Physical object moving along a chain of lift splines, forwards or in reverse; stops at a goto node, at
// stop nodes, or when blocked (optionally reversing). All lifts live in one hashed list.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ServerEntity_Lift.h"
#include "Asura_ServerNode_LiftSpline.h"
#include "Asura_ServerNode_LiftNode.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_PhysicalObject_Message.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_OBB.h"
#include "Asura_Physics_System.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The plain matrix's columns as the aligned matrix's columns.
inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

template <> inline Asura_Hashed_List<Asura_ServerEntity_Lift>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_Lift> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_Lift>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_Lift> Asura_ServerEntity_Lift::s_xList(5);

Asura_ServerEntity_Lift::Asura_ServerEntity_Lift() : Asura_Entity_Server(999), Asura_ServerEntity_PhysicalObject(-1)
{
    m_uLiftFlags = 0;
    m_fProgress = 0.0f;
    m_uSpline = 999;
    m_uGotoNodeGuid = ASURA_GUID_UNREGISTERED;
    m_uStartSoundEventHash = 0;
    m_uStopSoundEventHash = 0;
    Classification = AsuraEntityClass_Lift;
    s_xList.AddToList(this);
    m_pxDynamicObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
    m_pxDynamicObject->SetAssociatedEntityGuid(GetGuid());
    m_bActive = true;
}

Asura_ServerEntity_Lift::~Asura_ServerEntity_Lift()
{
    s_xList.RemoveFromList(this);
}

// Applies a settings message: each setting is switched off, on, or left alone.
inline void Asura_ServerEntity_Lift::HandleLiftFlagsMessage(const Asura_Message_Lift_SetFlags *pxLiftMessage)
{
    if (pxLiftMessage->GetAutoReverseOff())
        SetAutoReverse(false);
    else if (pxLiftMessage->GetAutoReverseOn())
        SetAutoReverse(true);
    if (pxLiftMessage->GetPauseOnCollideOff())
        SetPauseOnCollide(false);
    else if (pxLiftMessage->GetPauseOnCollideOn())
        SetPauseOnCollide(true);
    if (pxLiftMessage->GetCollideEnvOff())
        SetCollideEnv(false);
    else if (pxLiftMessage->GetCollideEnvOn())
        SetCollideEnv(true);
    if (pxLiftMessage->GetCollideStaticOff())
        SetCollideStatic(false);
    else if (pxLiftMessage->GetCollideStaticOn())
        SetCollideStatic(true);
    if (pxLiftMessage->GetCollideDynamicOff())
        SetCollideDynamic(false);
    else if (pxLiftMessage->GetCollideDynamicOn())
        SetCollideDynamic(true);
}

// 3 / 4 on / off, 68 start, 69 stop, 70 turn round, 71 change settings, 82 send to a node.
bool Asura_ServerEntity_Lift::HandleMessage(const Asura_Message *pxMsg)
{
    if (!pxMsg)
        return false;
    switch (pxMsg->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        if (!IsActive())
            SetActive(true, true);
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (IsActive())
            SetActive(false, true);
        return true;
    case ASURA_MSG_LIFT_START:
        SetRunning(true);
        m_bJustStarted = true;
        return true;
    case ASURA_MSG_LIFT_STOP:
        SetRunning(false);
        return true;
    case ASURA_MSG_LIFT_REVERSE:
        SetReversing(!GetReversing());
        return true;
    case ASURA_MSG_LIFT_GOTO_NODE: {
        const unsigned int *puData = (const unsigned int *)pxMsg->m_pData;
        if (puData)
            GotoNode(puData[1]);
        return true;
    }
    case ASURA_MSG_LIFT_SETFLAGS:
        if (pxMsg->m_pData)
            HandleLiftFlagsMessage((const Asura_Message_Lift_SetFlags *)pxMsg->m_pData);
        return true;
    }
    return false;
}

// Moves the lift along its spline; stops it on arrival or when something blocks it.
void Asura_ServerEntity_Lift::Update()
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetUseAsRestFrame(true);
    if (!m_bRunning)
        return;
    Asura_Vector_3 xPos = *GetPosition();
    Asura_Matrix_3x3 xOri = *GetOrientation();
    bool bReverse = m_bReversing;
    unsigned int uSpline = m_uSpline;
    float fProgress = m_fProgress;
    Asura_ServerNode_LiftNode *pxNodeArrivedAt = 0;
    bool bFinished = UpdateLift(uSpline, fProgress, bReverse, m_bAutoReverse, xPos, xOri, m_uGotoNodeGuid,
                                &pxNodeArrivedAt, m_bJustStarted);
    bool bCollided = false;
    m_bJustStarted = false;
    if (m_bCollideEnv || m_bCollideDynamic || m_bCollideStatic) {
        if (GetCollisionObject()) {
            if (m_bCollideEnv) {
                bCollided = !Asura_Physics_System::CanPlaceObjectAt(xPos, xOri, *GetCollisionObject(), 4,
                                                                   GetPhysicsObjectHandle(), 0xFFFF, m_bCollideStatic,
                                                                   m_bCollideDynamic);
            } else if (m_bCollideDynamic || m_bCollideStatic) {
                Asura_AMatrix3x3 xOrient;
                xOrient.FromMat3(xOri);
                Asura_OBB xOBB(GetCollisionObject()->GetBoundingBox(), Asura_AVector3(xPos), xOrient);
                Asura_Bounding_Box xBox;
                xOBB.CalculateEnclosingAABB(xBox);
                Asura_Physics_Broadphase_Query xQuery;
                xQuery.MakeQuery(xBox, m_bCollideStatic, m_bCollideDynamic, m_bCollideDynamic, m_bCollideDynamic);
                const Asura_Physics_Broadphase_Entry *pxEntry = xQuery.GetFirstEntry();
                while (pxEntry) {
                    bCollided |= IsInstanceBlockingMovement(pxEntry->GetInstance(), xPos, xOri);
                    pxEntry = pxEntry->GetNextEntry();
                    if (bCollided)
                        break;
                }
            }
        }
    }
    if (!bCollided) {
        m_bReversing = bReverse;
        m_uSpline = uSpline;
        m_fProgress = fProgress;
        SetPosition(xPos);
        SetOrientation(xOri);
        if (pxNodeArrivedAt)
            pxNodeArrivedAt->SendOnArrivalMessages();
    } else {
        bFinished = false;
        if (!m_bPauseOnCollide) {
            if (m_bAutoReverse)
                m_bReversing = !m_bReversing;
            else
                bFinished = true;
        }
    }
    if (bFinished) {
        m_uGotoNodeGuid = ASURA_GUID_UNREGISTERED;
        SetRunning(false);
    }
}

// One frame of movement along the splines. Returns true when stopped (stop node, goto node or end of the line) and
// reports the node it arrived at.
bool Asura_ServerEntity_Lift::UpdateLift(unsigned int &uSpline, float &fProgress, bool &bReverse, bool bAutoReverse,
                                         Asura_Vector_3 &xPos, Asura_Matrix_3x3 &xOri, unsigned int uGotoNodeGuid,
                                         Asura_ServerNode_LiftNode **ppxNodeArrivedAt, bool bJustStarted)
{
    bool bFinished = false;
    if (uSpline == 999) {
        bFinished = true;
    } else {
        const Asura_ServerNode_LiftSpline *pxSpline = Asura_ServerNode_LiftSpline::FindEntity(uSpline);
        if (pxSpline) {
            float fDuration = pxSpline->GetTotalLinkTime();
            float fTimeLeft = Asura_Timers::GetGameTimeSlice();
            while (fTimeLeft > 0.0f && !bFinished) {
                if (bReverse) {
                    fProgress -= fTimeLeft / fDuration;
                    if (fProgress < 0.0f) {
                        fTimeLeft = -fProgress * fDuration;
                        fProgress = 0.0f;
                        bool bFound = false;
                        Asura_ServerNode_LiftNode *pxNode = Asura_ServerNode_LiftNode::FindEntity(pxSpline->GetSourceGuid());
                        if (pxNode) {
                            if (ppxNodeArrivedAt)
                                *ppxNodeArrivedAt = pxNode;
                            if (pxNode->GetStopHere() && !bJustStarted)
                                bFinished = true;
                            if (uGotoNodeGuid != ASURA_GUID_UNREGISTERED && uGotoNodeGuid == pxSpline->GetSourceGuid())
                                bFinished = true;
                            if (!bFinished) {
                                Asura_Hashed_List_ConstIt<Asura_ServerNode_LiftSpline> xIt(
                                    Asura_ServerNode_LiftSpline::GetList());
                                while (!xIt.Done() && !bFound) {
                                    const Asura_ServerNode_LiftSpline *pxPrevious = xIt.GetCurrent();
                                    if (pxPrevious && pxPrevious->GetTargetGuid() == pxSpline->GetSourceGuid() &&
                                        !pxPrevious->m_bLinkDisabled) {
                                        pxSpline = pxPrevious;
                                fDuration = pxSpline->GetTotalLinkTime();
                                        bFound = true;
                                        fProgress += 1.0f;
                                        uSpline = pxPrevious->GetGuid();
                                    }
                                    xIt.Next();
                                }
                            }
                        }
                        if (!bFound && !bFinished) {
                            if (bAutoReverse)
                                bReverse = false;
                            else
                                bFinished = true;
                        }
                    } else {
                        fTimeLeft = 0.0f;
                    }
                } else {
                    fProgress += fTimeLeft / fDuration;
                    if (fProgress > 1.0f) {
                        fTimeLeft = (fProgress - 1.0f) * fDuration;
                        fProgress = 1.0f;
                        bool bFound = false;
                        Asura_ServerNode_LiftNode *pxNode = Asura_ServerNode_LiftNode::FindEntity(pxSpline->GetTargetGuid());
                        if (pxNode) {
                            if (ppxNodeArrivedAt)
                                *ppxNodeArrivedAt = pxNode;
                            if (pxNode->GetStopHere() && !bJustStarted)
                                bFinished = true;
                            if (uGotoNodeGuid != ASURA_GUID_UNREGISTERED && uGotoNodeGuid == pxSpline->GetTargetGuid())
                                bFinished = true;
                            if (!bFinished) {
                                for (unsigned int u = 0; u < pxNode->GetNumberOfSplines(); u++) {
                                    Asura_ServerNode_LiftSpline *pxNext =
                                        Asura_ServerNode_LiftSpline::FindEntity(pxNode->m_puSplines[u]);
                                    if (pxNext && !pxNext->m_bLinkDisabled) {
                                        pxSpline = pxNext;
                                fDuration = pxSpline->GetTotalLinkTime();
                                        bFound = true;
                                        fProgress -= 1.0f;
                                        uSpline = pxNext->GetGuid();
                                    }
                                }
                            }
                        }
                        if (!bFound && !bFinished) {
                            if (bAutoReverse)
                                bReverse = true;
                            else
                                bFinished = true;
                        }
                    } else {
                        fTimeLeft = 0.0f;
                    }
                }
            }
            Asura_Quat xOriQuat;
            xOriQuat.FromMatrix(xOri);
            pxSpline->GetPositionFromTime(fProgress * fDuration, xPos, &xOriQuat);
            xOriQuat.ToMatrix(xOri);
        } else {
            bFinished = true;
        }
    }
    return bFinished;
}

// Send to a node: back along the splines if the node is behind, forwards otherwise.
void Asura_ServerEntity_Lift::GotoNode(unsigned int uGuid)
{
    m_uGotoNodeGuid = uGuid;
    if (m_uSpline != 999) {
        const Asura_ServerNode_LiftSpline *pxSpline = Asura_ServerNode_LiftSpline::FindEntity(m_uSpline);
        if (pxSpline) {
            if (uGuid == pxSpline->GetSourceGuid()) {
                if (m_fProgress <= 0.0f) {
                    SetRunning(false);
                } else {
                    SetRunning(true);
                    SetReversing(true);
                    SetAutoReverse(false);
                }
            } else if (uGuid == pxSpline->GetTargetGuid()) {
                if (m_fProgress >= 1.0f) {
                    SetRunning(false);
                } else {
                    SetRunning(true);
                    SetReversing(false);
                    SetAutoReverse(false);
                }
            } else {
                for (const Asura_ServerNode_LiftSpline *pxNext = pxSpline; pxNext; pxNext = GetNextSpline(pxNext, true)) {
                    if (uGuid == pxNext->GetTargetGuid()) {
                        SetRunning(true);
                        SetReversing(false);
                        SetAutoReverse(false);
                        return;
                    }
                }
                while (pxSpline) {
                    if (uGuid == pxSpline->GetSourceGuid()) {
                        SetRunning(true);
                        SetReversing(true);
                        SetAutoReverse(false);
                        return;
                    }
                    pxSpline = GetNextSpline(pxSpline, false);
                }
            }
        }
    }
}

// The spline that continues this one (forwards) or leads into it (backwards).
const Asura_ServerNode_LiftSpline *Asura_ServerEntity_Lift::GetNextSpline(const Asura_ServerNode_LiftSpline *pxSpline,
                                                                         bool bForwards)
{
    Asura_Hashed_List_ConstIt<Asura_ServerNode_LiftSpline> xIt(Asura_ServerNode_LiftSpline::GetList());
    while (!xIt.Done()) {
        const Asura_ServerNode_LiftSpline *pxOther = xIt.GetCurrent();
        if (pxOther) {
            if (bForwards) {
                if (pxOther->GetSourceGuid() == pxSpline->GetTargetGuid() && !pxOther->m_bLinkDisabled)
                    return pxOther;
            } else {
                if (pxOther->GetTargetGuid() == pxSpline->GetSourceGuid() && !pxOther->m_bLinkDisabled)
                    return pxOther;
            }
        }
        xIt.Next();
    }
    return 0;
}

void Asura_ServerEntity_Lift::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 3u;
    xStream << m_uLiftFlags;
    xStream << m_fProgress;
    xStream << m_uSpline;
    xStream << m_uGotoNodeGuid;
    xStream << (int)GetCollisionProxy();
    xStream << m_uStartSoundEventHash;
    xStream << m_uStopSoundEventHash;
}

void Asura_ServerEntity_Lift::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    xStream >> m_uLiftFlags;
    xStream >> m_fProgress;
    xStream >> m_uSpline;
    if (uVersion >= 1)
        xStream >> m_uGotoNodeGuid;
    if (uVersion >= 2) {
        int iCollisionProxy;
        xStream >> iCollisionProxy;
        SetCollisionProxy((Asura_Physics_Object::COLLISION_PROXY)iCollisionProxy);
    }
    if (uVersion >= 3) {
        xStream >> m_uStartSoundEventHash;
        xStream >> m_uStopSoundEventHash;
    }
    SetActive(m_bActive, false);
    if (m_bRunning)
        m_bSendStartSound = true;
}

void Asura_ServerEntity_Lift::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    Asura_ServerEntity_Lift::ReadFromChunkStream(xStream);
}

// Tells the clients where the lift is, then plays the start / stop sound once if asked.
void Asura_ServerEntity_Lift::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE,
                                                        sizeof(Asura_Message_PhysicalObject_ClientUpdate),
                                                        GetClassification(), 0);
    if (!pxMsg)
        return;
    Asura_Message_PhysicalObject_ClientUpdate *pxData = static_cast<Asura_Message_PhysicalObject_ClientUpdate *>(pxMsg->GetData());
    pxData->FillPhysical(this);
    Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    if (m_bSendStartSound) {
        if (m_uStartSoundEventHash) {
            Asura_Message *pxSound = Asura_Network::CreateMessage(ASURA_MSG_PLAYSOUNDEVENT, 4, 0, 0);
            if (pxSound) {
                *(unsigned int *)pxSound->m_pData = m_uStartSoundEventHash;
                Send(pxSound, ASURA_GUID_MY_CLIENT_ENTITIES);
            }
        }
        m_bSendStartSound = false;
    }
    if (m_bSendStopSound) {
        Asura_Message *pxSound = Asura_Network::CreateMessage(ASURA_MSG_PLAYSOUNDEVENT, 4, 0, 0);
        if (pxSound) {
            *(unsigned int *)pxSound->m_pData = m_uStopSoundEventHash;
            Send(pxSound, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
        m_bSendStopSound = false;
    }
}

// On: moves and updates its clients. Off: stops, and its physics object is ignored.
void Asura_ServerEntity_Lift::SetActive(const bool bActive, bool bSendMessages)
{
    m_bActive = bActive;
    if (m_bActive) {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() & ~0x40);
        SetAlwaysUpdateClient(true);
        SetNeverUpdates(false);
        if (bSendMessages)
            MakeClientUpdateMessage();
        if (m_pxDynamicObject && m_pxDynamicObject->IsIgnore())
            m_pxDynamicObject->SetIgnore(false);
    } else {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() | 0x40);
        if (bSendMessages)
            MakeClientUpdateMessage();
        SetNeverUpdateClient();
        SetNeverUpdates(true);
        if (m_pxDynamicObject && !m_pxDynamicObject->IsIgnore())
            m_pxDynamicObject->SetIgnore(true);
    }
}

#pragma dont_inline on
// True if a rigid body blocks the move to this position: it overlaps the lift there and the lift is moving towards it.
bool Asura_ServerEntity_Lift::IsInstanceBlockingMovement(const Asura_Physics_RigidBodyInstance *pxInstance,
                                                         const Asura_Vector_3 &xPosition,
                                                         const Asura_Matrix_3x3 &xOrientation) const
{
    if (!m_pxDynamicObject || !pxInstance)
        return false;
    if (pxInstance->GetHandleToIgnore() == m_pxDynamicObject->GetHandle() ||
        m_pxDynamicObject->GetHandleToIgnore() == pxInstance->GetHandle())
        return false;
    if (pxInstance->HasMatchingRestFrame(m_pxDynamicObject->GetOwnedRestFrame()))
        return false;
    Asura_AVector3 xNewPosition(xPosition);
    Asura_OBB xLiftOBB(GetCollisionObject()->GetBoundingBox(), xNewPosition, Asura_AMatrix3x3(xOrientation));
    Asura_OBB xInstanceOBB(pxInstance->GetHalfExtents(), pxInstance->GetCollisionMeshCentre(),
                           pxInstance->GetOrientation());
    if (xInstanceOBB.Intersects(xLiftOBB)) {
        Asura_AVector3 xMovement = xNewPosition - Asura_AVector3(*GetPosition());
        if (xMovement.ApproximatelyEquals(Asura_Maths::ZeroAVector3, 0.000001f))
            return true;
        Asura_AVector3 xToLift = xNewPosition - pxInstance->GetCollisionMeshCentre();
        pxInstance->GetOrientation().ApplyTranspose(xToLift);
        Asura_Vector_3 xLocal(xToLift);
        Asura_Bounding_Box xBox;
        xBox.Reset();
        Asura_Vector_3 xHalfExtents(pxInstance->GetHalfExtents());
        xBox.Set(xHalfExtents);
        xBox.Set(-xHalfExtents);
        Asura_Vector_3 xClosest;
        xBox.CalcMinVectorIntoBox(xLocal, xClosest);
        xToLift = xClosest;
        xToLift = xToLift * pxInstance->GetOrientation();
        if (xMovement * xToLift > 0.0f)
            return true;
    }
    return false;
}
#pragma dont_inline reset
