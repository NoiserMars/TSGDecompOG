// Strafe base: faces the target, moves sideways around it. Movement children are get-to behaviours (type 1003).
// Melee strafe: distance inside the attack range (shrunk by a fifth at each end), angle within an eighth of a turn
// either side of the line to the target.
// Ranged strafe: keeps roughly its current distance and swings by the angle that distance change subtends, random
// side, every 4s w/o a movement child.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Strafe.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Messages.h"
#include "Asura_Maths.h"
#include "Asura_Random.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;


Axon_Project_Behaviour_Strafe::Axon_Project_Behaviour_Strafe(Axon_Project_Brain *pxBrain, unsigned int uType)
    : Axon_Project_Behaviour(pxBrain, uType), m_fTimeWithoutMovement(0.0f)
{
}

Axon_Project_Behaviour_Strafe::~Axon_Project_Behaviour_Strafe()
{
}

void Axon_Project_Behaviour_Strafe::Pause()
{
    m_pxBrain->SetStrafeControl(false, Asura_Maths::ZeroVector3);
}

void Axon_Project_Behaviour_Strafe::Deactivate()
{
    m_pxBrain->SetStrafeControl(false, Asura_Maths::ZeroVector3);
}

void Axon_Project_Behaviour_Strafe::StrafePerFrameUpdate(float fTimeslice, unsigned int uTargetGuid, bool bMelee)
{
    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxBrain->m_pxMyServerActor;
    if (!pxNPC)
        return;
    if (!pxNPC->m_bUseStrafeControl && !bMelee)
        return;
    Simp_ServerEntity_Actor *pxTarget = Simp_ServerEntity_Actor::FindEntity(uTargetGuid);
    Asura_Vector_3 xPosition = *pxNPC->GetPosition();
    Asura_Vector_3 xTargetPosition = *pxTarget->GetPosition();
    Asura_Vector_3 xDirection = xTargetPosition - xPosition;
    xDirection.y = 0.0f;
    xDirection.Normalise();
    m_pxBrain->m_pxTacticalSystem->RotateToDirection(xDirection, fTimeslice, 1.0f);
}

void Axon_Project_Behaviour_Strafe::StrafeControlMelee()
{
    Axon_Behaviour *pxChild = m_pxChild;
    if (pxChild && (pxChild->m_bIsFinished || pxChild->m_bIsInError)) {
        DestroyChildBehaviours(true);
        m_pxBrain->StandStill();
    }
}

bool Axon_Project_Behaviour_Strafe::StrafeStartMoveMelee(int iDirection, const Asura_Vector_3 &xPosition,
                                                         const Asura_Vector_3 &xTarget, float fParam3, float fParam4)
{
    float fMinRange, fMaxRange;
    m_pxBrain->GetAttackRange(iDirection, fMinRange, fMaxRange);
    float fRange = fMaxRange - fMinRange;
    float fShrink = 0.2f * fRange;
    fMaxRange -= fShrink;
    fMinRange += fShrink;
    Asura_Maths::Min(fParam3, fMaxRange);   // NOTE: the upper clamps' results are unused, as in the original
    fParam3 = Asura_Maths::Max(fParam3, fMinRange);
    Asura_Maths::Min(fParam4, fMaxRange);
    fParam4 = Asura_Maths::Max(fParam4, fMinRange);
    float fDistance = Asura_Random::GetFloat(fParam3, fParam4);
    float fAngle = Asura_Random::GetFloat(-0.7853982f, 0.7853982f);
    Asura_Vector_3 xDirection = xPosition;
    xDirection -= xTarget;
    xDirection.Normalise();
    float fSin = sinf(fAngle);
    float fCos = cosf(fAngle);
    Asura_Vector_3 xDestination;
    xDestination.x = xDirection.x * fCos - xDirection.z * fSin;
    xDestination.y = 0.0f;
    xDestination.z = xDirection.z * fCos + xDirection.x * fSin;
    xDestination *= fDistance;
    xDestination += xTarget;
    return CreateMovementBehaviour(1003, xDestination, 999, -1.0f);
}

void Axon_Project_Behaviour_Strafe::StrafeControlRanged(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xTarget,
                                                        float fTimeslice)
{
    Axon_Behaviour *pxChild = m_pxChild;
    if (pxChild) {
        if (pxChild->m_bIsFinished || pxChild->m_bIsInError) {
            DestroyChildBehaviours(true);
            m_pxBrain->StandStill();
        }
    } else {
        m_fTimeWithoutMovement += fTimeslice;   // time without a movement child
        if (m_fTimeWithoutMovement > 4.0f) {
            StrafeStartMoveRanged(3, xPosition, xTarget, 3.0f, 5.0f);
            m_fTimeWithoutMovement = 0.0f;
        }
    }
}

void Axon_Project_Behaviour_Strafe::StrafeStartMoveRanged(int iDirection, const Asura_Vector_3 &xPosition,
                                                          const Asura_Vector_3 &xTarget, float fParam3, float fParam4)
{
    float fMinRange, fMaxRange;
    m_pxBrain->GetAttackRange(iDirection, fMinRange, fMaxRange);
    float fRange = fMaxRange - fMinRange;
    float fShrink = 0.2f * fRange;
    fMinRange += fShrink;
    fMaxRange -= fShrink;
    float fDistance = (xTarget - xPosition).Magnitude();
    float fVariation = Asura_Random::GetFloat(fParam3, fParam4);
    float fNear = fDistance - fVariation;
    float fFar = fDistance + fVariation;
    // NOTE: the clamps are separate statements and fNewDistance is declared before the angle, as the original build
    // needs.
    fNear = Asura_Maths::Min(fNear, fMaxRange);
    fNear = Asura_Maths::Max(fNear, fMinRange);
    fFar = Asura_Maths::Min(fFar, fMaxRange);
    fFar = Asura_Maths::Max(fFar, fMinRange);
    float fNewDistance;
    float fAngle = (float)atan2(fVariation, fDistance);
    fNewDistance = Asura_Random::GetFloat(fNear, fFar);
    fAngle = Asura_Random::GetInt(0, 1) == 0 ? fAngle : -fAngle;
    Asura_Vector_3 xDirection = xPosition;
    xDirection -= xTarget;
    xDirection.Normalise();
    float fSin = sinf(fAngle);
    float fCos = cosf(fAngle);
    Asura_Vector_3 xDestination;
    xDestination.x = xDirection.x * fCos - xDirection.z * fSin;
    xDestination.y = 0.0f;
    xDestination.z = xDirection.z * fCos + xDirection.x * fSin;
    xDestination *= fNewDistance;
    xDestination += xTarget;
    CreateMovementBehaviour(1003, xDestination, 999, -1.0f);
}

bool Axon_Project_Behaviour_Strafe::StrafeAbort()
{
    if (DestroyChildBehaviours(true)) {
        m_fTimeWithoutMovement = 0.0f;
        return true;
    }
    return false;
}

// Creates a movement child heading for the destination. The child strafes when the NPC can move and strafe.
// A negative range means the default reached-target range.
bool Axon_Project_Behaviour_Strafe::CreateMovementBehaviour(unsigned int uType, const Asura_Vector_3 &xDestination,
                                                            unsigned int uTargetGuid, float fRange)
{
    Simp_ServerEntity_Actor *pxActor = m_pxBrain->m_pxMyServerActor;
    if (!pxActor)
        return false;
    bool bStrafe = false;
    if (m_pxBrain->m_bCanMove && m_pxBrain->CanStrafe())
        bStrafe = true;
    if (bStrafe) {
        if (DestroyChildBehaviours(true))
            m_fTimeWithoutMovement = 0.0f;
    }
    if (fRange < 0.0f)
        fRange = Axon_Project_Tactical_System::s_fDefaultReachedTargetRange;
    Asura_Message *pxCreateMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxCreateMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxCreateMessage->m_pData;
        if (pxData && pxActor) {
            pxData->m_uAllFlags = 0;
            pxData->m_fRange = fRange;
            pxData->m_xPosition = xDestination;
            pxData->m_uTargetGuid = uTargetGuid;
            pxData->m_bStrafe = bStrafe;
        }
    }
    Axon_Behaviour *pxChild = m_pxBrain->CreateBehaviour(uType, pxCreateMessage);
    Asura_Network::DestroyMessage(pxCreateMessage);
    if (pxChild && !pxChild->DoActivate()) {
        Axon_Behaviour *pxFailedChild = pxChild;
        m_pxBrain->DestroyBehaviour(pxFailedChild);
        return false;
    }
    LinkChild(pxChild);
    return true;
}

bool Axon_Project_Behaviour_Strafe::DestroyChildBehaviours(bool bDeactivate)
{
    Axon_Behaviour *pxChild = m_pxChild;
    if (!pxChild)
        return false;
    if (bDeactivate)
        pxChild->DoDeactivate();
    Axon_Behaviour *pxNextChild = pxChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
    return true;
}
