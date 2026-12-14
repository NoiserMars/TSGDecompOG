// Engine gamescene behaviour; moves the brain's owner through a gamescene. Covers: attraction to a node, waiting at
// it, travelling its links (with link-to-link transitions), recovering a valid position after being pushed off,
// playing the nodes' anim sequences, cover. The game supplies how the owner moves, turns and senses.
#include "Axon_Behaviour_Gamescene.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Maths.h"
#include "Asura_Random.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_MovementQuery.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_ServerEntity_Node.h"
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_ServerNode_GamesceneSpline.h"
#include "Asura_ServerNode_GamesceneAttractor.h"
#include "Asura_Gamescene_Node_Base.h"
#include "Asura_Entity_Classification.h"
#include "Axon_Brain.h"
#include "Axon_Gamescene_AStar.h"
#include "Axon_Gamescene_AnimSequenceData.h"
#include "Axon_Gamescene_AnimTemplate_System.h"
#include "Axon_Project_Messages.h"
#include "Asura_Timers.h"
#include "Asura_Animation.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Collision_Object.h"
#include "Asura_Cutscene_Track.h"
#include "Asura_OBB.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Asura_Quat::Asura_Quat(const Asura_Matrix_3x3 &xMatrix)
{
    FromMatrix(xMatrix);
}

// The engine matrix in the aligned layout the physics queries take.
inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    FromMat3(xMatrix);
}

#pragma auto_inline off

Axon_Behaviour_Gamescene::Axon_Behaviour_Gamescene(Axon_Brain *pxBrain)
    : Axon_Behaviour(5), m_pxBrain(pxBrain)
{
    m_pxOwnerPhyObj = Asura_ServerEntity_PhysicalObject::FindEntity(pxBrain->m_uOwnerGuid);
    m_eGamesceneState = AXON_GAMESCENE_STATE_UNSET;
    m_fUpdateTimeSlice = 0.0f;
    m_pxCurrentNavWidget = 0;
    m_pxCurrentGamesceneBaseData = 0;
    m_uGamesceneBehaviourFlags = 0;
    m_fTimer = 0.0f;
    m_fProportionAlongTransitionLink = 0.0f;
    m_fTimeOnLink = 0.0f;
    m_fDistanceAlongLink = 0.0f;
    m_fTimeOnThisNavWidget = 0.0f;
    m_fTransitionSectionLength = 0.0f;
    m_fLastYPosition = 0.0f;
    m_xOldPosition = Asura_Maths::ZeroVector3;
    m_uLinkToTake = 999;
    m_uCurrentLockedNode = 999;
    m_uPendingLockedNode = 999;
    m_uMyShareEndLinkGuid = ASURA_GUID_UNREGISTERED;
    m_uCurrentPathfindTarget = 999;
    m_eAnimSequenceState = AXON_ANIM_SEQUENCE_STATE_NONE;
    m_pxCurrentAnimationTemplate = 0;
    m_fAnimSequenceStartTime = 0.0f;
    m_uSpecificDeathAnimation = 0;
    m_eCoverState = AXON_COVER_STATE_NONE;
    m_eEmergeType = AXON_COVER_EMERGE_LEFT;
    m_fCoverEmergeInterpolator = 0.0f;
    m_fCoverStateTimer = 0.0f;
    m_fFootStepSoundForAITimer = 0.0f;
    m_eRecoveryState = AXON_GAMESCENE_STATE_UNSET;
    m_xRecoveryPosition = Asura_Maths::ZeroVector3;
    m_eOrientationMode = AXON_ORIENTATION_MODE_NONE_SPECIFIED;
    m_xDesiredOrientation = Asura_Maths::IdentityMatrix3x3;
}

Axon_Behaviour_Gamescene::~Axon_Behaviour_Gamescene()
{
}

// Releases the node the owner is heading for.
inline void Axon_Behaviour_Gamescene::UnlockPendingNode()
{
    if (m_uPendingLockedNode != 999) {
        Asura_ServerNode_GamesceneNode *pxNode = Asura_ServerNode_GamesceneNode::FindEntity(m_uPendingLockedNode);
        if (pxNode)
            pxNode->SetLock(false);
        m_uPendingLockedNode = 999;
    }
}

// Releases the node the owner is at.
inline void Axon_Behaviour_Gamescene::UnlockCurrentNode()
{
    if (m_uCurrentLockedNode != 999) {
        Asura_ServerNode_GamesceneNode *pxNode = Asura_ServerNode_GamesceneNode::FindEntity(m_uCurrentLockedNode);
        if (pxNode)
            pxNode->SetLock(false);
        m_uCurrentLockedNode = 999;
    }
}

// Nothing left to do; releases its nodes and finishes.
inline void Axon_Behaviour_Gamescene::EnterState_Finished()
{
    m_bIsStopped = true;
    UnlockPendingNode();
    UnlockCurrentNode();
    m_eGamesceneState = AXON_GAMESCENE_STATE_FINISHED;
    m_bIsFinished = true;
}

// Anim template index from its unique ID, read where the ID is kept.
static inline unsigned int GetAnimTemplateIndex(const unsigned int &uAnimTemplateID)
{
    return Axon_Gamescene_AnimTemplate_System::GetIndexFromUniqueID(uAnimTemplateID);
}

// Versions 0 and 1 have no distance along the link; version 1 keeps the base behaviour's data after the gamescene's.
void Axon_Behaviour_Gamescene::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion >= 2)
        Axon_Behaviour::ReadFromChunkStream(xStream);

    if (iVersion == 2) {
        unsigned int uGamesceneState;
        xStream >> uGamesceneState;
        m_eGamesceneState = (AXON_GAMESCENE_STATE)uGamesceneState;
        unsigned int uCurrentNavWidgetGuid;
        xStream >> uCurrentNavWidgetGuid;
        if (m_eGamesceneState != AXON_GAMESCENE_STATE_UNSET) {
            m_pxCurrentNavWidget = Asura_ServerEntity_Node::FindNode(uCurrentNavWidgetGuid);
            if (m_pxCurrentNavWidget) {
                if (m_pxCurrentNavWidget->GetClassification() == AsuraEntityClass_GamesceneSpline) {
                    Asura_ServerNode_GamesceneSpline *pxGSSpline = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
                    m_pxCurrentGamesceneBaseData = pxGSSpline;
                } else {
                    Asura_ServerNode_GamesceneNode *pxGSNode = (Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget;
                    m_pxCurrentGamesceneBaseData = pxGSNode;
                }
            } else {
                m_bIsInError = true;
                EnterState_Finished();
            }
        }
        xStream >> m_uGamesceneBehaviourFlags;
        xStream >> m_fTimer;
        xStream >> m_fProportionAlongTransitionLink;
        xStream >> m_fTimeOnLink;
        xStream >> m_fDistanceAlongLink;
        xStream >> m_fTransitionSectionLength;
        xStream >> m_fLastYPosition;
        xStream >> m_fTimeOnThisNavWidget;
        for (int i = 0; i < 4; i++)
            xStream >> m_axTransitionPoints[i];
        xStream >> m_xOldPosition;
        xStream >> m_uLinkToTake;
        xStream >> m_uCurrentLockedNode;
        xStream >> m_uPendingLockedNode;
        xStream >> m_uMyShareEndLinkGuid;
        xStream >> m_uCurrentPathfindTarget;
        unsigned int uAnimSequenceState;
        xStream >> uAnimSequenceState;
        m_eAnimSequenceState = (AXON_ANIM_SEQUENCE_STATE)uAnimSequenceState;
        unsigned int uAnimTemplateID;
        xStream >> uAnimTemplateID;
        if (uAnimTemplateID != 0xffffffff) {
            unsigned int uIndex = GetAnimTemplateIndex(uAnimTemplateID);
            if (uIndex != 0xffffffff)
                m_pxCurrentAnimationTemplate = Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(uIndex);
        }
        float fAnimSequenceStartTime_Relative;
        xStream >> fAnimSequenceStartTime_Relative;
        m_fAnimSequenceStartTime =
            fAnimSequenceStartTime_Relative + Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence();
        xStream >> m_uSpecificDeathAnimation;
        unsigned int uCoverState;
        xStream >> uCoverState;
        m_eCoverState = (AXON_COVER_STATE)uCoverState;
        unsigned int uEmergeType;
        xStream >> uEmergeType;
        m_eEmergeType = (AXON_COVER_EMERGE_TYPE)uEmergeType;
        unsigned int uRecoveryState;
        xStream >> uRecoveryState;
        m_eRecoveryState = uRecoveryState;
        xStream >> m_xRecoveryPosition;
    } else if ((unsigned int)iVersion <= 1) {
        unsigned int uGamesceneState;
        xStream >> uGamesceneState;
        m_eGamesceneState = (AXON_GAMESCENE_STATE)uGamesceneState;
        unsigned int uCurrentNavWidgetGuid;
        xStream >> uCurrentNavWidgetGuid;
        if (m_eGamesceneState != AXON_GAMESCENE_STATE_UNSET) {
            m_pxCurrentNavWidget = Asura_ServerEntity_Node::FindNode(uCurrentNavWidgetGuid);
            if (m_pxCurrentNavWidget) {
                if (m_pxCurrentNavWidget->GetClassification() == AsuraEntityClass_GamesceneSpline) {
                    Asura_ServerNode_GamesceneSpline *pxGSSpline = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
                    m_pxCurrentGamesceneBaseData = pxGSSpline;
                } else {
                    Asura_ServerNode_GamesceneNode *pxGSNode = (Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget;
                    m_pxCurrentGamesceneBaseData = pxGSNode;
                }
            } else {
                m_bIsInError = true;
                EnterState_Finished();
            }
        }
        xStream >> m_uGamesceneBehaviourFlags;
        xStream >> m_fTimer;
        xStream >> m_fProportionAlongTransitionLink;
        xStream >> m_fTimeOnLink;
        xStream >> m_fTransitionSectionLength;
        xStream >> m_fLastYPosition;
        xStream >> m_fTimeOnThisNavWidget;
        for (int i = 0; i < 4; i++)
            xStream >> m_axTransitionPoints[i];
        xStream >> m_xOldPosition;
        xStream >> m_uLinkToTake;
        xStream >> m_uCurrentLockedNode;
        xStream >> m_uPendingLockedNode;
        xStream >> m_uMyShareEndLinkGuid;
        xStream >> m_uCurrentPathfindTarget;
        unsigned int uAnimSequenceState;
        xStream >> uAnimSequenceState;
        m_eAnimSequenceState = (AXON_ANIM_SEQUENCE_STATE)uAnimSequenceState;
        unsigned int uAnimTemplateID;
        xStream >> uAnimTemplateID;
        if (uAnimTemplateID != 0xffffffff) {
            unsigned int uIndex = GetAnimTemplateIndex(uAnimTemplateID);
            if (uIndex != 0xffffffff)
                m_pxCurrentAnimationTemplate = Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(uIndex);
        }
        float fAnimSequenceStartTime_Relative;
        xStream >> fAnimSequenceStartTime_Relative;
        m_fAnimSequenceStartTime =
            fAnimSequenceStartTime_Relative + Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence();
        xStream >> m_uSpecificDeathAnimation;
        unsigned int uCoverState;
        xStream >> uCoverState;
        m_eCoverState = (AXON_COVER_STATE)uCoverState;
        unsigned int uEmergeType;
        xStream >> uEmergeType;
        m_eEmergeType = (AXON_COVER_EMERGE_TYPE)uEmergeType;
        unsigned int uRecoveryState;
        xStream >> uRecoveryState;
        m_eRecoveryState = uRecoveryState;
        xStream >> m_xRecoveryPosition;
        if (iVersion == 1)
            Axon_Behaviour::ReadFromChunkStream(xStream);
    }
    m_bUpdated = false;
    SetOwnerPhysicsForGamescene();
}

void Axon_Behaviour_Gamescene::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2;
    Axon_Behaviour::WriteToChunkStream(xStream);
    xStream << (int)m_eGamesceneState;
    xStream << (m_pxCurrentNavWidget ? m_pxCurrentNavWidget->GetGuid() : 999u);
    xStream << m_uGamesceneBehaviourFlags;
    xStream << m_fTimer;
    xStream << m_fProportionAlongTransitionLink;
    xStream << m_fTimeOnLink;
    xStream << m_fDistanceAlongLink;
    xStream << m_fTransitionSectionLength;
    xStream << m_fLastYPosition;
    xStream << m_fTimeOnThisNavWidget;
    for (int i = 0; i < 4; i++)
        xStream << m_axTransitionPoints[i];
    xStream << m_xOldPosition;
    xStream << m_uLinkToTake;
    xStream << m_uCurrentLockedNode;
    xStream << m_uPendingLockedNode;
    xStream << m_uMyShareEndLinkGuid;
    xStream << m_uCurrentPathfindTarget;
    xStream << (int)m_eAnimSequenceState;
    xStream << (m_pxCurrentAnimationTemplate ? m_pxCurrentAnimationTemplate->m_uUniqueID : 0xffffffffu);
    xStream << m_fAnimSequenceStartTime - Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence();
    xStream << m_uSpecificDeathAnimation;
    xStream << (int)m_eCoverState;
    xStream << (int)m_eEmergeType;
    xStream << (int)m_eRecoveryState;
    xStream << m_xRecoveryPosition;
}

bool Axon_Behaviour_Gamescene::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case ASURA_MSG_AXON_GAMESCENE_TELEPORT_TO_NODE: {
        Asura_ServerNode_GamesceneNode *pxNode = Asura_ServerNode_GamesceneNode::FindEntity(((const Axon_Msg_Gamescene_Teleport_To_Node *)pxMessage->GetData())->m_uNodeGuid);
        if (pxNode) {
            ExitCurrentState();
            EnterState_AtNode(pxNode);
            TeleportToNode(pxNode);
        }
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_ALWAYS_STOP_AT_NODE:
        m_bAlwaysStopAtNodes = true;
        m_bLeaveNodeDueToMessage = false;
        return true;
    case ASURA_MSG_AXON_GAMESCENE_NEVER_STOP_AT_NODE:
        m_bAlwaysStopAtNodes = false;
    case ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT:
        if (m_pxCurrentNavWidget && (m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_GamesceneNode) ||
                                     m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode)))
            m_bLeaveNodeDueToMessage = true;
        return true;
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE:
        if (m_pxCurrentNavWidget && (m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_GamesceneNode) ||
                                     m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode)))
            m_bLeaveNodeDueToMessage = true;
        return true;
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE_IF_THERE: {
        if (m_pxCurrentNavWidget && (m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_GamesceneNode) ||
                                     m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode)) &&
            ((const Axon_Msg_Gamescene_Leave_Node_If_There *)pxMessage->GetData())->m_uNodeGuid == m_pxCurrentNavWidget->GetGuid())
            m_bLeaveNodeDueToMessage = true;
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_PATHFIND_TO_NODE: {
        const Axon_Msg_Gamescene_Pathfind_To_Node *pxData = (const Axon_Msg_Gamescene_Pathfind_To_Node *)pxMessage->GetData();
        unsigned int uDummy;
        if (Axon_Gamescene_AStar_System::GetNextLinkToTake(m_pxCurrentNavWidget, pxData->m_uNodeGuid, uDummy, false))
            m_uCurrentPathfindTarget = pxData->m_uNodeGuid;
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_ATTRACT_TO_NODE: {
        const Axon_Msg_Gamescene_Attract_To_Node *pxData = (const Axon_Msg_Gamescene_Attract_To_Node *)pxMessage->GetData();
        Asura_ServerNode_GamesceneNode *pxNode =
            Asura_ServerNode_GamesceneNode::FindEntity((unsigned int)pxData->m_uAttractorGuid);
        if (pxNode) {
            ExitCurrentState();
            EnterState_AttractedToNode(pxNode, 0, pxData->m_fSpeed);
        }
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_ACTOR_ATTRACT_TO_NODE: {
        const Axon_Msg_Gamescene_Actor_Attract_To_Node *pxData = (const Axon_Msg_Gamescene_Actor_Attract_To_Node *)pxMessage->GetData();
        Asura_ServerNode_GamesceneNode *pxNode =
            Asura_ServerNode_GamesceneNode::FindEntity((unsigned int)pxData->m_uNodeGuid);
        if (pxNode) {
            ExitCurrentState();
            EnterState_AttractedToNode(pxNode, 0, pxData->m_fSpeed);
        }
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE: {
        if (m_eGamesceneState != AXON_GAMESCENE_STATE_UNSET)
            return true;
        const Axon_Msg_Gamescene_Attractor_Node_Pulse *pxData = (const Axon_Msg_Gamescene_Attractor_Node_Pulse *)pxMessage->GetData();
        Asura_ServerNode_GamesceneAttractor *pxAttractor =
            (Asura_ServerNode_GamesceneAttractor *)Asura_ServerNode_GamesceneNode::FindEntity(
                (unsigned int)pxData->m_uAttractorGuid);
        bool bAlreadyAttracted = false;
        if (pxAttractor && pxAttractor->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode)) {
            bAlreadyAttracted = false;
            if (m_eGamesceneState == AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE &&
                pxAttractor->GetLockedByGuid() == m_pxBrain->GetOwnerGuid())
                bAlreadyAttracted = true;
        }
        if (pxAttractor && !bAlreadyAttracted) {
            ExitCurrentState();
            EnterState_AttractedToNode(pxAttractor, 0, pxData->m_fSpeed);
        }
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_CANCEL:
        if (m_eGamesceneState == AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE ||
            (m_eGamesceneState == AXON_GAMESCENE_STATE_AT_NODE &&
             m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode))) {
            ExitCurrentState();
            m_bIsReadyForFreeAI = true;
        }
        return true;
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI:
        ExitCurrentState();
        m_bIsReadyForFreeAI = true;
        return true;
    }
    return false;
}

bool Axon_Behaviour_Gamescene::Activate()
{
    if (m_eGamesceneState != AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE)
        SetOwnerPhysicsForGamescene();
    return true;
}

// Destroys the child behaviours, finishes and puts every member back to its starting value.
void Axon_Behaviour_Gamescene::Deactivate()
{
    Axon_Behaviour *pxBehaviour = m_pxChild;
    while (pxBehaviour) {
        Axon_Behaviour *pxNext = pxBehaviour->GetSibling();
        UnlinkChild(pxBehaviour);
        m_pxBrain->DestroyBehaviour(pxBehaviour);
        pxBehaviour = pxNext;
    }
    EnterState_Finished();
    ResetOwnerPhysicsAfterGamescene();
    ResetNPCCollisionsAfterGamescene();
    m_eGamesceneState = AXON_GAMESCENE_STATE_UNSET;
    m_pxCurrentNavWidget = 0;
    m_pxCurrentGamesceneBaseData = 0;
    m_uGamesceneBehaviourFlags = 0;
    m_fTimer = 0.0f;
    m_fProportionAlongTransitionLink = 0.0f;
    m_fTimeOnLink = 0.0f;
    m_fDistanceAlongLink = 0.0f;
    m_fTimeOnThisNavWidget = 0.0f;
    m_fTransitionSectionLength = 0.0f;
    m_fLastYPosition = 0.0f;
    m_axTransitionPoints[0] = m_axTransitionPoints[1] = m_axTransitionPoints[2] = m_axTransitionPoints[3] =
        Asura_Maths::ZeroVector3;
    m_xOldPosition = Asura_Maths::ZeroVector3;
    m_uLinkToTake = 999;
    m_uCurrentLockedNode = 999;
    m_uPendingLockedNode = 999;
    m_uMyShareEndLinkGuid = ASURA_GUID_UNREGISTERED;
    m_uCurrentPathfindTarget = 999;
    m_eAnimSequenceState = AXON_ANIM_SEQUENCE_STATE_NONE;
    m_pxCurrentAnimationTemplate = 0;
    m_fAnimSequenceStartTime = 0.0f;
    m_uSpecificDeathAnimation = 0;
    m_eCoverState = AXON_COVER_STATE_NONE;
    m_eEmergeType = AXON_COVER_EMERGE_LEFT;
    m_fCoverEmergeInterpolator = 0.0f;
    m_fCoverStateTimer = 0.0f;
    m_fFootStepSoundForAITimer = 0.0f;
    m_eRecoveryState = AXON_GAMESCENE_STATE_UNSET;
    m_xRecoveryPosition = Asura_Maths::ZeroVector3;
    m_eOrientationMode = AXON_ORIENTATION_MODE_NONE_SPECIFIED;
    m_xDesiredOrientation = Asura_Maths::IdentityMatrix3x3;
}

void Axon_Behaviour_Gamescene::Pause()
{
    ResetOwnerPhysicsAfterGamescene();
    ResetNPCCollisionsAfterGamescene();
}

void Axon_Behaviour_Gamescene::Unpause()
{
    SetOwnerPhysicsForGamescene();
    DisableNPCCollisions(m_pxCurrentGamesceneBaseData ? m_pxCurrentGamesceneBaseData->DisableActorCollisions() : false);
}

#pragma auto_inline reset
// Short ray cast from just below the position; on a hit, gives the height to the ground.
bool Axon_Behaviour_Gamescene::FollowGroundTest(const Asura_Vector_3 &xOwnerPos, float &fDistanceToIntersection,
                                                const Axon_Brain *pxBrain)
{
    Asura_LOS_InputData xLOSInput;
    Asura_Vector_3 xDirection(0.0f, 1.0f, 0.0f);
    xLOSInput.Initialise(xOwnerPos, xDirection, 999, 10.0f, false, 8);
    xLOSInput.m_xOrigin.y -= 1.0f;
    Asura_LOS_OutputData *pxLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
    if (pxLOSOutput->m_bHitEnvironment) {
        fDistanceToIntersection = pxLOSOutput->m_fDistanceToIntersection - 1.0f;
        return true;
    }
    return false;
}
#pragma auto_inline off

// Keeps the owner on the ground below, or at its last height if there's no ground.
inline void Axon_Behaviour_Gamescene::HandleFollowGround()
{
    Asura_Vector_3 xPosition;
    GetOwnerPosition(xPosition);
    float fHeight;
    if (FollowGroundTest(xPosition, fHeight, m_pxBrain))
        xPosition.y = xPosition.y + fHeight - 0.01f;
    else if (1.0e30f != m_fLastYPosition)
        xPosition.y = m_fLastYPosition;
    SetOwnerPosition(xPosition, true);
}

void Axon_Behaviour_Gamescene::PerFrameUpdate(const float fTimeslice)
{
    Asura_Vector_3 xPosition;
    if (m_bIsFinished || m_bIsInError)
        return;
    if (!m_bUpdated) {
        if (m_pxCurrentNavWidget && (unsigned int)(m_eAnimSequenceState - AXON_ANIM_SEQUENCE_STATE_ONLINE_PAUSE) <= 2)
            InformActorOfSequenceStart();
        switch (m_eCoverState) {
        case AXON_COVER_STATE_OUT:
        case AXON_COVER_STATE_HIDE:
            EnterCoverState(AXON_COVER_STATE_OUT);
            break;
        case AXON_COVER_STATE_REST:
        case AXON_COVER_STATE_IN:
            EnterCoverState(AXON_COVER_STATE_IN);
            break;
        }
        m_bUpdated = true;
    }
    if (m_bIsReadyForFreeAI) {
        if (TeleportToValidDynamicsPosition())
            m_bIsFinished = true;
        else
            m_bIsInError = true;
        return;
    }
    m_fUpdateTimeSlice = fTimeslice;
    m_eOrientationMode = AXON_ORIENTATION_MODE_NONE_SPECIFIED;
    CalculateDesiredOrientation();
    switch (m_eGamesceneState) {
    case AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE:
        UpdateState_AttractedToNode();
        break;
    case AXON_GAMESCENE_STATE_AT_NODE:
        UpdateState_AtNode();
        break;
    case AXON_GAMESCENE_STATE_ON_LINK:
        UpdateState_OnLink();
        break;
    case AXON_GAMESCENE_STATE_LINK_TO_LINK_TRANSITION:
        UpdateState_LinkToLinkTransition();
        break;
    case AXON_GAMESCENE_STATE_RECOVER_POSITION:
        UpdateState_RecoverPosition();
        break;
    }
    m_fTimeOnThisNavWidget += fTimeslice;
    if (m_eGamesceneState != AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE)
        SetOwnerOrientation(m_xDesiredOrientation, m_eOrientationMode);
    GetOwnerPosition(xPosition);
    m_fLastYPosition = xPosition.y;
}

void Axon_Behaviour_Gamescene::SetOwnerPhysicsForGamescene()
{
    if (m_pxOwnerPhyObj && m_pxOwnerPhyObj->m_pxDynamicObject)
        m_pxOwnerPhyObj->m_pxDynamicObject->ChangeType(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
}

void Axon_Behaviour_Gamescene::ResetOwnerPhysicsAfterGamescene()
{
    if (m_pxOwnerPhyObj && m_pxOwnerPhyObj->m_pxDynamicObject)
        m_pxOwnerPhyObj->m_pxDynamicObject->ChangeType(ASURA_PHYSICS_OBJECT_ACTOR);
}

void Axon_Behaviour_Gamescene::GetOwnerPosition(Asura_Vector_3 &xPosition) const
{
    if (m_pxOwnerPhyObj)
        xPosition = *m_pxOwnerPhyObj->GetPosition();
}

// Moves the owner. With the test on, only if a movement query of its box finds the whole move clear.
bool Axon_Behaviour_Gamescene::SetOwnerPosition(const Asura_Vector_3 &xPosition, bool bShouldTestForCollisions)
{
    if (!m_pxOwnerPhyObj)
        return false;
    bool bClose = PSVECSquareDistance((const Vec *)&xPosition, (const Vec *)m_pxOwnerPhyObj->GetPosition()) < 1.0e-6f;
    if (bClose)
        bShouldTestForCollisions = false;
    bool bShouldSetPosition = true;
    if (bShouldTestForCollisions) {
        if (!m_pxOwnerPhyObj->GetBB())
            return true;
        Asura_AVector3 xCurrentPosition;
        xCurrentPosition = *m_pxOwnerPhyObj->GetPosition();
        Asura_AVector3 xTargetPosition;
        xTargetPosition = xPosition;
        Asura_AVector3 xDisplacement = xTargetPosition - xCurrentPosition;
        Asura_AMatrix3x3 xOurOrientation(*m_pxOwnerPhyObj->GetOrientation());
        Asura_OBB xOurOBB(*m_pxOwnerPhyObj->GetBB(), xOurOrientation);
        Asura_Physics_MovementQuery xMovementQuery(xCurrentPosition, xDisplacement, xOurOBB,
                                                   Asura_Physics_MovementQuery::ASURA_PMQCP_OBB, 0xffff,
                                                   true, true, true, true, false, false, 0xffffffff, 0xffffffff);
        xMovementQuery.SetHandleToIgnore(m_pxOwnerPhyObj->GetPhysicsObjectHandle());
        Asura_Physics_MovementQuery_Results xResults(xMovementQuery);
        bShouldSetPosition = xResults.GetAllowedDisplacement().ApproximatelyEquals(xDisplacement, 1.0e-6f);
    }
    if (bShouldSetPosition) {
        m_pxOwnerPhyObj->SetPosition(xPosition);
        return true;
    }
    return false;
}

void Axon_Behaviour_Gamescene::GetOwnerOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    if (m_pxOwnerPhyObj)
        xOrientation = *m_pxOwnerPhyObj->GetOrientation();
}

void Axon_Behaviour_Gamescene::SetOwnerOrientation(const Asura_Matrix_3x3 &xOrientation, const unsigned int uFlags)
{
    if (m_pxOwnerPhyObj)
        m_pxOwnerPhyObj->SetOrientation(xOrientation);
}

// Velocity of the owner's anim, or zero.
void Axon_Behaviour_Gamescene::GetOwnerAnimationVelocity(Asura_Vector_3 &xVelocity) const
{
    xVelocity.x = xVelocity.y = xVelocity.z = 0.0f;
    Asura_ClientEntity_PhysicalObject *pxClient = Asura_ClientEntity_PhysicalObject::FindEntity(m_pxBrain->m_uOwnerGuid);
    if (pxClient) {
        Asura_Animation *pxAnimation = pxClient->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation)
            pxAnimation->GetVelocity(xVelocity);
    }
}

float Axon_Behaviour_Gamescene::GetDistanceToActor(const unsigned int uGuid)
{
    Asura_ServerEntity_PhysicalObject *pxActor = Asura_ServerEntity_PhysicalObject::FindEntity(uGuid);
    if (m_pxOwnerPhyObj && pxActor)
        return (*m_pxOwnerPhyObj->GetPosition() - *pxActor->GetPosition()).Magnitude();
    return 1.0e30f;
}

// Waits for the get-to child to arrive (or fail). An attractor link with its exit conditions met ends the gamescene.
void Axon_Behaviour_Gamescene::UpdateState_AttractedToNode()
{
    if (!m_pxChild->m_bIsFinished) {
        Asura_ServerNode_GamesceneSpline *pxLink = Asura_ServerNode_GamesceneSpline::FindEntity(m_uLinkToTake);
        if (pxLink) {
            Asura_Gamescene_Node_Base *pxLinkBaseData = pxLink;
            Asura_Gamescene_Node_Base *pxOldBaseData = m_pxCurrentGamesceneBaseData;
            m_pxCurrentGamesceneBaseData = pxLinkBaseData;
            UpdateExitConditions();
            m_pxCurrentGamesceneBaseData = pxOldBaseData;
            if (m_bExitConditionsSatisfied && pxLink->GetCompleteBehaviourOnDeparture()) {
                ExitCurrentState();
                m_bIsReadyForFreeAI = true;
                return;
            }
        }
    }
    if (m_pxChild->m_bIsInError || m_pxChild->m_bIsFinished) {
        ExitState_AttractedToNode();
        if (!m_bIsInError)
            EnterState_AtNode(Asura_ServerNode_GamesceneNode::FindEntity(m_uCurrentLockedNode));
    }
}

// Holds the target node so no other actor takes it.
inline void Axon_Behaviour_Gamescene::LockPendingNode(Asura_ServerNode_GamesceneNode *pxNode)
{
    UnlockPendingNode();
    m_uPendingLockedNode = pxNode->GetGuid();
    pxNode->SetLock(true);
}

// A convoy link keeps no node; any other link holds its target node.
inline void Axon_Behaviour_Gamescene::LinkChosen(Asura_ServerNode_GamesceneSpline *pxLink)
{
    m_bIsInConvoy = pxLink->IsConvoyLink();
    if (m_bIsInConvoy)
        UnlockPendingNode();
    else
        LockPendingNode(Asura_ServerNode_GamesceneNode::FindEntity(pxLink->GetTargetGuid()));
}

// Leaves the node when (told to, exit conditions met, or pathfinding) and a link is free.
inline bool Axon_Behaviour_Gamescene::NeedToExitNode(Asura_ServerNode_GamesceneSpline *&pxLink)
{
    if (m_bNodeDeparturePending)
        return false;
    if (m_bLeaveNodeDueToMessage || m_bExitConditionsSatisfied || m_uCurrentPathfindTarget != 999) {
        pxLink = ChooseLink();
        if (pxLink)
            return true;
    }
    return false;
}

// Plays the animation sequence once its pause has passed.
inline void Axon_Behaviour_Gamescene::UpdateAnimSequences()
{
    switch (m_eAnimSequenceState) {
    case AXON_ANIM_SEQUENCE_STATE_ONLINE_PAUSE:
        if (m_fAnimSequenceStartTime >= Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence()) {
            AXON_ANIM_SEQUENCE_STATE eState = AXON_ANIM_SEQUENCE_STATE_PLAYING;
            if (m_pxCurrentAnimationTemplate->m_uTemplateType == 2)
                eState = AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK;
            m_eAnimSequenceState = eState;
        }
        break;
    case AXON_ANIM_SEQUENCE_STATE_PLAYING:
    case AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK:
        UpdateAnimState_Playing();
        break;
    }
}

// The owner faces the node's orientation.
inline void Axon_Behaviour_Gamescene::SetFullOrientation(const Asura_Euler_3 &xEuler)
{
    if (m_eOrientationMode <= AXON_ORIENTATION_MODE_USE_FULL_ORIENTATION) {
        m_eOrientationMode = AXON_ORIENTATION_MODE_USE_FULL_ORIENTATION;
        xEuler.ToMatrix(m_xDesiredOrientation);
    }
}

// Tells the actor which anim sequence to play; an empty one stops it.
inline void Axon_Behaviour_Gamescene::SendAnimationSequenceData(const Axon_Gamescene_AnimSequenceData &xSequenceData) const
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ANIM_SEQUENCE,
                                                            sizeof(Axon_Gamescene_AnimSequenceData), 0, &xSequenceData);
    if (pxMessage) {
        pxMessage->From = m_pxBrain->m_uOwnerGuid;
        pxMessage->To = m_pxBrain->m_uOwnerGuid;
        Asura_Network::Send(pxMessage, true, true);
    }
}

inline void Axon_Behaviour_Gamescene::EnterAnimState_None()
{
    InformActorOfSequenceEnd();
    m_eAnimSequenceState = AXON_ANIM_SEQUENCE_STATE_NONE;
}

// Leaving the node: releases the node and an attractor's lock.
inline void Axon_Behaviour_Gamescene::ExitState_AtNode()
{
    m_eGamesceneState = NUM_AXON_GAMESCENE_STATE;
    m_bNodeDeparturePending = false;
    m_fTimeOnLink = 0.0f;
    m_fDistanceAlongLink = 0.0f;
    ((Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget)->ExitNode();
    UnlockCurrentNode();
    if (m_pxCurrentNavWidget->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode)) {
        Asura_ServerNode_GamesceneAttractor *pxAttractor = (Asura_ServerNode_GamesceneAttractor *)m_pxCurrentNavWidget;
        if (pxAttractor->IsAttractorLockedBy(m_pxBrain->m_uOwnerGuid))
            pxAttractor->SetAttractorLockedByGuid(999);
    }
}

// The owner sets off along a link.
inline void Axon_Behaviour_Gamescene::EnterState_OnLink(Asura_ServerNode_GamesceneSpline *pxLink)
{
    if (pxLink) {
        m_bIsStopped = false;
        if (pxLink->m_bShareStart) {
            m_uMyShareEndLinkGuid = pxLink->m_uShareEndLink;
            if (pxLink->m_bShareEnd)
                m_uMyShareEndLinkGuid = ASURA_GUID_UNREGISTERED;
        }
        HandleNavWidgetEntry(pxLink);
        m_uLinkToTake = 999;
        m_eGamesceneState = AXON_GAMESCENE_STATE_ON_LINK;
    }
}

void Axon_Behaviour_Gamescene::UpdateState_AtNode()
{
    Asura_ServerNode_GamesceneNode *pxGamesceneNode = (Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget;
    Asura_Vector_3 xPosition;
    GetOwnerPosition(xPosition);
    xPosition.x = pxGamesceneNode->m_xPosition.x;
    if (!m_bFollowGround)
        xPosition.y = pxGamesceneNode->m_xPosition.y;
    xPosition.z = pxGamesceneNode->m_xPosition.z;
    SetOwnerPosition(xPosition, !pxGamesceneNode->DontTestDynamicsPosition());
    UpdateAnimSequences();
    UpdateSpecialActions();
    UpdateExitConditions();
    SetFullOrientation(pxGamesceneNode->m_xOrientation);

    Asura_ServerNode_GamesceneSpline *pxLink = 0;
    if (NeedToExitNode(pxLink)) {
        m_bNodeDeparturePending = true;
        m_uLinkToTake = pxLink->GetGuid();
        LinkChosen(pxLink);
    }
    UpdateCover(xPosition);
    if (m_bNodeDeparturePending && m_eCoverState == AXON_COVER_STATE_NONE) {
        ExitState_AtNode();
        if (!pxLink)
            pxLink = Asura_ServerNode_GamesceneSpline::FindEntity(m_uLinkToTake);
        if (pxLink->GetLength() < 0.1f) {
            EnterState_AtNode(Asura_ServerNode_GamesceneNode::FindEntity(pxLink->GetTargetGuid()));
        } else if (pxLink->ShouldUsePathFinding()) {
            EnterState_AttractedToNode(Asura_ServerNode_GamesceneNode::FindEntity(pxLink->GetTargetGuid()), pxLink, 1.0f);
        } else {
            EnterState_OnLink(pxLink);
        }
    }
    if (m_bFollowGround && !m_bAlreadyGotGroundHeightForThisNode) {
        HandleFollowGround();
        m_bAlreadyGotGroundHeightForThisNode = true;
    }
    if (m_bNeedToEnterGamesceneRecovery) {
        if ((unsigned int)(m_eGamesceneState - AXON_GAMESCENE_STATE_AT_NODE) <= 2)
            EnterState_RecoverPosition();
    } else if (m_bLeaveNodeDueToMessage || m_bExitConditionsSatisfied) {
        Asura_Gamescene_Node_Base *pxBaseData = pxGamesceneNode;
        if (pxBaseData->GetCompleteBehaviourOnDeparture() && m_eCoverState == AXON_COVER_STATE_NONE) {
            ExitState_AtNode();
            EnterAnimState_None();
            m_bIsReadyForFreeAI = true;
        }
    }
}

// The owner leaves the link it is on.
inline void Axon_Behaviour_Gamescene::ExitState_OnLink()
{
    m_fTimeOnLink = 0.0f;
    m_fDistanceAlongLink = 0.0f;
    m_eGamesceneState = NUM_AXON_GAMESCENE_STATE;
}

// End of one link onto the next, through four transition points.
inline void Axon_Behaviour_Gamescene::EnterState_LinkToLinkTransition(Asura_ServerNode_GamesceneSpline *pxOldLink,
                                                                     Asura_ServerNode_GamesceneSpline *pxNewLink)
{
    pxOldLink->GetPreviousTrackPointPos(m_axTransitionPoints[0], 0.0f);
    GetOwnerPosition(m_axTransitionPoints[1]);
    pxNewLink->GetTransitionPoints(m_axTransitionPoints[2], m_axTransitionPoints[3]);
    m_fTransitionSectionLength = LengthOfTrackSection(m_axTransitionPoints, 0);
    m_bIsStopped = false;
    if (pxNewLink->m_bShareStart) {
        m_uMyShareEndLinkGuid = pxNewLink->m_uShareEndLink;
        if (pxNewLink->m_bShareEnd)
            m_uMyShareEndLinkGuid = ASURA_GUID_UNREGISTERED;
    }
    HandleNavWidgetEntry(pxNewLink);
    m_fTimeOnLink = 0.0f;
    m_fDistanceAlongLink = 0.0f;
    m_fTimeOnThisNavWidget = 0.0f;
    m_eGamesceneState = AXON_GAMESCENE_STATE_LINK_TO_LINK_TRANSITION;
    m_fProportionAlongTransitionLink = 0.0f;
}

// Can switch links when this one can no longer be taken, its exit conditions are met, or the owner is pathfinding.
inline bool Axon_Behaviour_Gamescene::NeedToExitLink(Asura_ServerNode_GamesceneSpline *&pxNewLink)
{
    Asura_ServerNode_GamesceneSpline *pxLink = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
    if (pxLink->GetNumberOfSplines() == 0)
        return false;
    if (!IsLinkAcceptable(pxLink) || m_bExitConditionsSatisfied || m_uCurrentPathfindTarget != 999) {
        pxNewLink = ChooseLink();
        if (!pxNewLink)
            return false;
        UnlockPendingNode();
        LinkChosen(pxNewLink);
        return true;
    }
    return false;
}

void Axon_Behaviour_Gamescene::UpdateState_OnLink()
{
    UpdateExitConditions();
    Asura_ServerNode_GamesceneSpline *pxNewLink = 0;
    if (NeedToExitLink(pxNewLink)) {
        ExitState_OnLink();
        EnterState_LinkToLinkTransition((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget, pxNewLink);
    }
    UpdateMovement();
    if (m_bFollowGround)
        HandleFollowGround();
    UpdateAnimSequences();
    if (m_bNeedToEnterGamesceneRecovery) {
        if ((unsigned int)(m_eGamesceneState - AXON_GAMESCENE_STATE_AT_NODE) <= 2)
            EnterState_RecoverPosition();
    } else if (m_bExitConditionsSatisfied && m_pxCurrentGamesceneBaseData->GetCompleteBehaviourOnDeparture()) {
        ExitCurrentState();
        m_bIsReadyForFreeAI = true;
    }
}

// Moves the owner between two links.
inline void Axon_Behaviour_Gamescene::UpdateState_LinkToLinkTransition()
{
    UpdateMovement();
    if (m_bFollowGround)
        HandleFollowGround();
    if (m_bNeedToEnterGamesceneRecovery && (unsigned int)(m_eGamesceneState - AXON_GAMESCENE_STATE_AT_NODE) <= 2)
        EnterState_RecoverPosition();
}

// Walks back to the recovery position. Risen too far above it -> the owner goes back to the free AI.
inline void Axon_Behaviour_Gamescene::UpdateState_RecoverPosition()
{
    if (CanUpdateMovement()) {
        Asura_Vector_3 xPosition;
        GetOwnerPosition(xPosition);
        if (xPosition.y - m_xRecoveryPosition.y > 0.8f) {
            ExitCurrentState();
            m_bIsReadyForFreeAI = true;
        } else {
            UpdateMovement();
        }
    }
}

// Pushed off its route; walks back to where it was.
inline void Axon_Behaviour_Gamescene::EnterState_RecoverPosition()
{
    GetOwnerPosition(m_xRecoveryPosition);
    m_eRecoveryState = m_eGamesceneState;
    m_eGamesceneState = AXON_GAMESCENE_STATE_RECOVER_POSITION;
}

// Holds the node and hands the owner to a get-to child behaviour that takes it there (via the link, if any).
// No child -> the gamescene ends in error.
void Axon_Behaviour_Gamescene::EnterState_AttractedToNode(Asura_ServerNode_GamesceneNode *pxNode,
                                                          Asura_ServerNode_GamesceneSpline *pxLink, float fSpeed)
{
    m_bLeaveNodeDueToMessage = false;
    m_bExitConditionsSatisfied = false;
    m_bPerformedSpecialAction = false;
    m_bIsStopped = false;
    LockCurrentNode(pxNode);
    if (pxNode->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode))
        ((Asura_ServerNode_GamesceneAttractor *)pxNode)->SetAttractorLockedByGuid(m_pxBrain->m_uOwnerGuid);
    m_eGamesceneState = AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE;
    GetToBehaviourParams xGTBParams;
    xGTBParams.m_eContents = GetToBehaviourParams::NONE;
    xGTBParams.m_pxLink = 0;
    xGTBParams.m_fSpeed = 1.0f;
    xGTBParams.m_pxNode = pxNode;
    if (pxLink) {
        xGTBParams.m_eContents = GetToBehaviourParams::NODE_AND_LINK;
        xGTBParams.m_pxLink = pxLink;
        xGTBParams.m_fSpeed = pxLink->GetFinalSpeed();
    } else {
        xGTBParams.m_eContents = GetToBehaviourParams::NODE_ONLY;
        xGTBParams.m_pxLink = 0;
        xGTBParams.m_fSpeed = fSpeed;
    }
    Axon_Behaviour *pxBehaviour = CreateGetToBehaviour(xGTBParams);
    bool bIsOk = true;
    if (m_bActivateCalled && pxBehaviour) {
        bIsOk = pxBehaviour->DoActivate();
        if (!bIsOk)
            pxBehaviour->DoDeactivate();
    }
    if (!pxBehaviour || !bIsOk) {
        DestroyGetToBehaviour(pxBehaviour);
        EnterState_Finished();
        m_bIsInError = true;
    } else {
        LinkChild(pxBehaviour);
    }
    ResetOwnerPhysicsAfterGamescene();
}

inline void Axon_Behaviour_Gamescene::LockCurrentNode(Asura_ServerNode_GamesceneNode *pxNode)
{
    UnlockCurrentNode();
    pxNode->SetLock(true);
    m_uCurrentLockedNode = pxNode->GetGuid();
}

// True if the current node has no link the owner can take.
inline bool Axon_Behaviour_Gamescene::NoLinksAvailable()
{
    for (unsigned int i = 0; i < m_pxCurrentNavWidget->GetNumberOfSplines(); i++) {
        Asura_ServerNode_GamesceneSpline *pxLink =
            Asura_ServerNode_GamesceneSpline::FindEntity(m_pxCurrentNavWidget->m_puSplines[i]);
        if (pxLink && IsLinkAcceptable(pxLink))
            return false;
    }
    return true;
}

// Node arrival: hold it, then stop for the node's wait time or carry straight on along a link.
void Axon_Behaviour_Gamescene::EnterState_AtNode(Asura_ServerNode_GamesceneNode *pxNode)
{
    HandleNavWidgetEntry(pxNode);
    if (!m_bIsInConvoy) {
        UnlockPendingNode();
        LockCurrentNode(pxNode);
    }
    m_eGamesceneState = AXON_GAMESCENE_STATE_AT_NODE;
    m_bAlreadyGotGroundHeightForThisNode = false;
    bool bStopHere = false;
    pxNode->EnterNode(m_pxBrain->m_uOwnerGuid);
    Asura_Vector_3 xShoveDirection;
    pxNode->GetShoveDirection(xShoveDirection);
    if (m_eGamesceneState != AXON_GAMESCENE_STATE_AT_NODE)
        return;

    Asura_ServerNode_GamesceneSpline *pxLink = 0;
    m_fTimer += m_fUpdateTimeSlice;
    UpdateExitConditions();
    if ((pxNode->GetStopHere() && !pxNode->NeverStopHere()) || m_bAlwaysStopAtNodes) {
        if (!NeedToExitNode(pxLink))
            bStopHere = true;
    }
    if (bStopHere) {
        m_bIsStopped = true;
        m_fTimer = Asura_Random::GetFloat(pxNode->GetMinExitWaitTime(), pxNode->GetMaxExitWaitTime());
        Asura_Vector_3 xPosition;
        GetOwnerPosition(xPosition);
        xPosition.x = pxNode->m_xPosition.x;
        if (!m_bFollowGround)
            xPosition.y = pxNode->m_xPosition.y;
        xPosition.z = pxNode->m_xPosition.z;
        SetOwnerPosition(xPosition, !pxNode->DontTestDynamicsPosition());
    } else if (NoLinksAvailable()) {
        m_bExitConditionsSatisfied = true;
        m_bIsStopped = true;
    } else {
        if (!pxLink)
            pxLink = ChooseLink();
        if (pxLink) {
            LinkChosen(pxLink);
            m_uLinkToTake = pxLink->GetGuid();
            ExitState_AtNode();
            if (pxLink->ShouldUsePathFinding())
                EnterState_AttractedToNode(Asura_ServerNode_GamesceneNode::FindEntity(pxLink->GetTargetGuid()), pxLink,
                                           1.0f);
            else
                EnterState_OnLink(pxLink);
        }
    }
}

// Leaving a link-to-link transition keeps how far into the new link the owner already is.
inline void Axon_Behaviour_Gamescene::ExitState_LinkToLinkTransition()
{
    m_fTimeOnLink = ((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget)->GetTransitionEntryTime();
    m_fDistanceAlongLink = 0.0f;
    m_eGamesceneState = NUM_AXON_GAMESCENE_STATE;
}

inline void Axon_Behaviour_Gamescene::ExitState_RecoverPosition()
{
    m_bNeedToEnterGamesceneRecovery = false;
    m_eGamesceneState = (AXON_GAMESCENE_STATE)m_eRecoveryState;
}

void Axon_Behaviour_Gamescene::ExitCurrentState()
{
    switch (m_eGamesceneState) {
    case AXON_GAMESCENE_STATE_ATTRACTED_TO_NODE:
        ExitState_AttractedToNode();
        break;
    case AXON_GAMESCENE_STATE_AT_NODE:
        ExitState_AtNode();
        EnterAnimState_None();
        break;
    case AXON_GAMESCENE_STATE_ON_LINK:
        ExitState_OnLink();
        EnterAnimState_None();
        break;
    case AXON_GAMESCENE_STATE_LINK_TO_LINK_TRANSITION:
        ExitState_LinkToLinkTransition();
        break;
    case AXON_GAMESCENE_STATE_RECOVER_POSITION:
        ExitState_RecoverPosition();
        break;
    }
}

// The owner faces the way it is facing now.
inline void Axon_Behaviour_Gamescene::SetFullOrientation(const Asura_Quat &xQuat)
{
    if (m_eOrientationMode <= AXON_ORIENTATION_MODE_USE_FULL_ORIENTATION) {
        m_eOrientationMode = AXON_ORIENTATION_MODE_USE_FULL_ORIENTATION;
        xQuat.ToMatrix(m_xDesiredOrientation);
    }
}

// Get-to child arrived (or failed): tell an attractor, destroy the child. A failed child or no node ends the
// gamescene.
void Axon_Behaviour_Gamescene::ExitState_AttractedToNode()
{
    SetOwnerPhysicsForGamescene();
    if (m_pxOwnerPhyObj) {
        Asura_Quat xQuat(*m_pxOwnerPhyObj->GetOrientation());
        SetFullOrientation(xQuat);
    }
    Asura_ServerNode_GamesceneNode *pxNode = Asura_ServerNode_GamesceneNode::FindEntity(m_uCurrentLockedNode);
    if (!pxNode) {
        m_bIsInError = true;
        EnterState_Finished();
        return;
    }
    if (pxNode->IsBaseOrDerivativeOf(AsuraEntityClass_AttractorNode)) {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_ARRIVED, 0, 0, 0);
        if (pxMessage) {
            pxMessage->To = m_uCurrentLockedNode;
            pxMessage->From = m_pxBrain->m_uOwnerGuid;
            Asura_Network::Send(pxMessage, true, true);
        }
    }
    Axon_Behaviour *pxBehaviour = m_pxChild;
    if (!pxBehaviour) {
        m_bIsInError = true;
        EnterState_Finished();
        return;
    }
    bool bFailed = pxBehaviour->m_bIsInError;
    UnlinkChild(pxBehaviour);
    pxBehaviour->DoDeactivate();
    DestroyGetToBehaviour(pxBehaviour);
    if (bFailed) {
        m_bIsInError = true;
        EnterState_Finished();
    }
}

// Pathfinding -> the A* link. Otherwise a random acceptable link, preferring a shared-end or flee link.
Asura_ServerNode_GamesceneSpline *Axon_Behaviour_Gamescene::ChooseLink()
{
    unsigned int uAvailability = 0;
    unsigned int uNumberLinksAvailable = 0;
    unsigned int uPathfindLink = 999;
    if (m_uCurrentPathfindTarget != 999) {
        const unsigned int &uTarget = m_uCurrentPathfindTarget;
        if (!Axon_Gamescene_AStar_System::GetNextLinkToTake(m_pxCurrentNavWidget, uTarget, uPathfindLink,
                                                            false)) {
            m_uCurrentPathfindTarget = 999;
            return 0;
        }
        Asura_ServerNode_GamesceneSpline *pxLink = Asura_ServerNode_GamesceneSpline::FindEntity((unsigned int)uPathfindLink);
        if (pxLink && IsLinkAcceptable(pxLink))
            return pxLink;
        return 0;
    }
    unsigned int uGuid = ASURA_GUID_UNREGISTERED;
    for (unsigned int i = 0; i < m_pxCurrentNavWidget->GetNumberOfSplines(); i++) {
        Asura_ServerNode_GamesceneSpline *pxLink =
            Asura_ServerNode_GamesceneSpline::FindEntity(m_pxCurrentNavWidget->m_puSplines[i]);
        if (pxLink && IsLinkAcceptable(pxLink)) {
            if (pxLink->m_bShareEnd || pxLink->IsFleeLink())
                uGuid = pxLink->GetGuid();
            uNumberLinksAvailable++;
            uAvailability |= 1 << i;
        }
    }
    if (uNumberLinksAvailable == 0)
        return 0;
    if (uGuid == ASURA_GUID_UNREGISTERED) {
        int iChoice = Asura_Random::GetIntU() % uNumberLinksAvailable;
        int iCount = 0;
        for (unsigned int i = 0; i < m_pxCurrentNavWidget->GetNumberOfSplines(); i++) {
            if (uAvailability & (1 << i)) {
                if (iChoice == iCount) {
                    uGuid = m_pxCurrentNavWidget->m_puSplines[i];
                    break;
                }
                iCount++;
            }
        }
    }
    return Asura_ServerNode_GamesceneSpline::FindEntity(uGuid);
}

// Takeable link: enabled and active, target node free (or ours), a shared end ours, and a flee link wanted.
inline bool Axon_Behaviour_Gamescene::IsLinkAcceptable(const Asura_ServerNode_GamesceneSpline *pxLink) const
{
    if (pxLink->m_bLinkDisabled || !pxLink->IsActive())
        return false;
    Asura_ServerNode_GamesceneNode *pxTargetNode = Asura_ServerNode_GamesceneNode::FindEntity(pxLink->GetTargetGuid());
    if (pxTargetNode->IsLocked() && m_uPendingLockedNode != pxTargetNode->GetGuid())
        return false;
    if (pxLink->m_bShareEnd && m_uMyShareEndLinkGuid != pxLink->GetGuid())
        return false;
    if (pxLink->IsFleeLink() && !ShouldReEnterCover())
        return false;
    return true;
}

// Sets the exit flag once the current node's or link's exit condition holds.
void Axon_Behaviour_Gamescene::UpdateExitConditions()
{
    if (m_bExitConditionsSatisfied)
        return;
    switch (m_pxCurrentGamesceneBaseData->GetExitConditions()) {
    case 4:
        m_fTimer -= m_fUpdateTimeSlice;
        if (m_fTimer <= 0.0f)
            m_bExitConditionsSatisfied = true;
        break;
    case 1:
        if (HasBeenAlerted())
            m_bExitConditionsSatisfied = true;
        break;
    case 5:
        if (HasSpottedEnemy())
            m_bExitConditionsSatisfied = true;
        break;
    case 6:
        if (HasSpottedAlly())
            m_bExitConditionsSatisfied = true;
        break;
    case 7:
        if (m_pxCurrentGamesceneBaseData->GetRangeActorGuid() != 999 &&
            HasSpottedSpecificGuid(m_pxCurrentGamesceneBaseData->GetRangeActorGuid()))
            m_bExitConditionsSatisfied = true;
        break;
    case 2:
        if (m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_FINISHED)
            m_bExitConditionsSatisfied = true;
        break;
    case 3:
        if (m_pxCurrentGamesceneBaseData->GetRangeActorGuid() != 999 &&
            GetDistanceToActor(m_pxCurrentGamesceneBaseData->GetRangeActorGuid()) <
                m_pxCurrentGamesceneBaseData->GetRangeFromActor())
            m_bExitConditionsSatisfied = true;
        break;
    }
}

void Axon_Behaviour_Gamescene::UpdateSpecialActions()
{
    if (!m_bPerformedSpecialAction) {
        unsigned int uSpecialAction = m_pxCurrentGamesceneBaseData->GetSpecialAction();
        if (uSpecialAction != 0)
            return;
        return;
    }
}

// Paused while the link's pause condition holds; always paused if the owner can't move.
void Axon_Behaviour_Gamescene::UpdatePauseStatus()
{
    Asura_ServerNode_GamesceneSpline *pxCurrentLink = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
    switch (pxCurrentLink->GetPauseCondition()) {
    case 0:
        m_bPausedOnLink = false;
        break;
    case 1:
        m_bPausedOnLink = HasBeenAlerted();
        break;
    case 2:
        m_bPausedOnLink = HasSpottedEnemy();
        break;
    case 3:
        if (pxCurrentLink->GetPauseRangeActorGuid() != 999 &&
            GetDistanceToActor(pxCurrentLink->GetPauseRangeActorGuid()) < pxCurrentLink->GetPauseRangeFromActor())
            m_bPausedOnLink = true;
        break;
    }
    if (!CanUpdateMovement())
        m_bPausedOnLink = true;
}

#pragma auto_inline reset
bool Axon_Behaviour_Gamescene::IsStopped() const
{
    return m_bIsStopped || m_bPausedOnLink || m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_ONLINE_PAUSE;
}
#pragma auto_inline off

// Internet game: the node's sequence is held back half a second so every machine starts it together.
inline void Axon_Behaviour_Gamescene::EnterAnimState_OnlinePause(Axon_Gamescene_AnimTemplate *pxTemplate)
{
    m_eAnimSequenceState = AXON_ANIM_SEQUENCE_STATE_ONLINE_PAUSE;
    m_fAnimSequenceStartTime = Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence() + 0.5f;
    m_pxCurrentAnimationTemplate = pxTemplate;
    InformActorOfSequenceStart();
}

inline void Axon_Behaviour_Gamescene::EnterAnimState_Playing(Axon_Gamescene_AnimTemplate *pxTemplate)
{
    m_pxCurrentAnimationTemplate = pxTemplate;
    AXON_ANIM_SEQUENCE_STATE eState = AXON_ANIM_SEQUENCE_STATE_PLAYING;
    if (pxTemplate->m_uTemplateType == 2)
        eState = AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK;
    m_eAnimSequenceState = eState;
    m_fAnimSequenceStartTime = Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence();
    InformActorOfSequenceStart();
}

// On reaching a node or link: take the widget's settings (follow ground, wait time, crouching, collisions) and start
// its anim sequence.
void Axon_Behaviour_Gamescene::HandleNavWidgetEntry(Asura_ServerEntity_Node *pxNavWidget)
{
    Asura_ServerNode_GamesceneSpline *pxGSSpline = (Asura_ServerNode_GamesceneSpline *)pxNavWidget;
    Asura_ServerNode_GamesceneNode *pxGSNode = (Asura_ServerNode_GamesceneNode *)pxGSSpline;
    m_pxCurrentNavWidget = pxNavWidget;
    m_bLeaveNodeDueToMessage = false;
    m_bExitConditionsSatisfied = false;
    m_bPerformedSpecialAction = false;
    if (pxNavWidget->GetClassification() == AsuraEntityClass_GamesceneSpline)
        m_pxCurrentGamesceneBaseData = pxGSSpline;
    else
        m_pxCurrentGamesceneBaseData = pxGSNode;
    m_bFollowGround = m_pxCurrentGamesceneBaseData->IsFollowGround();
    m_fTimer = Asura_Random::GetFloat(m_pxCurrentGamesceneBaseData->GetMinExitWaitTime(),
                                      m_pxCurrentGamesceneBaseData->GetMaxExitWaitTime());
    m_fTimeOnThisNavWidget = 0.0f;
    m_bPausedOnLink = false;
    if (m_uCurrentPathfindTarget == pxNavWidget->GetGuid())
        m_uCurrentPathfindTarget = 999;
    if (m_pxCurrentGamesceneBaseData->CanCrouch() != m_pxCurrentGamesceneBaseData->CanStand()) {
        SetCrouched(m_pxCurrentGamesceneBaseData->CanCrouch());
    } else {
        int iChoice = Asura_Random::GetIntU() % 3;
        if (iChoice == 0)
            SetCrouched(true);
        else if (iChoice == 1)
            SetCrouched(false);
    }
    DisableNPCCollisions(m_pxCurrentGamesceneBaseData->DisableActorCollisions());
    Axon_Gamescene_AnimTemplate *pxTemplate = 0;
    unsigned int uAnimationSequenceID = m_pxCurrentGamesceneBaseData->GetAnimationSequenceID();
    if (uAnimationSequenceID != 0xffffffff) {
        unsigned int uIndex = Axon_Gamescene_AnimTemplate_System::GetIndexFromUniqueID(uAnimationSequenceID);
        if (uIndex != 0xffffffff)
            pxTemplate = Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(uIndex);
    }
    if (!pxTemplate)
        EnterAnimState_None();
    else if (Asura_Network::s_bIsPlayingOnInternet)
        EnterAnimState_OnlinePause(pxTemplate);
    else
        EnterAnimState_Playing(pxTemplate);
}

// Walks straight back to the recovery position, at most four units a second.
inline void Axon_Behaviour_Gamescene::UpdateRecoveryMovement(float &fProportionOfMovementRemaining)
{
    Asura_Vector_3 xDirection = m_xRecoveryPosition;
    Asura_Vector_3 xPosition;
    GetOwnerPosition(xPosition);
    xDirection -= xPosition;
    float fDistance = xDirection.Normalise();
    float fMaxDistance = 4.0f * m_fUpdateTimeSlice;
    if (fDistance <= fMaxDistance) {
        SetOwnerPosition(m_xRecoveryPosition, true);
        ExitCurrentState();
    } else {
        Asura_Vector_3 xNewPosition = xPosition + xDirection * fMaxDistance;
        SetOwnerPosition(xNewPosition, true);
    }
    fProportionOfMovementRemaining = 0.0f;
}

inline void Axon_Behaviour_Gamescene::SetLookOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    if (m_eOrientationMode <= AXON_ORIENTATION_MODE_USE_ORIENT_Y) {
        m_eOrientationMode = AXON_ORIENTATION_MODE_USE_ORIENT_Y;
        m_xDesiredOrientation = xOrientation;
    }
}

inline void Axon_Behaviour_Gamescene::SetAnimTemplateOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    if (m_eOrientationMode <= AXON_ORIENTATION_MODE_USE_ANIM_TEMPLATE) {
        m_eOrientationMode = AXON_ORIENTATION_MODE_USE_ANIM_TEMPLATE;
        m_xDesiredOrientation = xOrientation;
    }
}

#pragma auto_inline reset
// Faces the way it moves, even while an anim sequence plays.
void Axon_Behaviour_Gamescene::UpdateOrientation(const Asura_Vector_3 &xDirection)
{
    static Asura_Matrix_3x3 s_xDesiredOrientation;
    Asura_Maths::OrientationFromDirection(s_xDesiredOrientation, xDirection);
    SetLookOrientation(s_xDesiredOrientation);
    if (m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_PLAYING ||
        m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK)
        SetAnimTemplateOrientation(s_xDesiredOrientation);
}
#pragma auto_inline off

// Per-frame move along the link, transition or recovery path until the frame's movement is used up or the owner
// stops; then turns it the way it went.
void Axon_Behaviour_Gamescene::UpdateMovement()
{
    if (Asura_Timers::GetGameTimeScale() != 0.0f && CanUpdateMovement()) {
        if (m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_FINISHED_RIGID_LINK) {
            Asura_ServerNode_GamesceneNode *pxNode = Asura_ServerNode_GamesceneNode::FindEntity(
                ((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget)->GetTargetGuid());
            ExitState_OnLink();
            EnterState_AtNode(pxNode);
            return;
        }
        if (m_eGamesceneState != AXON_GAMESCENE_STATE_RECOVER_POSITION) {
            UpdatePauseStatus();
            if (IsStopped())
                return;
        }
        Asura_Vector_3 xOldPosition;
        GetOwnerPosition(xOldPosition);
        float fProportionOfMovementRemaining = 1.0f;
        while (fProportionOfMovementRemaining > 0.0f) {
            switch (m_eGamesceneState) {
            case AXON_GAMESCENE_STATE_ON_LINK:
                UpdateLinkMovement(fProportionOfMovementRemaining);
                break;
            case AXON_GAMESCENE_STATE_LINK_TO_LINK_TRANSITION:
                UpdateTransitionMovement(fProportionOfMovementRemaining);
                break;
            case AXON_GAMESCENE_STATE_RECOVER_POSITION:
                UpdateRecoveryMovement(fProportionOfMovementRemaining);
                break;
            default:
                goto MovementDone;
            }
            if (IsStopped())
                break;
        }
MovementDone:
        Asura_Vector_3 xNewPosition;
        GetOwnerPosition(xNewPosition);
        if (m_eGamesceneState == AXON_GAMESCENE_STATE_ON_LINK) {
            Asura_ServerNode_GamesceneSpline *pxCurrentSpline = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
            if (!pxCurrentSpline->ShouldTakeOrientationFromPoints()) {
                Asura_Vector_3 xDirection = xNewPosition - m_xOldPosition;
                xDirection.y = 0.0f;
                if (pxCurrentSpline->ShouldTravelBackwards())
                    xDirection = -xDirection;
                if (xDirection.MagnitudeSquared() > 0.001f * m_fUpdateTimeSlice)
                    UpdateOrientation(xDirection);
            }
        }
        m_xOldPosition = xNewPosition;
    }
}

#pragma auto_inline reset
// Link speed: kept within range of an actor, or when re-entering cover, scaled to cover the link at a set speed.
float Axon_Behaviour_Gamescene::GetLinkMovementMultiplier()
{
    Asura_ServerNode_GamesceneSpline *pxLink = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
    if (ShouldKeepWithinRange())
        return GetKeepWithinRangeLinkMovementMultiplier();
    float fSpeed;
    if (ShouldReEnterCover() && (fSpeed = pxLink->GetSpeedFromTime(m_fTimeOnLink)) > 0.0f)
        return Asura_Maths::ClampToRange(5.0f / fSpeed, 1.0f, 500.0f);
    return 1.0f;
}
#pragma auto_inline off

// Footsteps the AI can hear while the owner runs a fast link.
inline void Axon_Behaviour_Gamescene::UpdateFootStepSoundsForAI()
{
    if (((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget)->GetAverageLinkSpeed() > 1.5f) {
        m_fFootStepSoundForAITimer += m_fUpdateTimeSlice;
        if (m_fFootStepSoundForAITimer > 1.5f) {
            m_fFootStepSoundForAITimer = 0.0f;
            MakeFootStepSoundForAI();
        }
    }
}

// Moves along the link at the anim's speed, a custom speed, or the link's own speed over time. Past the end, the
// leftover movement is handed back and the owner arrives at the target node.
void Axon_Behaviour_Gamescene::UpdateLinkMovement(float &fProportionOfMovementRemaining)
{
    Asura_ServerNode_GamesceneSpline *pxLink = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
    float fMovementTimeslice = m_fUpdateTimeSlice * fProportionOfMovementRemaining;
    Asura_Vector_3 xPosition;
    Asura_Quat xOrientation;
    float fExcessTime = 0.0f;
    float fRequiredDistance = 0.0f;
    if (pxLink->ShouldTakeSpeedFromAnimation() && m_pxCurrentAnimationTemplate) {
        Asura_Vector_3 xVelocity;
        GetOwnerAnimationVelocity(xVelocity);
        float fMovementSpeed = xVelocity.Magnitude();
        fRequiredDistance = m_fDistanceAlongLink + fMovementSpeed * fMovementTimeslice;
        float fActualDistance = pxLink->GetPositionFromDistance(fRequiredDistance, xPosition, &xOrientation);
        if (fMovementSpeed > 0.0f)
            fExcessTime = (fRequiredDistance - fActualDistance) / fMovementSpeed;
    } else {
        Asura_Vector_3 xVelocity;
        if (CalculateCustomLinkMovement(pxLink, fMovementTimeslice, xVelocity)) {
            float fMovementSpeed = xVelocity.Magnitude();
            fRequiredDistance = m_fDistanceAlongLink + fMovementSpeed * fMovementTimeslice;
            float fActualDistance = pxLink->GetPositionFromDistance(fRequiredDistance, xPosition, &xOrientation);
            if (fMovementSpeed > 0.0f)
                fExcessTime = (fRequiredDistance - fActualDistance) / fMovementSpeed;
        } else {
            fMovementTimeslice *= GetLinkMovementMultiplier();
            fExcessTime = pxLink->GetPositionFromTime(m_fTimeOnLink + fMovementTimeslice, xPosition, &xOrientation);
        }
    }
    if (SetOwnerPosition(xPosition, !pxLink->DontTestDynamicsPosition())) {
        if (pxLink->ShouldTakeOrientationFromPoints()) {
            SetFullOrientation(xOrientation);
            if (m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_PLAYING ||
                m_eAnimSequenceState == AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK) {
                Asura_Matrix_3x3 xTemp;
                xOrientation.ToMatrix(xTemp);
                SetAnimTemplateOrientation(xTemp);
            }
        }
        if (fExcessTime > 0.0f && m_eAnimSequenceState != AXON_ANIM_SEQUENCE_STATE_PLAYING_RIGID_LINK) {
            fProportionOfMovementRemaining -= fProportionOfMovementRemaining * fExcessTime / fMovementTimeslice;
            Asura_ServerNode_GamesceneNode *pxNode = Asura_ServerNode_GamesceneNode::FindEntity(pxLink->GetTargetGuid());
            ExitState_OnLink();
            EnterState_AtNode(pxNode);
        } else {
            m_fDistanceAlongLink = fRequiredDistance;
            m_fTimeOnLink += fMovementTimeslice;
            fProportionOfMovementRemaining = 0.0f;
            UpdateFootStepSoundsForAI();
        }
    } else {
        fProportionOfMovementRemaining = 0.0f;
    }
}

// Along the smoothed transition points at the new link's average speed, then on along the new link.
void Axon_Behaviour_Gamescene::UpdateTransitionMovement(float &fProportionOfMovementRemaining)
{
    Asura_ServerNode_GamesceneSpline *pxNodeLink = (Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget;
    float fDistanceToMove = m_fUpdateTimeSlice * pxNodeLink->GetAverageLinkSpeed();
    bool bFinishedTransition = false;
    float fAbsDistance = fDistanceToMove + m_fProportionAlongTransitionLink;
    if (fAbsDistance > m_fTransitionSectionLength) {
        fAbsDistance = m_fTransitionSectionLength;
        bFinishedTransition = true;
    }
    Asura_Vector_3 xPosition;
    SmoothTrackPosition(m_axTransitionPoints, fAbsDistance / m_fTransitionSectionLength, &xPosition);
    Asura_Vector_3 xDynamicsPosition;
    GetOwnerPosition(xDynamicsPosition);
    xDynamicsPosition.x = xPosition.x;
    xDynamicsPosition.z = xPosition.z;
    if (SetOwnerPosition(xDynamicsPosition, !pxNodeLink->DontTestDynamicsPosition())) {
        if (bFinishedTransition) {
            fProportionOfMovementRemaining -= (fAbsDistance - m_fProportionAlongTransitionLink) / fDistanceToMove;
            ExitState_LinkToLinkTransition();
            EnterState_OnLink((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget);
        } else {
            m_fProportionAlongTransitionLink = fAbsDistance;
            fProportionOfMovementRemaining = 0.0f;
        }
    } else {
        fProportionOfMovementRemaining = 0.0f;
    }
}

// Tries a few small offsets (mostly downwards) from the owner's position until one is clear of the dynamics.
bool Axon_Behaviour_Gamescene::TeleportToValidDynamicsPosition()
{
    static Asura_Vector_3 s_axDisplacement[28] = {
        Asura_Vector_3(0.0f, 0.0f, 0.0f),
        Asura_Vector_3(0.0f, -0.025f, 0.0f),
        Asura_Vector_3(0.0f, -0.05f, 0.0f),
        Asura_Vector_3(0.05f, -0.02f, 0.0f),
        Asura_Vector_3(-0.05f, -0.02f, 0.0f),
        Asura_Vector_3(0.0f, -0.02f, 0.05f),
        Asura_Vector_3(0.0f, -0.02f, -0.05f),
        Asura_Vector_3(0.0f, -0.1f, 0.0f),
        Asura_Vector_3(0.1f, -0.04f, 0.0f),
        Asura_Vector_3(-0.1f, -0.04f, 0.0f),
        Asura_Vector_3(0.0f, -0.04f, 0.1f),
        Asura_Vector_3(0.0f, -0.04f, -0.1f),
        Asura_Vector_3(0.0f, -0.2f, 0.0f),
        Asura_Vector_3(0.1f, -0.1f, 0.0f),
        Asura_Vector_3(-0.1f, -0.1f, 0.0f),
        Asura_Vector_3(0.0f, -0.1f, 0.1f),
        Asura_Vector_3(0.0f, -0.1f, -0.1f),
        Asura_Vector_3(0.0f, -0.25f, 0.0f),
        Asura_Vector_3(0.1f, -0.2f, 0.0f),
        Asura_Vector_3(-0.1f, -0.2f, 0.0f),
        Asura_Vector_3(0.0f, -0.2f, 0.1f),
        Asura_Vector_3(0.0f, -0.2f, -0.1f),
        Asura_Vector_3(0.0f, -0.35f, 0.0f),
        Asura_Vector_3(0.0f, -0.5f, 0.0f),
        Asura_Vector_3(0.0f, -0.7f, 0.0f),
        Asura_Vector_3(0.0f, -0.9f, 0.0f),
        Asura_Vector_3(0.0f, -1.2f, 0.0f),
        Asura_Vector_3(0.0f, -1.5f, 0.0f),
    };
    Asura_Vector_3 xInitialPosition;
    GetOwnerPosition(xInitialPosition);
    int iCount = 4;
    int iCurrentTest = 0;
    while (--iCount) {
        Asura_Vector_3 xTestPosition = xInitialPosition + s_axDisplacement[iCurrentTest];
        if (SetOwnerPosition(xTestPosition, true))
            return true;
        if (++iCurrentTest == 28)
            iCurrentTest = 0;
    }
    return false;
}

// The sequence has played out.
inline void Axon_Behaviour_Gamescene::EnterAnimState_Finished()
{
    InformActorOfSequenceEnd();
    AXON_ANIM_SEQUENCE_STATE eState = AXON_ANIM_SEQUENCE_STATE_FINISHED;
    if (m_pxCurrentAnimationTemplate->m_uTemplateType == 2)
        eState = AXON_ANIM_SEQUENCE_STATE_FINISHED_RIGID_LINK;
    m_eAnimSequenceState = eState;
}

// Follows the playing template. Death entry -> sets the death anim. Static template -> faces the node. Rigid ->
// moves and turns the owner along the template's offsets from the link's start.
void Axon_Behaviour_Gamescene::UpdateAnimState_Playing()
{
    if (!m_pxCurrentAnimationTemplate)
        return;
    float fTime = Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence() - m_fAnimSequenceStartTime;
    const Axon_Gamescene_AnimTemplate_Entry *pxCurrentEntry = m_pxCurrentAnimationTemplate->GetCurrentEntry(fTime);
    if (!pxCurrentEntry) {
        EnterAnimState_Finished();
    } else if ((int)pxCurrentEntry->m_xDeathType == 1) {
        m_uSpecificDeathAnimation = pxCurrentEntry->m_uDeathAnimHashID;
    }
    if (m_pxCurrentAnimationTemplate->m_uTemplateType == 0) {
        Asura_Matrix_3x3 xMatrix;
        ((Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget)->m_xOrientation.ToMatrix(xMatrix);
        SetAnimTemplateOrientation(xMatrix);
    } else if (m_pxCurrentAnimationTemplate->m_uTemplateType == 2) {
        Asura_Vector_3 xStartPosition;
        Asura_Matrix_3x3 xStartOrientation;
        ((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget)->GetAnimTemplateStartPos(xStartPosition,
                                                                                           xStartOrientation);
        Asura_Vector_3 xDynamicBlockPosition;
        Asura_Matrix_3x3 xDynamicBlockOrientation;
        m_pxCurrentAnimationTemplate->GetMovementOffset(1.0e30f, xDynamicBlockPosition, xDynamicBlockOrientation);
        Asura_Matrix_3x3 xTempMatrix;
        Asura_Maths::OrientationFromDirection(xTempMatrix, xDynamicBlockPosition);
        xTempMatrix.Transpose();
        xStartOrientation = xStartOrientation * xTempMatrix;
        m_pxCurrentAnimationTemplate->GetMovementOffset(fTime, xDynamicBlockPosition, xDynamicBlockOrientation);
        Asura_Vector_3 xTemplatePositionOffset = xStartPosition + xDynamicBlockPosition * xStartOrientation;
        Asura_Matrix_3x3 xTemplateOrientationOffset = xStartOrientation * xDynamicBlockOrientation;
        SetOwnerPosition(xTemplatePositionOffset, true);
        SetAnimTemplateOrientation(xTemplateOrientationOffset);
    }
}

// Tells the actor which sequence to play, from where and facing which way.
void Axon_Behaviour_Gamescene::InformActorOfSequenceStart() const
{
    if (!m_pxCurrentAnimationTemplate)
        return;
    Axon_Gamescene_AnimSequenceData xSequenceData;
    if (m_pxCurrentAnimationTemplate->m_uTemplateType == 0) {
        Asura_ServerNode_GamesceneNode *pxNode = (Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget;
        Asura_Euler_3 xEuler(0.0f, pxNode->m_xOrientation.y, 0.0f);
        xSequenceData.m_fStartOrientationY = pxNode->m_xOrientation.y;
        xSequenceData.m_xStartPosition = pxNode->m_xPosition;
    } else if (m_pxCurrentAnimationTemplate->m_uTemplateType == 2) {
        Asura_Vector_3 xStartPosition;
        Asura_Matrix_3x3 xStartOrientation;
        ((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget)->GetAnimTemplateStartPos(xStartPosition,
                                                                                           xStartOrientation);
        Asura_Vector_3 xTemplatePositionOffset;
        Asura_Matrix_3x3 xTemplateOrientationOffset;
        m_pxCurrentAnimationTemplate->GetMovementOffset(1.0e30f, xTemplatePositionOffset, xTemplateOrientationOffset);
        Asura_Matrix_3x3 xTempMatrix;
        Asura_Maths::OrientationFromDirection(xTempMatrix, xTemplatePositionOffset);
        xTempMatrix.Transpose();
        xStartOrientation = xStartOrientation * xTempMatrix;
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(xStartOrientation);
        xSequenceData.m_fStartOrientationY = xEuler.y;
        xSequenceData.m_xStartPosition = xStartPosition;
    } else {
        Asura_Vector_3 xStartPosition;
        Asura_Matrix_3x3 xStartOrientation;
        ((Asura_ServerNode_GamesceneSpline *)m_pxCurrentNavWidget)->GetAnimTemplateStartPos(xStartPosition,
                                                                                           xStartOrientation);
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(xStartOrientation);
        xSequenceData.m_fStartOrientationY = xEuler.y;
        xSequenceData.m_xStartPosition = xStartPosition;
    }
    xSequenceData.m_fStartTimer = m_fAnimSequenceStartTime;
    xSequenceData.m_uAnimTemplateSequenceID = m_pxCurrentAnimationTemplate->m_uUniqueID;
    SendAnimationSequenceData(xSequenceData);
}

#pragma auto_inline reset
void Axon_Behaviour_Gamescene::InformActorOfSequenceEnd()
{
    m_uSpecificDeathAnimation = 0;
    Axon_Gamescene_AnimSequenceData xSequenceData;
    xSequenceData.m_uAnimTemplateSequenceID = 0xffffffff;
    SendAnimationSequenceData(xSequenceData);
}
#pragma auto_inline off

// Hides again when it wants to re-enter cover or may no longer use it.
inline bool Axon_Behaviour_Gamescene::ShouldGotoHide()
{
    if (ShouldReEnterCover())
        return true;
    return StopUsingCover();
}

// Cover cycle: emerge -> rest -> go back in -> hide. Shifts the owner sideways while it leans out.
void Axon_Behaviour_Gamescene::UpdateCover(const Asura_Vector_3 &xRootPosition)
{
    switch (m_eCoverState) {
    case AXON_COVER_STATE_NONE:
        m_fCoverStateTimer -= m_fUpdateTimeSlice;
        if (m_fCoverStateTimer < 0.0f) {
            m_fCoverStateTimer = 1.0f;
            if (!StopUsingCover())
                ChooseNewCoverEmerge();
        }
        break;
    case AXON_COVER_STATE_OUT:
        if (ShouldGotoHide()) {
            EnterCoverState(AXON_COVER_STATE_IN);
        } else {
            m_fCoverEmergeInterpolator += 3.0f * m_fUpdateTimeSlice;
            if (m_fCoverEmergeInterpolator >= 1.0f) {
                m_fCoverEmergeInterpolator = 1.0f;
                EnterCoverState(AXON_COVER_STATE_REST);
            }
        }
        break;
    case AXON_COVER_STATE_REST:
        m_fCoverStateTimer -= m_fUpdateTimeSlice;
        if (m_fCoverStateTimer < 0.0f || ShouldGotoHide())
            EnterCoverState(AXON_COVER_STATE_IN);
        break;
    case AXON_COVER_STATE_IN:
        m_fCoverEmergeInterpolator -= 3.0f * m_fUpdateTimeSlice;
        if (m_fCoverEmergeInterpolator <= 0.0f) {
            m_fCoverEmergeInterpolator = 0.0f;
            EnterCoverState(AXON_COVER_STATE_HIDE);
        }
        break;
    case AXON_COVER_STATE_HIDE:
        if (StopUsingCover())
            EnterCoverState(AXON_COVER_STATE_NONE);
        m_fCoverStateTimer -= m_fUpdateTimeSlice;
        if (m_fCoverStateTimer < 0.0f && !ShouldGotoHide())
            ChooseNewCoverEmerge();
        break;
    }
    if (m_fCoverEmergeInterpolator > 0.0f && m_eEmergeType != AXON_COVER_EMERGE_UP) {
        Asura_Vector_3 xCoverAdjustedPosition = xRootPosition;
        Asura_Vector_3 xOffset(m_fCoverEmergeInterpolator, 0.0f, 0.0f);
        if (m_eEmergeType != AXON_COVER_EMERGE_RIGHT)
            xOffset.x = -m_fCoverEmergeInterpolator;
        Asura_Matrix_3x3 xNodeOrientation;
        ((Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget)->m_xOrientation.ToMatrix(xNodeOrientation);
        xCoverAdjustedPosition += xOffset * xNodeOrientation;
        SetOwnerPosition(xCoverAdjustedPosition, true);
    }
}

// No cover while leaving the node or playing a sequence, or with no enemy, or the enemy close, far above / below, or
// outside the node's cover angles.
bool Axon_Behaviour_Gamescene::StopUsingCover()
{
    if (m_bNodeDeparturePending)
        return true;
    if ((unsigned int)(m_eAnimSequenceState - AXON_ANIM_SEQUENCE_STATE_ONLINE_PAUSE) <= 2)
        return true;
    Asura_Vector_3 xEnemyPosition;
    if (!GetEnemyPosition(xEnemyPosition))
        return true;
    Asura_Vector_3 xOwnerPosition;
    GetOwnerPosition(xOwnerPosition);
    Asura_Vector_3 xToEnemy = xEnemyPosition - xOwnerPosition;
    if (xToEnemy.MagnitudeSquared() < 25.0f)
        return true;
    if (Asura_Maths::Abs(xToEnemy.y) > 5.0f)
        return true;
    xToEnemy.y = 0.0f;
    float fAngleToEnemy = Asura_Maths::ArcTangent(xToEnemy.x, xToEnemy.z);
    Asura_ServerNode_GamesceneNode *pxNode = (Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget;
    float fNodeOrientation = pxNode->m_xOrientation.y;
    fAngleToEnemy = Asura_Maths::RadiansToZeroCentredRange(fAngleToEnemy - fNodeOrientation);
    if (fAngleToEnemy > 0.0f) {
        if (fAngleToEnemy > pxNode->GetMaxCoverAngleClockwise())
            return true;
    } else if (-fAngleToEnemy > pxNode->GetMaxCoverAngleAnticlockwise()) {
        return true;
    }
    return false;
}

// Picks an emerge from the standing / crouching emerges the node allows.
void Axon_Behaviour_Gamescene::ChooseNewCoverEmerge()
{
    Asura_ServerNode_GamesceneNode *pxNode = (Asura_ServerNode_GamesceneNode *)m_pxCurrentNavWidget;
    unsigned int uNumberStandCovers = 0;
    AXON_COVER_EMERGE_TYPE eValidStandCovers[2];
    if (m_pxCurrentGamesceneBaseData->CanStand()) {
        if (pxNode->GetCanStandEmergeLeft())
            eValidStandCovers[uNumberStandCovers++] = AXON_COVER_EMERGE_LEFT;
        if (pxNode->GetCanStandEmergeRight())
            eValidStandCovers[uNumberStandCovers++] = AXON_COVER_EMERGE_RIGHT;
    }
    unsigned int uNumberCrouchCovers = 0;
    AXON_COVER_EMERGE_TYPE eValidCrouchCovers[3];
    if (m_pxCurrentGamesceneBaseData->CanCrouch()) {
        if (pxNode->GetCanCrouchEmergeLeft())
            eValidCrouchCovers[uNumberCrouchCovers++] = AXON_COVER_EMERGE_LEFT;
        if (pxNode->GetCanCrouchEmergeRight())
            eValidCrouchCovers[uNumberCrouchCovers++] = AXON_COVER_EMERGE_RIGHT;
        if (pxNode->GetCanCrouchEmergeUp())
            eValidCrouchCovers[uNumberCrouchCovers++] = AXON_COVER_EMERGE_UP;
    }
    if (!uNumberCrouchCovers && !uNumberStandCovers)
        return;
    if (uNumberStandCovers && uNumberCrouchCovers) {
        if (Asura_Random::GetIntU() % (uNumberStandCovers + uNumberCrouchCovers) < uNumberCrouchCovers) {
            SetCrouched(true);
            uNumberStandCovers = 0;
        } else {
            SetCrouched(false);
            uNumberCrouchCovers = 0;
        }
    }
    if (uNumberCrouchCovers)
        m_eEmergeType = eValidCrouchCovers[Asura_Random::GetIntU() % uNumberCrouchCovers];
    else
        m_eEmergeType = eValidStandCovers[Asura_Random::GetIntU() % uNumberStandCovers];
    EnterCoverState(AXON_COVER_STATE_OUT);
}

void Axon_Behaviour_Gamescene::EnterCoverState(AXON_COVER_STATE eState)
{
    m_eCoverState = eState;
    switch (eState) {
    case AXON_COVER_STATE_NONE:
        m_fCoverEmergeInterpolator = 0.0f;
        m_fCoverStateTimer = 1.0f;
        SetCoverAnimState(AXON_COVER_ANIM_NORMAL);
        break;
    case AXON_COVER_STATE_OUT:
        m_fCoverEmergeInterpolator = 0.0f;
        m_fCoverStateTimer = 0.0f;
        switch (m_eEmergeType) {
        case AXON_COVER_EMERGE_LEFT:
            SetCoverAnimState(AXON_COVER_ANIM_LEFT_OUT);
            break;
        case AXON_COVER_EMERGE_RIGHT:
            SetCoverAnimState(AXON_COVER_ANIM_RIGHT_OUT);
            break;
        case AXON_COVER_EMERGE_UP:
            SetCoverAnimState(AXON_COVER_ANIM_UP_OUT);
            SetCrouched(false);
            break;
        }
        break;
    case AXON_COVER_STATE_REST:
        m_fCoverEmergeInterpolator = 1.0f;
        m_fCoverStateTimer = Asura_Random::GetFloat(3.0f, 6.0f);
        break;
    case AXON_COVER_STATE_IN:
        m_fCoverStateTimer = 0.0f;
        switch (m_eEmergeType) {
        case AXON_COVER_EMERGE_LEFT:
            SetCoverAnimState(AXON_COVER_ANIM_LEFT_IN);
            break;
        case AXON_COVER_EMERGE_RIGHT:
            SetCoverAnimState(AXON_COVER_ANIM_RIGHT_IN);
            break;
        case AXON_COVER_EMERGE_UP:
            SetCoverAnimState(AXON_COVER_ANIM_UP_IN);
            SetCrouched(true);
            break;
        }
        break;
    case AXON_COVER_STATE_HIDE:
        m_fCoverEmergeInterpolator = 0.0f;
        m_fCoverStateTimer = Asura_Random::GetFloat(3.0f, 6.0f);
        break;
    }
}

void Axon_Behaviour_Gamescene::TeleportToNode(Asura_ServerNode_GamesceneNode *pxNode)
{
    SetOwnerPosition(pxNode->m_xPosition, true);
    Asura_Matrix_3x3 xOrientationMatrix;
    pxNode->m_xOrientation.ToMatrix(xOrientationMatrix);
    SetOwnerOrientation(xOrientationMatrix, 2);
}

#pragma auto_inline reset
