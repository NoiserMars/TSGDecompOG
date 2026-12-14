// Dodge: get-to child (type 1003) to 2x the dodge dir from the current pos, character avoidance on. While the
// brain still sees something to dodge, the child is re-aimed whenever the dir changes by more than a little.
// Done once there's nothing to dodge and the child has finished.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Dodge.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Asura_Message.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_Dodge::Axon_Project_Behaviour_Dodge(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour_Strafe(pxBrain, 1025), m_iState(0), m_xDodgeDirection(0.0f, 0.0f, 0.0f), m_bDodgeFlag(false),
      m_bOldUseCharAvoid(false)
{
}

Axon_Project_Behaviour_Dodge::~Axon_Project_Behaviour_Dodge()
{
}

// Takes the dodge direction and flag from the dodge message.
bool Axon_Project_Behaviour_Dodge::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_DODGE: {
        const Axon_Msg_Dodge *pxData = (const Axon_Msg_Dodge *)pxMessage->m_pData;
        if (pxData) {
            m_xDodgeDirection = pxData->m_xDirection;
            m_bDodgeFlag = pxData->m_bFlag;
        }
        return true;
    }
    }
    return false;
}

bool Axon_Project_Behaviour_Dodge::Activate()
{
    m_bOldUseCharAvoid = m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid;
    m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
    return true;
}

void Axon_Project_Behaviour_Dodge::Deactivate()
{
    m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = m_bOldUseCharAvoid;
    DestroyChildBehaviours(false);
    Axon_Project_Behaviour_Strafe::Deactivate();
}

void Axon_Project_Behaviour_Dodge::Pause()
{
    m_pxBrain->StandStill();
}

void Axon_Project_Behaviour_Dodge::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished)
        return;

    Simp_ServerEntity_Actor *pxActor = m_pxBrain->m_pxMyServerActor;
    if (pxActor->IsDead()) {
        m_bIsFinished = true;
        return;
    }
    if (pxActor->m_bIsDazed) {
        m_bIsFinished = true;
        return;
    }

    switch (m_iState) {
    case 0: {
        Asura_Vector_3 xDestination = *m_pxBrain->m_pxMyServerActor->GetPosition() + m_xDodgeDirection * 2.0f;
        if (CreateMovementBehaviour(1003, xDestination, 999, -1.0f))
            m_iState = 1;
        else
            m_bIsInError = true;
        break;
    }
    case 1: {
        Axon_Project_Behaviour_Shared_GetToPosition *pxGetTo =
            (Axon_Project_Behaviour_Shared_GetToPosition *)GetChildWithType(this, 1003, false);
        Asura_Vector_3 xDodgeDirection;
        if (m_pxBrain->NeedToDodge(xDodgeDirection, m_bDodgeFlag)) {
            if (!pxGetTo || pxGetTo->m_bIsFinished || pxGetTo->m_bIsInError) {
                m_xDodgeDirection = xDodgeDirection;
                m_iState = 0;
            } else {
                bool bSameDirection = PSVECSquareDistance((const Vec *)&xDodgeDirection, (const Vec *)&m_xDodgeDirection) < 0.1f;
                if (!bSameDirection) {
                    m_xDodgeDirection = xDodgeDirection;
                    Asura_Vector_3 xDestination =
                        *m_pxBrain->m_pxMyServerActor->GetPosition() + m_xDodgeDirection * 2.0f;
                    pxGetTo->m_xFinalDestination = Asura_Vector_3(xDestination);   // NOTE: stored through a copy, as in the original
                    if (!pxGetTo->SetRoute())
                        m_bIsInError = true;
                }
            }
        } else if (!pxGetTo || pxGetTo->m_bIsFinished || pxGetTo->m_bIsInError) {
            m_bIsFinished = true;
        }
        break;
    }
    }
}
