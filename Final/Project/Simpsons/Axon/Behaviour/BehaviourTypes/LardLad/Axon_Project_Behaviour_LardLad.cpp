// Lard Lad boss. Guards one of two zones, walking its guard points with a get-to child (type 1003) that stays
// paused while he stands. Seen player in range -> attack: stomp (damages both players near him) or eye laser
// chase. Heard player -> alert. Hatch opened -> stops, plays the hatch anims, swaps to the other zone. Selected
// billboard target -> walks to it and fires.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_LardLad.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Knowledge.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerActor_LardLad.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ServerNode_OrientedNode.h"
#include "Simp_ClientEntity_ActorViews.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_Damage_System.h"
#include "Simp_Rumble_System.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The actor's position and orientation, through its entity.
inline const Asura_Vector_3 *Axon_Project_Brain::GetActorPosition() const
{
    return m_pxMyServerActor->GetPosition();
}
inline const Asura_Matrix_3x3 *Axon_Project_Brain::GetActorOrientation() const
{
    return m_pxMyServerActor->GetOrientation();
}

Axon_Project_Behaviour_LardLad::Axon_Project_Behaviour_LardLad(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1014), m_eState(LLS_UNSET), m_uSubState(0), m_fInStateTimer(0.0f),
      m_fFireLaserTimer(0.0f), m_fAttackRange(0.0f), m_fAttackRangeSquared(0.0f), m_uForcedTargetGuid(ASURA_GUID_UNREGISTERED),
      m_uCurrentGuardPoint(999), m_uPreviousGuardPoint(999), m_pxGetToBehaviour(0), m_uCurrentAnimHash(0)
{
    Simp_ServerActor_NPC *pxActor = static_cast<Simp_ServerActor_NPC *>(pxBrain->GetActor());
    if (pxActor) {
        m_fAttackRange = pxActor->GetWeaponData(0)->m_fMaxDistance;
        m_fAttackRangeSquared = m_fAttackRange * m_fAttackRange;
    } else {
        m_fAttackRange = 7.0f;
        m_fAttackRangeSquared = m_fAttackRange * m_fAttackRange;
    }
}

Axon_Project_Behaviour_LardLad::~Axon_Project_Behaviour_LardLad()
{
}

bool Axon_Project_Behaviour_LardLad::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_LardLad::Activate()
{
    return true;
}

// Frees the guard point and destroys the children.
void Axon_Project_Behaviour_LardLad::Deactivate()
{
    Asura_ServerEntity_Node *pxNode = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
    if (pxNode)
        pxNode->m_bIsOccupied = false;
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
}

void Axon_Project_Behaviour_LardLad::PerFrameUpdate(const float fTimeslice)
{
    if (m_bIsFinished || m_bIsInError)
        return;
    m_fInStateTimer += fTimeslice;
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    m_uForcedTargetGuid = pxLad->m_uCurrentSelectedTargetGuid;
    if (pxLad->m_uFlapOpenState == 1 && m_eState != LLS_FLAP_OPEN) {
        Stop();
        SwitchToState(LLS_FLAP_OPEN);
    }
    if (m_fAttackRange <= 2.0f || m_fAttackRangeSquared <= 4.0f) {
        m_fAttackRange = pxLad->GetWeaponData(0)->m_fMaxDistance;
        m_fAttackRangeSquared = m_fAttackRange * m_fAttackRange;
    }
    if (m_uForcedTargetGuid != ASURA_GUID_UNREGISTERED && m_eState != LLS_FIRE_AT_BILLBOARD) {
        if (LLS_FLAP_OPEN != m_eState && LLS_SWAP_ZONES != m_eState) {
            Stop();
            SwitchToState(LLS_FIRE_AT_BILLBOARD);
        } else {
            m_uForcedTargetGuid = ASURA_GUID_UNREGISTERED;
            pxLad->m_uCurrentSelectedTargetGuid = ASURA_GUID_UNREGISTERED;
        }
    }
    switch (m_eState) {
    case LLS_UNSET:
        if (!m_pxGetToBehaviour && !CreateGetToBehaviour()) {
            m_bIsInError = true;
            break;
        }
        if (!m_pxBrain->m_bCanMove)
            Stop();
        else if (m_pxBrain->m_uCurrentGuardZone != 999)
            SwitchToState(LLS_GUARDING);
        else
            Stop();
        break;
    case LLS_GUARDING:
        UpdateStateGuarding(fTimeslice);
        break;
    case LLS_ATTACKING:
        UpdateStateAttacking(fTimeslice);
        break;
    case LLS_ALERTED:
        UpdateStateAlerted(fTimeslice);
        break;
    case LLS_FLAP_OPEN:
        UpdateStateFlapOpen(fTimeslice);
        break;
    case LLS_SWAP_ZONES:
        UpdateStateSwapZones(fTimeslice);
        break;
    case LLS_FIRE_AT_BILLBOARD:
        UpdateStateFireAtBillboard(fTimeslice);
        break;
    default:
        SwitchToState(LLS_UNSET);
        break;
    }
}

// A seen threat close enough to attack: takes the target and says so.
static inline bool CanSeeTarget(Axon_Project_Behaviour_LardLad *pxThis)
{
    Axon_Project_Sense_Vision *pxVision = pxThis->m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    Axon_Knowledge *pxKnowledge;
    if (pxVision && (pxKnowledge = pxVision->GetClosestThreatKnowledge(999)) != 0 && pxKnowledge->m_fDistance <= 40.0f) {
        pxThis->m_pxBrain->m_uCurrentTargetGuid = pxThis->GetTarget();
        return true;
    }
    return false;
}

// A heard threat close enough to be alerted by.
static inline bool CanHearTarget(Axon_Project_Behaviour_LardLad *pxThis)
{
    Axon_Project_Sense_Hearing *pxHearing = pxThis->m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
    if (pxHearing) {
        Axon_Knowledge *pxKnowledge = pxHearing->GetClosestThreatKnowledge(999);
        if (pxKnowledge && pxKnowledge->m_fDistance < 40.0f)
            return true;
    }
    return false;
}

void Axon_Project_Behaviour_LardLad::UpdateStateGuarding(const float fTimeslice)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    if (CanSeeTarget(this)) {
        SwitchToState(LLS_ATTACKING);
        return;
    }
    if (CanHearTarget(this)) {
        SwitchToState(LLS_ALERTED);
        return;
    }
    Simp_ServerNode_GuardZone *pxGuardZone = (Simp_ServerNode_GuardZone *)Simp_ServerNode_GuardZone::FindEntity(m_pxBrain->m_uCurrentGuardZone);
    if (!pxGuardZone)
        return;
    switch (m_uSubState) {
    case 0: {
        Simp_ServerNode_OrientedNode *pxGuardPoint =
            (Simp_ServerNode_OrientedNode *)pxGuardZone->GetNearestGuardPoint(*pxLad->GetPosition(), false);
        if (pxGuardPoint) {
            m_uPreviousGuardPoint = pxGuardPoint->GetGuid();
            m_uCurrentGuardPoint = pxGuardPoint->GetLinkedGuardpointGuid(1);
            if (m_uCurrentGuardPoint == 999)
                m_uCurrentGuardPoint = m_uPreviousGuardPoint;
            m_uSubState = 1;
        }
        break;
    }
    case 1: {
        Asura_ServerEntity_Node *pxNode = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
        if (pxNode) {
            if (GotoHere(pxNode->m_xPosition, true)) {
                m_uSubState = 2;
            } else {
                Asura_ServerNode_OrientedNode *pxNext =
                    pxGuardZone->GetNextGuardPoint(m_uCurrentGuardPoint, m_uPreviousGuardPoint);
                if (pxNext) {
                    m_uPreviousGuardPoint = m_uCurrentGuardPoint;
                    m_uCurrentGuardPoint = pxNext->GetGuid();
                }
            }
        }
        break;
    }
    case 2:
        if (m_pxChild->m_bIsFinished) {
            Stop();
            Asura_ServerNode_OrientedNode *pxNext =
                pxGuardZone->GetNextGuardPoint(m_uCurrentGuardPoint, m_uPreviousGuardPoint);
            if (pxNext) {
                m_uPreviousGuardPoint = m_uCurrentGuardPoint;
                m_uCurrentGuardPoint = pxNext->GetGuid();
                m_uSubState = 1;
            }
        } else if (m_pxChild->m_bIsInError) {
            Stop();
            if (!ChooseTurnAnimNeeded(m_pxBrain->m_xCurrentDestination))
                m_uSubState = 0;
            else
                m_uSubState = 3;
        }
        break;
    case 3:
        m_fInStateTimer = 0.0f;
        m_uSubState = 4;
    case 4:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (HasUseAnimMoveFinished()) {
            m_pxBrain->ResetCodeAnimFlags();
            if (GotoHere(m_pxBrain->m_xCurrentDestination, true))
                m_uSubState = 2;
            else
                m_uSubState = 0;
        }
        break;
    }
}

#pragma dont_inline on
void Axon_Project_Behaviour_LardLad::UpdateStateAttacking(const float fTimeslice)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->GetActor());
    Simp_ServerEntity_Actor *pxTarget = 0;
    if (m_pxBrain->GetCurrentTargetGuid() != 999)
        pxTarget = Simp_ServerEntity_Actor::FindEntity(ConvertMetaGuidToActualGuid(m_pxBrain->GetCurrentTargetGuid()));
    switch (m_uSubState) {
    case 0: {
        unsigned int uCurrentTarget = GetTarget();
        if (uCurrentTarget == 999) {
            SwitchToState(LLS_ALERTED);
            break;
        }
        m_pxBrain->SetCurrentTargetGuid(uCurrentTarget);
        Simp_ServerEntity_Actor *pxNewTarget = Simp_ServerEntity_Actor::FindEntity(ConvertMetaGuidToActualGuid(uCurrentTarget));
        Axon_Knowledge *pxPlayerKnowledge = GetTargetKnowledge(uCurrentTarget, true);
        if (!pxPlayerKnowledge) {
            SwitchToState(LLS_ALERTED);
            break;
        }
        if (pxPlayerKnowledge->m_fDistance <= m_fAttackRange)
            m_uSubState = 1;
        else if (!ChooseTurnAnimNeeded(*pxNewTarget->GetPosition()))
            m_uSubState = 4;
        else
            m_uSubState = 6;
        break;
    }
    case 1:
        Stop();
        PlayAnim(0xdf9cd5da, 0x80);    // "boss_lardlad_melee_footsmash"
        m_fInStateTimer = 0.0f;
        m_uSubState = 2;
        pxLad->PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LL_STOMP_WINDUP);
        break;
    case 2:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (m_fInStateTimer > 0.9f) {
            unsigned int auTargets[2] = {2011, 2010};
            for (int i = 0; i < 2; i++) {
                unsigned int uVictim = ConvertMetaGuidToActualGuid(auTargets[i]);
                Simp_ServerEntity_Actor *pxVictim = Simp_ServerEntity_Actor::FindEntity(uVictim);
                if (pxVictim) {
                    Asura_Vector_3 xDelta = *pxVictim->GetPosition() - *pxLad->GetPosition();
                    if (xDelta.y > -0.5f && xDelta.y < 0.5f) {
                        xDelta.SetY(0.0f);
                        if (xDelta.MagnitudeSquared() <= m_fAttackRangeSquared) {
                            unsigned int uFlags = 1;
                            if (pxLad->GetWeaponData(0)->m_bWillKnockdown)
                                uFlags = 256;
                            float fDamage = pxLad->GetWeaponData(0)->m_fDamageDone;
                            Simp_Damage_System::DealDamage(pxLad->GetGuid(), uVictim, xDelta, fDamage,
                                                           SIMP_DT_BOSS_FIRE, 0, 0, Asura_Maths::ZeroVector3, uFlags);
                        }
                    }
                    Asura_Vector_3 xDirection(1.0f, 0.0f, 0.0f);
                    Asura_PFX_Entity_Effect::Create(*pxLad->GetPosition(), xDirection, 0x6ee64606, 0, 15);    // "LardLard_stomp_E"
                    Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY_LONG, *pxLad->GetPosition());
                }
            }
            m_fInStateTimer = 0.0f;
            m_uSubState = 3;
        }
        break;
    case 3:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (HasAnimFinished()) {
            pxLad->SetAnimToPlay(0);
            m_pxBrain->ResetCodeAnimFlags();
            m_fInStateTimer = 0.0f;
            m_uSubState = 0;
        }
        break;
    case 4:
        if (pxTarget)
            GotoHere(*pxTarget->GetPosition(), true);
        else
            GotoHere(ConvertMetaGuidToActualGuid(m_pxBrain->GetCurrentTargetGuid()), true);
        m_fInStateTimer = 0.0f;
        m_fFireLaserTimer = 0.5f;
        m_uSubState = 5;
        pxLad->PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LL_LAZER_WINDUP);
        pxLad->StartEyeGlow();
        break;
    case 5: {
        if (pxTarget) {
            GotoHere(*pxTarget->GetPosition(), true);
            Asura_Vector_3 xDelta(*pxTarget->GetPosition());
            xDelta -= *m_pxBrain->GetActorPosition();
            if (xDelta.x != 0.0f || xDelta.y != 0.0f || xDelta.z != 0.0f) {
                float fAng = Asura_Maths::ArcTangent(xDelta.x, xDelta.z);
                float fPitch = -Asura_Maths::ArcTangent(xDelta.y, Asura_Maths::Sqrt(xDelta.x * xDelta.x + xDelta.z * xDelta.z));
                Asura_Euler_3 xInitialEuler;
                xInitialEuler.x = fPitch;
                xInitialEuler.y = fAng - m_pxBrain->GetActorOrientation()->Heading();
                xInitialEuler.z = 0.0f;
                pxLad->SetAimEuler(xInitialEuler);
                pxLad->SetUseHeadAimEuler(true);
            }
        } else {
            GotoHere(ConvertMetaGuidToActualGuid(m_pxBrain->GetCurrentTargetGuid()), true);
        }
        m_fFireLaserTimer -= fTimeslice;
        if (m_fFireLaserTimer <= 0.0f) {
            m_fFireLaserTimer = 0.4f;
            pxLad->FireLaser(*pxTarget->GetPosition());
        }
        Asura_Vector_3 xRange = *pxTarget->GetPosition() - *pxLad->GetPosition();
        xRange.y = 0.0f;
        if (xRange.MagnitudeSquared() <= m_fAttackRangeSquared) {
            m_uSubState = 1;
            pxLad->StopEyeGlow();
        } else if (m_fInStateTimer > 2.3f) {
            m_fInStateTimer = 0.0f;
            m_uSubState = 0;
            pxLad->StopEyeGlow();
            if (Asura_Random::GetInt(0, 5) == 0) {
                PlayAnim(0xd849c2b0, 0x80);    // "boss_lardlad_idle_roar"
                m_uSubState = 8;
                m_fInStateTimer = 0.0f;
            }
        }
        break;
    }
    case 6:
        m_fInStateTimer = 0.0f;
        m_uSubState = 7;
    case 7:
        pxLad->SetAnimToPlay(0);
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (HasUseAnimMoveFinished()) {
            m_pxBrain->ResetCodeAnimFlags();
            m_uSubState = 0;
        }
        break;
    case 8:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (m_fInStateTimer >= 0.7f && HasAnimFinished()) {
            m_uSubState = 0;
            m_fInStateTimer = 0.0f;
        }
        break;
    }
}
#pragma dont_inline reset

void Axon_Project_Behaviour_LardLad::UpdateStateAlerted(const float fTimeslice)
{
    if (CanSeeTarget(this) && m_uSubState != 2) {
        PlayAnim(0xd849c2b0, 0x80);    // "boss_lardlad_idle_roar"
        m_uSubState = 2;
        m_fInStateTimer = 0.0f;
        return;
    }
    switch (m_uSubState) {
    case 0:
        Stop();
        PlayAnim(0xee0bd0aa, 0x80);    // "boss_lardlad_idle_search"
        m_uSubState = 1;
        break;
    case 1:
        if (m_fInStateTimer > 3.0f) {
            if (CanHearTarget(this) && HasUseAnimMoveFinished()) {
                PlayAnim(0xd849c2b0, 0x80);    // "boss_lardlad_idle_roar"
                m_uSubState = 2;
                m_fInStateTimer = 0.0f;
                return;
            }
            Stop();
            PlayAnim(0xee0bd0aa, 0x80);    // "boss_lardlad_idle_search"
        }
        if (m_fInStateTimer > 6.0f)
            SwitchToState(LLS_GUARDING);
        break;
    case 2:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (m_fInStateTimer >= 0.7f && HasAnimFinished())
            SwitchToState(LLS_ATTACKING);
        break;
    }
}

void Axon_Project_Behaviour_LardLad::UpdateStateFlapOpen(const float fTimeslice)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    switch (m_uSubState) {
    case 0:
        PlayAnim(0x8de2f418, 0x80);    // "boss_lardlad_shutdown_enter"
        Stop();
        m_uSubState = 1;
        m_fInStateTimer = 0.0f;
        break;
    case 1:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (HasAnimFinished()) {
            PlayAnim(0xa9beaa94, 0x100);    // "boss_lardlad_shutdown_idle"
            m_uSubState = 2;
            m_fInStateTimer = 0.0f;
        }
        break;
    case 2:
        switch (pxLad->m_uFlapOpenState) {
        case 0:
            PlayAnim(0xa9bd23de, 0x80);    // "boss_lardlad_shutdown_exit"
            m_fInStateTimer = 0.0f;
            m_uSubState = 3;
            break;
        case 2:
            PlayAnim(0x444db12e, 0x80);    // "boss_lardlad_shutdown_damage_exit"
            m_fInStateTimer = 0.0f;
            m_uSubState = 3;
            break;
        case 3:
            m_fInStateTimer = 0.0f;
            m_uSubState = 4;
            break;
        }
        break;
    case 3:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (m_fInStateTimer > 0.5f && HasAnimFinished())
            SwitchToState(LLS_SWAP_ZONES);
        break;
    case 4:
        pxLad->MakeDeadByMessage(0);
        m_uSubState = 5;
        break;
    }
}

void Axon_Project_Behaviour_LardLad::UpdateStateSwapZones(const float fTimeslice)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    switch (m_uSubState) {
    case 0: {
        Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(m_pxBrain->m_uCurrentGuardZone);
        if (pxGuardZone) {
            Simp_ServerNode_OrientedNode *pxPreviousGuardPoint =
                (Simp_ServerNode_OrientedNode *)pxGuardZone->GetNearestGuardPoint(*pxLad->GetPosition(), true);
            if (pxPreviousGuardPoint) {
                m_uPreviousGuardPoint = pxPreviousGuardPoint->GetGuid();
                m_uCurrentGuardPoint = pxPreviousGuardPoint->GetLinkedGuardpointGuid(1);
                if (m_uCurrentGuardPoint == 999)
                    m_uCurrentGuardPoint = m_uPreviousGuardPoint;
                m_uSubState = 1;
                m_fInStateTimer = 0.0f;
            }
        }
        break;
    }
    case 1: {
        Asura_ServerEntity_Node *pxNode = Asura_ServerEntity_Node::FindNode(m_uCurrentGuardPoint);
        if (pxNode && GotoHere(pxNode->m_xPosition, false))
            m_uSubState = 2;
        break;
    }
    case 2:
        if (m_pxChild->m_bIsFinished) {
            Stop();
            SwitchToState(LLS_UNSET);
        } else if (m_pxChild->m_bIsInError) {
            Stop();
            if (!ChooseTurnAnimNeeded(m_pxBrain->m_xCurrentDestination))
                m_uSubState = 0;
            else
                m_uSubState = 3;
        }
        break;
    case 3:
        m_fInStateTimer = 0.0f;
        m_uSubState = 4;
    case 4:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (HasUseAnimMoveFinished()) {
            m_pxBrain->ResetCodeAnimFlags();
            if (GotoHere(m_pxBrain->m_xCurrentDestination, false))
                m_uSubState = 2;
            else
                m_uSubState = 0;
        }
        break;
    }
}

void Axon_Project_Behaviour_LardLad::UpdateStateFireAtBillboard(const float fTimeslice)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    switch (m_uSubState) {
    case 0: {
        Simp_ServerEntity_PhysicalObject *pxTarget = Simp_ServerEntity_PhysicalObject::FindEntity(m_uForcedTargetGuid);
        if (!pxTarget) {
            pxLad->m_uCurrentSelectedTargetGuid = ASURA_GUID_UNREGISTERED;
            Stop();
            SwitchToState(LLS_SWAP_ZONES);
        } else if (!ChooseTurnAnimNeeded(*pxTarget->GetPosition())) {
            m_uSubState = 1;
        } else {
            m_uSubState = 3;
        }
        break;
    }
    case 1:
        GotoHere(m_uForcedTargetGuid, true);
        m_fInStateTimer = 0.0f;
        m_fFireLaserTimer = 0.5f;
        m_uSubState = 2;
        pxLad->StartEyeGlow();
        break;
    case 2: {
        GotoHere(m_uForcedTargetGuid, true);
        m_fFireLaserTimer -= fTimeslice;
        if (m_fFireLaserTimer <= 0.0f) {
            m_fFireLaserTimer = 0.4f;
            Simp_ServerEntity_PhysicalObject *pxBillboard = Simp_ServerEntity_PhysicalObject::FindEntity(m_uForcedTargetGuid);
            if (pxBillboard)
                pxLad->FireLaser(*pxBillboard->GetPosition());
        }
        if (m_fInStateTimer > 2.3f) {
            pxLad->m_uCurrentSelectedTargetGuid = ASURA_GUID_UNREGISTERED;
            SwitchToState(LLS_UNSET);
            Simp_ServerEntity_Actor *pxActor = m_pxBrain->m_pxMyServerActor;
            if (pxActor)
                pxActor->PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_BROK_SCD_HIT_BILLBOARD_KRUSTYSPAWN);
        }
        break;
    }
    case 3:
        m_fInStateTimer = 0.0f;
        m_uSubState = 4;
    case 4:
        m_pxBrain->AddCodeAnimFlag(0x80);
        if (HasUseAnimMoveFinished()) {
            m_pxBrain->ResetCodeAnimFlags();
            m_uSubState = 0;
        }
        break;
    }
}

void Axon_Project_Behaviour_LardLad::PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags)
{
    static_cast<Simp_ServerActor_NPC *>(m_pxBrain->m_pxMyServerActor)->m_uAnimToPlay = uAnimHash;
    m_pxBrain->m_uCodeAnimFlags = 0;
    m_uCurrentAnimHash = uAnimHash;
    m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlags;
}

bool Axon_Project_Behaviour_LardLad::HasAnimFinished()
{
    Asura_AnimationController_Animation *pxAnim =
        m_pxBrain->m_pxMyClientActor->m_xShapeInstance.m_pxAnimation->GetControllerAnimationFromHash(m_uCurrentAnimHash);
    if (!pxAnim || pxAnim->IsFinished())
        return true;
    return false;
}

bool Axon_Project_Behaviour_LardLad::HasUseAnimMoveFinished()
{
    Simp_ClientEntity_Actor *pxClient = m_pxBrain->m_pxMyClientActor;
    if (pxClient && pxClient->m_pxMovementSystem && pxClient->m_pxMovementSystem->m_pxCurrentMove &&
        !pxClient->m_pxMovementSystem->m_pxCurrentMove->HasFinished())
        return false;
    return true;
}

unsigned int Axon_Project_Behaviour_LardLad::ConvertMetaGuidToActualGuid(unsigned int uMetaGuid)
{
    unsigned int uActualGuid = ASURA_GUID_UNREGISTERED;
    if (uMetaGuid != ASURA_GUID_UNREGISTERED) {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(uMetaGuid);
        if (pxPlayer && pxPlayer->IsActive())
            uActualGuid = pxPlayer->GetGuid();
        Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindBuddyForMetaGUID(uMetaGuid);
        if (pxNPC && pxNPC->IsActive())
            uActualGuid = pxNPC->GetGuid();
    }
    return uActualGuid;
}

Axon_Knowledge *Axon_Project_Behaviour_LardLad::GetTargetKnowledge(const unsigned int uMetaGuid, const bool bCheckHearing)
{
    Axon_Knowledge *pxKnowledge = 0;
    Axon_Project_Sense_Vision *pxVision = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectVision;
    if (pxVision && uMetaGuid != ASURA_GUID_UNREGISTERED)
        pxKnowledge = pxVision->GetThreatKnowledgeOnGuid(ConvertMetaGuidToActualGuid(uMetaGuid));
    if (!pxKnowledge && bCheckHearing) {
        Axon_Project_Sense_Hearing *pxHearing = m_pxBrain->m_pxKnowledgeSystem->m_pxProjectHearing;
        if (pxHearing && uMetaGuid != ASURA_GUID_UNREGISTERED)
            return pxHearing->GetThreatKnowledgeOnGuid(ConvertMetaGuidToActualGuid(uMetaGuid));
    }
    return pxKnowledge;
}

unsigned int Axon_Project_Behaviour_LardLad::GetTarget()
{
    int iWhoDoITarget = 0;
    Axon_Knowledge *pxKnowledge = GetTargetKnowledge(2011, true);
    if (pxKnowledge) {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor && pxKnowledge->m_fDistance <= 40.0f && pxActor->IsActive() && pxActor->m_fHealth > 0.01f)
            iWhoDoITarget |= 1;
    }
    pxKnowledge = GetTargetKnowledge(2010, true);
    if (pxKnowledge) {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor && pxKnowledge->m_fDistance < 40.0f && pxActor->IsActive() && pxActor->m_fHealth > 0.01f)
            iWhoDoITarget |= 2;
    }
    switch (iWhoDoITarget) {
    case 0:
        return 999;
    case 1:
        return 2011;
    case 2:
        return 2010;
    case 3:
        return (Asura_Random::GetInt(0, 1) > 0) ? 2011 : 2010;
    }
    return 999;
}

// Leaving the attack or billboard states puts out the head aim and eye glow. Leaving the zone swap targets the
// next hatch. Entering a state announces it, and the zone swap moves the brain to the other guard zone.
void Axon_Project_Behaviour_LardLad::SwitchToState(const LardLadState eState)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    if (m_eState == LLS_ATTACKING || m_eState == LLS_FIRE_AT_BILLBOARD) {
        pxLad->SetUseHeadAimEuler(false);
        pxLad->StopEyeGlow();
    } else if (m_eState == LLS_SWAP_ZONES) {
        pxLad->SetNextFlapAsTargetable();
    }
    m_fInStateTimer = 0.0f;
    m_eState = eState;
    m_uSubState = 0;
    if (m_pxBrain && pxLad) {
        switch (eState) {
        case LLS_ATTACKING:
            pxLad->PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LL_SEARCH_ENDS);
            break;
        case LLS_ALERTED:
            pxLad->PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LL_SEARCH_MODE_START);
            break;
        case LLS_SWAP_ZONES:
            if (m_pxBrain->m_uCurrentGuardZone == 100962)
                m_pxBrain->m_uCurrentGuardZone = 100367;
            else
                m_pxBrain->m_uCurrentGuardZone = 100962;
            break;
        }
    }
}

// The get-to child that does the walking. Starts paused, with the actor standing still.
bool Axon_Project_Behaviour_LardLad::CreateGetToBehaviour()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxMessage) {
        Axon_Msg_Create_Movement_Behaviour *pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_fRange = 0.4f;
            pxData->m_uTargetGuid = ASURA_GUID_UNREGISTERED;
            pxData->m_xPosition = *m_pxBrain->m_pxMyServerActor->GetPosition();
            pxData->m_bWalkDontRun = true;
            Axon_Behaviour *pxNewBehaviour = m_pxBrain->CreateBehaviour(1003, pxMessage);
            Asura_Network::DestroyMessage(pxMessage);
            if (pxNewBehaviour) {
                ((Axon_Project_Behaviour_Shared_GetToPosition *)pxNewBehaviour)->m_bUseLardLadLinks = true;
                if (pxNewBehaviour->DoActivate()) {
                    LinkChild(pxNewBehaviour);
                    m_pxGetToBehaviour = (Axon_Project_Behaviour *)pxNewBehaviour;
                    if (!pxNewBehaviour->m_bIsPaused) {
                        pxNewBehaviour->DoPause();
                        m_pxBrain->StandStill();
                    }
                    return true;
                }
            }
        }
    }
    return false;
}

bool Axon_Project_Behaviour_LardLad::GotoHere(unsigned int uGuid, bool bWalkDontRun)
{
    Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(uGuid);
    if (pxActor) {
        Asura_Vector_3 xPosition = *pxActor->GetPosition();
        return GotoHere(xPosition, bWalkDontRun);
    }
    return false;
}

// The get-to child's destination.
static inline void SetDestination(Axon_Project_Behaviour_Shared_GetToPosition *pxGetTo, const Asura_Vector_3 xDestination)
{
    pxGetTo->m_xFinalDestination = xDestination;
}

// Sends the get-to child to a position and lets it run. The shovers push actors out of the way while walking.
bool Axon_Project_Behaviour_LardLad::GotoHere(const Asura_Vector_3 &xPosition, bool bWalkDontRun)
{
    SetDestination((Axon_Project_Behaviour_Shared_GetToPosition *)m_pxGetToBehaviour, xPosition);
    if (!((Axon_Project_Behaviour_Shared_GetToPosition *)m_pxGetToBehaviour)->SetRoute())
        return false;
    if (m_pxGetToBehaviour->m_bIsPaused)
        m_pxGetToBehaviour->DoUnpause();
    m_pxGetToBehaviour->m_bIsFinished = false;
    m_pxGetToBehaviour->m_bIsInError = false;
    ((Axon_Project_Behaviour_Shared_GetToPosition *)m_pxGetToBehaviour)->m_bWalkDontRun = bWalkDontRun;
    static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor)->SwitchOnShovers();
    return true;
}

// Pauses the get-to child, stands still and drops the code animations.
void Axon_Project_Behaviour_LardLad::Stop()
{
    if (m_pxGetToBehaviour && !m_pxGetToBehaviour->m_bIsPaused)
        m_pxGetToBehaviour->DoPause();
    m_pxBrain->StandStill();
    m_pxBrain->m_uCodeAnimFlags = 0;
    static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor)->SwitchOffShovers();
}

// Stops and plays a turn animation as a code animation.
static inline void PlayTurnAnim(Axon_Project_Behaviour_LardLad *pxThis, Simp_ServerActor_LardLad *pxLad, unsigned int uAnim)
{
    pxThis->Stop();
    pxLad->SetAnimToPlay(uAnim);
    pxThis->m_pxBrain->AddCodeAnimFlag(0x80);
    pxThis->m_fInStateTimer = 0.0f;
}

// Plays a turn animation (back or front, left or right) when the target isn't ahead. True if one started.
bool Axon_Project_Behaviour_LardLad::ChooseTurnAnimNeeded(const Asura_Vector_3 &xTarget)
{
    Simp_ServerActor_LardLad *pxLad = static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor);
    Asura_Matrix_3x3 xOrientation = *pxLad->GetOrientation();
    Asura_Vector_3 xFacing(xOrientation.e13, 0.0f, xOrientation.e33);
    xFacing.Normalise();
    Asura_Vector_3 xDelta = xTarget - *pxLad->GetPosition();
    float fTargetHeading = Asura_Maths::ArcTangent(xDelta.x, xDelta.z);
    Asura_Euler_3 xEuler;
    xEuler.FromMatrix(*static_cast<Simp_ServerActor_LardLad *>(m_pxBrain->m_pxMyServerActor)->GetOrientation());
    float fAng = fTargetHeading - xEuler.y;
    float fTwoPi = 6.2831855f;
    fAng = (float)fmod(fAng, fTwoPi);
    if (fAng < -3.1415927f)
        fAng += fTwoPi;
    else if (fAng >= 3.1415927f)
        fAng -= fTwoPi;
    xDelta.y = 0.0f;
    xDelta.Normalise();
    float fDot = PSVECDotProduct((const Vec *)&xFacing, (const Vec *)&xDelta);
    if (fDot > 0.5)
        return false;
    if (fDot > 0.0f) {
        if (fAng > 0.0f) {
            PlayTurnAnim(this, pxLad, 0x6b3e9ffb);    // "boss_lardlad_idle_turn_45right"
            return true;
        }
        PlayTurnAnim(this, pxLad, 0x1c390a48);    // "boss_lardlad_idle_turn_45left"
        return true;
    }
    if (fAng > 0.0f) {
        PlayTurnAnim(this, pxLad, 0x6b358d25);    // "boss_lardlad_idle_turn_90right"
        return true;
    }
    PlayTurnAnim(this, pxLad, 0x247acfde);    // "boss_lardlad_idle_turn_90left"
    return true;
}
