// Investigate. Pauses (looking around) for the sense's pause period, then walks (sound) or runs to the threat's
// last known pos. Succeeds once the knowledge is fresh again (at most 1s old); gives up after a pause once the
// walk ends. Sense types: 0 vision, 1 hearing, 2 touch.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Investigate.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Leaving the move-to-threat state destroys the movement child. The found and lost states finish the behaviour.
static inline void SetState(Axon_Project_Behaviour_Investigate *pxThis, Axon_Project_Behaviour_Investigate::State eState)
{
    if (pxThis->m_eState == Axon_Project_Behaviour_Investigate::MOVING_TO_THREAT_POSITION)
        pxThis->DestroyChildWithType(1003);
    if (eState == Axon_Project_Behaviour_Investigate::FOUND_THREAT || eState == Axon_Project_Behaviour_Investigate::LOST_THREAT)
        pxThis->m_bIsFinished = true;
    pxThis->m_eState = eState;
    pxThis->m_fStateTimer = 0.0f;
}

static inline void FoundThreat(Axon_Project_Behaviour_Investigate *pxThis, const Axon_Knowledge *pxThreatKnowledge)
{
    SetState(pxThis, Axon_Project_Behaviour_Investigate::FOUND_THREAT);
    pxThis->m_uTargetFoundGuid = pxThreatKnowledge->m_uSourceGuid;
}

Axon_Project_Behaviour_Investigate::Axon_Project_Behaviour_Investigate(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1005)
{
    m_eState = UNSET;
    m_fStateTimer = 0.0f;
    m_uSenseType = 0xffffffff;
    m_uThreatKnowledgeID = 0;
    m_uThreatSourceGuid = ASURA_GUID_UNREGISTERED;
    m_uTargetFoundGuid = ASURA_GUID_UNREGISTERED;
}

Axon_Project_Behaviour_Investigate::~Axon_Project_Behaviour_Investigate()
{
}

// Takes the sense, knowledge ID and source of the threat from the create-investigate message.
bool Axon_Project_Behaviour_Investigate::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_CREATE_INVESTIGATE_BEHAVIOUR: {
        const Axon_Msg_Create_Investigate_Behaviour *pxData = (const Axon_Msg_Create_Investigate_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            m_uSenseType = pxData->m_iSenseID;
            m_uThreatKnowledgeID = pxData->m_uKnowledgeID;
            m_uThreatSourceGuid = pxData->m_uSourceGuid;
        }
        return true;
    }
    default:
        return false;
    }
}

bool Axon_Project_Behaviour_Investigate::Activate()
{
    return GetThreatKnowledge() != 0;
}

void Axon_Project_Behaviour_Investigate::Deactivate()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
}

// While looking around, the NPC turns towards the threat.
void Axon_Project_Behaviour_Investigate::PerFrameUpdate(const float fTimeslice)
{
    if (m_eState == LOOKING_AROUND) {
        Axon_Knowledge *pxThreatKnowledge = GetThreatKnowledge();
        if (!pxThreatKnowledge) {
            m_eState = LOST_THREAT;
            m_bIsFinished = true;
        } else {
            m_pxBrain->m_pxTacticalSystem->RotateToDirection(pxThreatKnowledge->m_xDirection, fTimeslice, 1.0f);
        }
    }
}

void Axon_Project_Behaviour_Investigate::Update(const float fTimeslice)
{
    if (m_bIsFinished)
        return;
    Axon_Knowledge *pxThreatKnowledge = GetThreatKnowledge();
    if (!pxThreatKnowledge) {
        m_eState = LOST_THREAT;
        m_bIsFinished = true;
        return;
    }
    m_fStateTimer -= fTimeslice;
    switch (m_eState) {
    case UNSET:
        if (m_uSenseType == 1)
            m_fStateTimer = Axon_Project_Tactical_System::s_fPausePeriodFromSoundThreat;
        else
            m_fStateTimer = Axon_Project_Tactical_System::s_fPausePeriodFromVisionThreat;
        m_eState = LOOKING_AROUND;
        break;
    case LOOKING_AROUND:
        if (m_fStateTimer < 0.0f) {
            if (pxThreatKnowledge->m_fAge <= 1.0f) {
                FoundThreat(this, pxThreatKnowledge);
            } else if (m_pxBrain->m_bCanMove) {
                Asura_Message *pxMessage =
                    Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
                if (pxMessage) {
                    Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
                    if (pxData) {
                        pxData->m_uAllFlags = 0;
                        pxData->m_fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
                        pxData->m_xPosition = pxThreatKnowledge->m_xPosition;
                        pxData->m_uTargetGuid = ASURA_GUID_UNREGISTERED;
                        pxData->m_bWalkDontRun = m_uSenseType == 1;
                    }
                }
                if (CreateChildWithType(1003, pxMessage))
                    SetState(this, MOVING_TO_THREAT_POSITION);
                Asura_Network::DestroyMessage(pxMessage);
            }
        }
        break;
    case MOVING_TO_THREAT_POSITION:
        if (pxThreatKnowledge->m_fAge <= 1.0f) {
            FoundThreat(this, pxThreatKnowledge);
        } else if (m_pxChild->m_bIsFinished) {
            m_fStateTimer = Axon_Project_Tactical_System::s_fPausePeriodFromSoundThreat;
            m_pxBrain->m_uCodeAnimFlags |= 0x800;
            SetState(this, GIVING_UP);
        } else if (m_pxChild->m_bIsInError) {
            SetState(this, UNSET);
        }
        break;
    case GIVING_UP:
        m_pxBrain->m_uCodeAnimFlags |= 0x800;
        if (m_fStateTimer < 0.0f) {
            if (pxThreatKnowledge->m_fAge <= 1.0f) {
                m_eState = FOUND_THREAT;
                m_bIsFinished = true;
                m_uTargetFoundGuid = pxThreatKnowledge->m_uSourceGuid;
            } else {
                SetState(this, LOST_THREAT);
            }
        }
        break;
    default:
        m_eState = UNSET;
        m_fStateTimer = 0.0f;
        break;
    }
}

// Finds the threat's knowledge in its sense, by knowledge ID first and then by source (touch by source only).
Axon_Knowledge *Axon_Project_Behaviour_Investigate::GetThreatKnowledge()
{
    Axon_Knowledge *pxThreatKnowledge = 0;
    switch (m_uSenseType) {
    case 0: {
        Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
        if (pxVision) {
            pxThreatKnowledge = pxVision->GetThreatKnowledgeWithID(m_uThreatKnowledgeID);
            if (!pxThreatKnowledge)
                pxThreatKnowledge = pxVision->GetThreatKnowledgeOnGuid(m_uThreatSourceGuid);
        }
        break;
    }
    case 1: {
        Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
        if (pxHearing) {
            pxThreatKnowledge = pxHearing->GetThreatKnowledgeWithID(m_uThreatKnowledgeID);
            if (!pxThreatKnowledge)
                pxThreatKnowledge = pxHearing->GetThreatKnowledgeOnGuid(m_uThreatSourceGuid);
        }
        break;
    }
    case 2: {
        Axon_Project_Sense_Touch *pxTouch = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectTouch;
        if (pxTouch)
            pxThreatKnowledge = pxTouch->GetThreatKnowledgeOnGuid(m_uThreatSourceGuid);
        break;
    }
    }
    return pxThreatKnowledge;
}
