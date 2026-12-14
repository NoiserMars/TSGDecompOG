// Movement system. Every move the actor can make, in a tree keyed by hash, plus the current move and its movement.
// Also a move message that arrived during the current move's update, and a cache of nearby attractors.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_ClientEntity_Actor.h"
#include "Asura_AnimTable.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_Animation_System.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Mem.h"
#include "MSL_stdlib.h"
#include "Asura_Physics_Object.h"
#include "Asura_Network.h"
#include "Asura_Maths.h"
#include "Asura_RGBA.h"
#include "Simp_Game_Core.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Shows a box in the debug display. Release build shows nothing.
static inline void DebugBox(const Asura_Bounding_Box &xBox, const Asura_Vector_3 &xOffset, const Asura_RGBA &xColour,
                            int iTime)
{
}

// Colour for the movement debug display.
static Asura_RGBA dbg_xDebugInfoColour(0xFF0000FF);

// Actor whose attractor cache is being searched, for the search callbacks.
static Simp_ClientEntity_Actor *g_pxActorForCallback;

// Finds an animation by its hash.
inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

Simp_Movement_System::Simp_Movement_System(Simp_ClientEntity_Actor *pxOwner)
    : m_pxOwner(pxOwner), m_pxCurrentMove(0), m_xMovePosition(Asura_Maths::ZeroVector3),
      m_xMoveVelocity(Asura_Maths::ZeroVector3), m_xMoveOrientation(Asura_Maths::IdentityMatrix3x3),
      m_bUpdatingCurrentMove(false), m_pxPendingMoveMessage(0), m_uNumCachedAttractors(0)
{
    memset(m_apxCachedAttractors, 0, sizeof(m_apxCachedAttractors));
}

// Deletes one move from the tree.
void Traverse_DeleteAllMoves(unsigned int uHash, Simp_Move **ppxMoveNode)
{
    if (ppxMoveNode && *ppxMoveNode) {
        delete *ppxMoveNode;
        *ppxMoveNode = 0;
    }
}

Simp_Movement_System::~Simp_Movement_System()
{
    m_xMasterMoveTree.Traverse(Traverse_DeleteAllMoves);
    if (m_pxPendingMoveMessage) {
        Asura_Network::DestroyMessage(m_pxPendingMoveMessage);
        m_pxPendingMoveMessage = 0;
    }
}

// Starts a move (sending its start message unless a message started it) and takes its first position and
// orientation. Aborts it if it won't start.
inline void Simp_Movement_System::StartMove(Simp_Move *pxMove, const Simp_Msg_Move_Start *pxStartMsg)
{
    if (pxMove) {
        if (pxMove->Start(pxStartMsg)) {
            if (!pxStartMsg) {
                pxMove->SendStartMsg();
            }
            pxMove->GetPosition(m_xMovePosition);
            pxMove->GetOrient(m_xMoveOrientation);
            m_xMoveVelocity.x = m_xMoveVelocity.y = m_xMoveVelocity.z = 0.0f;
            m_pxCurrentMove = pxMove;
        } else {
            pxMove->Abort();
            m_pxCurrentMove = 0;
        }
    }
}

// Runs the current move, or starts the first initial move that wants to start. Also refreshes the attractor cache.
void Simp_Movement_System::Update()
{
    if (m_pxOwner && m_pxOwner->m_pxDynamicObject) {
        Asura_Bounding_Box xBox = m_pxOwner->m_pxDynamicObject->GetBoundingBox();
        xBox.Grow(1.0f);
        Asura_RGBA xColour(0xFFFFFFFF);
        DebugBox(xBox, Asura_Vector_3(0.0f, 0.0f, 0.0f), xColour, 0);
        m_uNumCachedAttractors = 0;
        Asura_Attractor_System::s_pxInstance->CollectAttractors(xBox, _AttractorMove_CacheCallback, this);
    }
    if (m_pxOwner) {
        if (!m_pxOwner->CanCurrentlyUseMoves()) {
            if (m_pxCurrentMove) {
                m_pxCurrentMove->Abort();
                m_pxCurrentMove = 0;
            }
            if (m_pxPendingMoveMessage) {
                Asura_Network::DestroyMessage(m_pxPendingMoveMessage);
                m_pxPendingMoveMessage = 0;
            }
            return;
        }
        m_bUpdatingCurrentMove = true;
        m_pxCurrentMove = m_pxCurrentMove ? m_pxCurrentMove->Update() : 0;
        m_bUpdatingCurrentMove = false;
        if (m_pxPendingMoveMessage) {
            HandleMessage(m_pxPendingMoveMessage);
            Asura_Network::DestroyMessage(m_pxPendingMoveMessage);
            m_pxPendingMoveMessage = 0;
        }
        if (m_pxCurrentMove) {
            m_pxCurrentMove->GetPosition(m_xMovePosition);
            m_pxCurrentMove->GetOrient(m_xMoveOrientation);
            m_pxCurrentMove->GetVelocity(m_xMoveVelocity);
        } else if (!Simp_Game_Core::IsPaused()) {
            Simp_Move *pxMoveToStart = 0;
            for (Asura_List_It<Simp_Move> xIt(m_xInitialMoveList); !xIt.Done(); xIt.Next()) {
                Simp_Move *pxMove = xIt.GetCurrent();
                if (pxMove->ShouldStart(0)) {
                    pxMoveToStart = pxMove;
                    break;
                }
            }
            if (pxMoveToStart) {
                StartMove(pxMoveToStart, 0);
            }
        }
    }
}

// Move messages: a start request (which may abort the current move) or an abort. A request that comes in while the
// current move is updating is held and handled after it.
bool Simp_Movement_System::HandleMessage(const Asura_Message *pxMessage)
{
    if (!m_pxOwner) {
        return false;
    }
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_MOVE_START:
    case SIMP_MSGID_MOVE:
        if (((const Simp_Msg_Move *)pxMessage->GetData())->m_bFromPlayerSystem) {
            return true;
        }
        break;
    default:
        return false;
    }
    if (m_bUpdatingCurrentMove) {
        if (m_pxPendingMoveMessage) {
            Asura_Network::DestroyMessage(m_pxPendingMoveMessage);
            m_pxPendingMoveMessage = 0;
        }
        m_pxPendingMoveMessage = Asura_Network::DuplicateMessage(pxMessage, false);
        return true;
    }
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_MOVE_START: {
        if (!m_pxOwner->CanCurrentlyUseMoves()) {
            return true;
        }
        const Simp_Msg_Move_Start *pxStartMsg = (const Simp_Msg_Move_Start *)pxMessage->GetData();
        Simp_Move *pxMove = GetMove(pxStartMsg->m_uID);
        if (!pxStartMsg->m_bFromPlayerSystem && pxMove && !pxMove->ShouldStart(pxStartMsg)) {
            return true;
        }
        if (m_pxCurrentMove) {
            if (pxStartMsg->m_bForceAbort || m_pxCurrentMove->CanBeAborted()) {
                m_pxCurrentMove->Abort();
            } else {
                return true;
            }
        }
        StartMove(pxMove, pxStartMsg);
        return true;
    }
    case SIMP_MSGID_MOVE:
        if (m_pxCurrentMove) {
            m_pxCurrentMove->Abort();
            m_pxCurrentMove = 0;
        }
        return true;
    }
    return false;
}

void Simp_Movement_System::Reset()
{
    if (m_pxCurrentMove) {
        m_pxCurrentMove->Abort();
        m_pxCurrentMove = 0;
    }
}

void Simp_Movement_System::AddInitialMove(Simp_Move *pxMove)
{
    m_xInitialMoveList.PushHead(pxMove);
}

// Aborts the current move if forced or if it can be aborted.
bool Simp_Movement_System::AbortCurrentMove(bool bForce)
{
    if (m_pxCurrentMove && (bForce || m_pxCurrentMove->CanBeAborted())) {
        m_pxCurrentMove->Abort();
        m_pxCurrentMove = 0;
        return true;
    }
    return false;
}

// Where the actor ends up after playing an animation from a position and orientation: the animation's movement
// offset at the end time, turned by the orientation.
void Simp_Movement_System::GetAnimEndPosition(Asura_Vector_3 &xEndPos, unsigned int uAnimID,
                                              const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                              float fEndTime)
{
    xEndPos = xPosition;
    Simp_ClientEntity_Actor *pxOwner = m_pxOwner;
    unsigned int uAnimHashID = pxOwner->m_pxAnimTable->GetAnimID(pxOwner->GetCurrentAnimTablePage(), uAnimID, 0);
    const Asura_AnimTable_AnimFlags &xFlags =
        pxOwner->m_pxAnimTable->GetAnimFlags(pxOwner->GetCurrentAnimTablePage(), uAnimID, 0);
    Asura_Hierarchy_Anim *pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHashID);
    const Asura_Hierarchy_Skin *pxSkin = pxOwner->m_xShapeInstance.m_pxAnimation->Skin;
    if (pxSkin && pxAnim) {
        Asura_Vector_3 xMovementOffset;
        if (pxAnim->GetMovementOffset(pxSkin, fEndTime, &xMovementOffset, 0, xFlags.m_bMirrored)) {
            xEndPos += xMovementOffset * xOrientation;
        }
    }
}

// Adds a move to the master tree unless one with its hash is already there.
void Simp_Movement_System::AddMove(Simp_Move *pxMove)
{
    if (pxMove && !m_xMasterMoveTree.GetDataByHash(pxMove->m_uHash, true)) {
        unsigned int uHash = pxMove->m_uHash;
        Simp_Move **ppxMove = m_xMasterMoveTree.AddNode(uHash);
        if (ppxMove) {
            *ppxMove = pxMove;
        }
    }
}

Simp_Move *Simp_Movement_System::GetMove(unsigned int uHash)
{
    Simp_Move **ppxMove = m_xMasterMoveTree.GetDataByHash(uHash, true);
    return ppxMove ? *ppxMove : 0;
}

unsigned Simp_Movement_System::GetOwnerGuid() const
{
    return m_pxOwner ? m_pxOwner->GetGuid() : 999;
}

// Caches an attractor the search found, up to 16.
inline void Simp_Movement_System::_AttractorMove_CacheCallback(void *pData, const Asura_Attractor_Compiled *const pxAttractor)
{
    Simp_Movement_System *pxSystem = (Simp_Movement_System *)pData;
    if (pxSystem->m_uNumCachedAttractors < 16) {
        pxSystem->m_apxCachedAttractors[pxSystem->m_uNumCachedAttractors++] = (Asura_Attractor_Compiled *)pxAttractor;
    }
}

// Moves the cached attractors of a type that pass the filter to the front of the cache (sorted if a compare function
// is given) and returns them. False if there are none.
bool Simp_Movement_System::GetCachedAttractors(unsigned int uTypeHash,
                                               bool (*pfnFilterCallback)(const Asura_Attractor_Compiled *const),
                                               int (*pfnCompareCallback)(const void *, const void *),
                                               const Asura_Attractor_Compiled ***pppxAttractors,
                                               unsigned int *puAttractorCount) const
{
    g_pxActorForCallback = m_pxOwner;
    unsigned int uNumSuitableAttractors = 0;
    for (unsigned int uAttractor = 0; uAttractor < m_uNumCachedAttractors; uAttractor++) {
        Asura_Attractor_Compiled *pxAttractor = m_apxCachedAttractors[uAttractor];
        if (uTypeHash != pxAttractor->m_xType) {
            continue;
        }
        if (pfnFilterCallback && !pfnFilterCallback(pxAttractor)) {
            continue;
        }
        m_apxCachedAttractors[uAttractor] = m_apxCachedAttractors[uNumSuitableAttractors];
        m_apxCachedAttractors[uNumSuitableAttractors] = pxAttractor;
        uNumSuitableAttractors++;
        if (!pfnCompareCallback) {
            break;
        }
    }
    *pppxAttractors = (const Asura_Attractor_Compiled **)m_apxCachedAttractors;
    *puAttractorCount = uNumSuitableAttractors;
    if (!uNumSuitableAttractors) {
        g_pxActorForCallback = 0;
        return false;
    }
    if (pfnCompareCallback) {
        qsort((void *)m_apxCachedAttractors, uNumSuitableAttractors, sizeof(Asura_Attractor_Compiled *),
              pfnCompareCallback);
    }
    g_pxActorForCallback = 0;
    return true;
}

const Asura_Attractor_Compiled *Simp_Movement_System::GetBestCachedAttractor(
    unsigned int uTypeHash, bool (*pfnFilterCallback)(const Asura_Attractor_Compiled *const),
    int (*pfnCompareCallback)(const void *, const void *)) const
{
    const Asura_Attractor_Compiled **ppxAttractors;
    unsigned int uNumAttractors;
    if (GetCachedAttractors(uTypeHash, pfnFilterCallback, pfnCompareCallback, &ppxAttractors, &uNumAttractors)) {
        return ppxAttractors[0];
    }
    return 0;
}

Simp_ClientEntity_Actor *Simp_Movement_System::GetCallbackActor()
{
    return g_pxActorForCallback;
}
