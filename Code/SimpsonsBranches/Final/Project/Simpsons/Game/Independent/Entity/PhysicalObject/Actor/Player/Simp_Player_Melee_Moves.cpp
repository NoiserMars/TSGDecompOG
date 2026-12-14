// Player melee moves. Punches chain into a three-punch combo through short run-out windows; the combo can end in a
// jump finish. Radial attack = each player's special (Bart's Bartman, Lisa's sax, Marge's horn). Jump attack hits
// from the air. Damage and reach from the player's metrics.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Player_Melee_Moves.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_ClientEntity_Lisa.h"
#include "Simp_ClientEntity_Marge.h"
#include "Simp_Player_Metrics.h"
#include "Simp_Movement_System.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Asura_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_Physics_Object.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Timers.h"
#include "Asura_Sound_Event_System.h"

// How long after a punch's run-out starts the next punch can still continue the combo, and how long Lisa plays.
static float dbg_fPunchRunExitAllowedComboTime = 0.5f;
static float dbg_fPunchRunExit2AllowedComboTime = 0.5f;
static float dbg_fLisaRadialAttackTime = 1.5f;

static inline float Min(float fA, float fB)
{
    return fA < fB ? fA : fB;
}

static inline float Max(float fA, float fB)
{
    return fA > fB ? fA : fB;
}

void Simp_Player_Move_Melee::FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData)
{
    if (!pxData)
        return;
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (!pxPlayer) {
        Simp_Move_Melee::FillInBeginMeleeMessageData(pxData);
        return;
    }
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    pxData->m_fDamage = xMetrics->m_fNormalPunchDamage;
    pxData->m_fRange = xMetrics->m_fNormalPunchRange;
    pxData->m_fMinRange = 0.0f;
    pxData->m_fHeight = xMetrics->m_fNormalPunchHeight;
    pxData->m_fHalfAngleWidth = xMetrics->m_fNormalPunchHalfAngle;
    pxData->m_uDamageFlags = 8;
    pxData->m_eDamageType = SIMP_DT_NORMAL;
    pxData->m_fPowerCost = 0.0f;
    pxData->m_bEndImmediately = true;
    pxData->m_eRumbleEffect = 0;
}

Simp_Move_Punch::Simp_Move_Punch(Simp_Movement_System *pxParentSystem)
    : Simp_Player_Move_Melee(pxParentSystem, 0xe3f7c0c6)    // "Simp_Move_Punch"
{
    m_bIsBuddyAI = false;
    m_uAnimID = 30;
    m_bUseOwnerOri = true;
    m_bPreventTarget = false;
}

// Player's first punch button, or the AI's punch request for a buddy.
bool Simp_Move_Punch::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!m_bIsBuddyAI) {
        Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
        if (pxPlayer && pxPlayer->IsPlayerPunch1Requested())
            return Simp_Move::ShouldStart(pxStartMsg);
    } else {
        Simp_ClientEntity_Actor *pxBuddy = m_pxParentSystem->GetOwner();
        if (pxBuddy && pxBuddy->IsPunchRequested())
            return Simp_Move::ShouldStart(pxStartMsg);
    }
    return false;
}

bool Simp_Move_Punch::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    m_bAlwaysCheckNextMoves = false;
    if (!m_bIsBuddyAI)
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_MELEE);
    return true;
}

// Once the punch animation hits its combo point, the next moves are checked every frame.
Simp_Move *Simp_Move_Punch::Update()
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation && (pxAnimation->GetFlagsForAllAnimsLastFrame() & 8))
            m_bAlwaysCheckNextMoves = true;
    }
    return Simp_Move_Melee::Update();
}

Simp_Move_Punch_RunExit::Simp_Move_Punch_RunExit(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xe62077b0)    // "Simp_Move_Punch_RunExit"
{
    m_uAnimID = 31;
    m_bUseOwnerOri = true;
    m_bPreventTarget = false;
    m_bAlwaysCheckNextMoves = true;
    m_fContinueComboTimer = 0.0f;
}

// Runs out of the punch once the player moves and the animation reaches its combo point.
bool Simp_Move_Punch_RunExit::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer && pxPlayer->m_fControlSpeed > 0.5f) {
        Asura_Animation *pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation && (pxAnimation->GetFlagsForAllAnimsLastFrame() & 8)) {
            m_fContinueComboTimer = 0.0f;
            m_bAlwaysCheckNextMoves = true;
            return Simp_Move::ShouldStart(pxStartMsg);
        }
    }
    return false;
}

Simp_Move *Simp_Move_Punch_RunExit::Update()
{
    if (m_fContinueComboTimer < dbg_fPunchRunExitAllowedComboTime) {
        m_fContinueComboTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fContinueComboTimer >= dbg_fPunchRunExitAllowedComboTime)
            m_bAlwaysCheckNextMoves = false;
    }
    return Simp_Move::Update();
}

// After the combo window, a punch request or slowing down ends the run-out.
bool Simp_Move_Punch_RunExit::HasFinished() const
{
    if (m_fContinueComboTimer >= dbg_fPunchRunExitAllowedComboTime) {
        Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
        if (pxPlayer && (pxPlayer->IsPunchRequested() || pxPlayer->m_fControlSpeed < 0.3f))
            return true;
    }
    return Simp_Move::HasFinished();
}

Simp_Move_Punch_Combo_2::Simp_Move_Punch_Combo_2(Simp_Movement_System *pxParentSystem)
    : Simp_Player_Move_Melee(pxParentSystem, 0xc2565348)    // "Simp_Move_Punch_Combo_2"
{
    m_bIsBuddyAI = false;
    m_uAnimID = 32;
    m_bPreventTarget = false;
    m_bUseOwnerOri = true;
}

// Player's second punch button, or the AI's combo request for a buddy.
bool Simp_Move_Punch_Combo_2::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!m_bIsBuddyAI) {
        Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
        if (pxPlayer && pxPlayer->IsPlayerPunch2Requested()) {
            m_bAlwaysCheckNextMoves = false;
            return Simp_Move::ShouldStart(pxStartMsg);
        }
    } else {
        Simp_ClientEntity_Actor *pxBuddy = m_pxParentSystem->GetOwner();
        if (pxBuddy && pxBuddy->m_bComboRequested) {
            if (Simp_Move::ShouldStart(pxStartMsg)) {
                pxBuddy->m_bComboRequested = false;
                return true;
            }
            return false;
        }
    }
    return false;
}

Simp_Move *Simp_Move_Punch_Combo_2::Update()
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation && (pxAnimation->GetFlagsForAllAnimsLastFrame() & 8))
            m_bAlwaysCheckNextMoves = true;
    }
    return Simp_Move_Melee::Update();
}

Simp_Move_Punch_Combo_2_RunExit::Simp_Move_Punch_Combo_2_RunExit(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0xd88d6832)    // "Simp_Move_Punch_Combo_2_RunExit"
{
    m_uAnimID = 33;
    m_bUseOwnerOri = true;
    m_bPreventTarget = false;
    m_bAlwaysCheckNextMoves = true;
    m_fContinueComboTimer = 0.0f;
}

bool Simp_Move_Punch_Combo_2_RunExit::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer && pxPlayer->m_fControlSpeed > 0.5f) {
        Asura_Animation *pxAnimation = pxPlayer->m_xShapeInstance.m_pxAnimation;
        if (pxAnimation && (pxAnimation->GetFlagsForAllAnimsLastFrame() & 8)) {
            m_fContinueComboTimer = 0.0f;
            m_bAlwaysCheckNextMoves = true;
            return Simp_Move::ShouldStart(pxStartMsg);
        }
    }
    return false;
}

Simp_Move *Simp_Move_Punch_Combo_2_RunExit::Update()
{
    if (m_fContinueComboTimer < dbg_fPunchRunExit2AllowedComboTime) {
        m_fContinueComboTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fContinueComboTimer >= dbg_fPunchRunExit2AllowedComboTime)
            m_bAlwaysCheckNextMoves = false;
    }
    return Simp_Move::Update();
}

bool Simp_Move_Punch_Combo_2_RunExit::HasFinished() const
{
    if (m_fContinueComboTimer >= dbg_fPunchRunExit2AllowedComboTime) {
        Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
        if (pxPlayer && (pxPlayer->IsPunchRequested() || pxPlayer->m_fControlSpeed < 0.3f))
            return true;
    }
    return Simp_Move::HasFinished();
}

Simp_Move_Punch_Combo_3::Simp_Move_Punch_Combo_3(Simp_Movement_System *pxParentSystem)
    : Simp_Player_Move_Melee(pxParentSystem, 0xc2565349)    // "Simp_Move_Punch_Combo_3"
{
    m_bIsBuddyAI = false;
    m_uAnimID = 34;
    m_bPreventTarget = false;
    m_bUseOwnerOri = true;
}

bool Simp_Move_Punch_Combo_3::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!m_bIsBuddyAI) {
        Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
        if (pxPlayer && pxPlayer->IsPlayerPunch3Requested())
            return Simp_Move::ShouldStart(pxStartMsg);
    } else {
        Simp_ClientEntity_Actor *pxBuddy = m_pxParentSystem->GetOwner();
        if (pxBuddy && pxBuddy->m_bComboRequested) {
            if (Simp_Move::ShouldStart(pxStartMsg)) {
                pxBuddy->m_bComboRequested = false;
                return true;
            }
            return false;
        }
    }
    return false;
}

void Simp_Move_Punch_Combo_3::FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData)
{
    if (!pxData)
        return;
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (!pxPlayer) {
        Simp_Player_Move_Melee::FillInBeginMeleeMessageData(pxData);
        return;
    }
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    pxData->m_fDamage = xMetrics->m_fComboEndPunchDamage;
    pxData->m_fRange = xMetrics->m_fComboEndPunchRange;
    pxData->m_fMinRange = 0.0f;
    pxData->m_fHeight = xMetrics->m_fComboEndPunchHeight;
    pxData->m_fHalfAngleWidth = xMetrics->m_fComboEndPunchHalfAngle;
    pxData->m_uDamageFlags = 9;
    pxData->m_eDamageType = SIMP_DT_NORMAL;
    pxData->m_fPowerCost = 0.0f;
    pxData->m_bEndImmediately = true;
    pxData->m_eRumbleEffect = 5;
}

Simp_Move_Punch_Combo_Jump::Simp_Move_Punch_Combo_Jump(Simp_Movement_System *pxParentSystem)
    : Simp_Player_Move_Melee(pxParentSystem, 0x3be0c158)    // "Simp_Move_Punch_Combo_Jump"
{
    m_uAnimID = 62;
    m_bPreventTarget = false;
    m_bUseOwnerOri = true;
}

// Jump request with enough power for the finish.
bool Simp_Move_Punch_Combo_Jump::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer && pxPlayer->m_bJumpRequested && pxPlayer->m_fPower >= 10.0f)
        return Simp_Move::ShouldStart(pxStartMsg);
    return false;
}

void Simp_Move_Punch_Combo_Jump::FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData)
{
    if (!pxData)
        return;
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (!pxPlayer) {
        Simp_Player_Move_Melee::FillInBeginMeleeMessageData(pxData);
        return;
    }
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    pxData->m_fDamage = xMetrics->m_fComboEndJumpDamage;
    pxData->m_fRange = xMetrics->m_fComboEndJumpRange;
    pxData->m_fMinRange = 0.0f;
    pxData->m_fHeight = xMetrics->m_fComboEndJumpHeight;
    pxData->m_fHalfAngleWidth = xMetrics->m_fComboEndJumpHalfAngle;
    pxData->m_uDamageFlags = 1034;
    pxData->m_eDamageType = SIMP_DT_NORMAL;
    pxData->m_fPowerCost = 10.0f;
    pxData->m_bEndImmediately = true;
    pxData->m_eRumbleEffect = 5;
}

Simp_Move_Radial_Attack::Simp_Move_Radial_Attack(Simp_Movement_System *pxParentSystem)
    : Simp_Player_Move_Melee(pxParentSystem, 0x3bc33800)    // "Simp_Move_Radial_Attack"
{
    m_iSoundHandle = -1;
    m_uAnimID = 61;
    m_bPreventTarget = false;
}

// Radial attack button, while the attack is available and the player has the power for it.
bool Simp_Move_Radial_Attack::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (!pxPlayer)
        return false;
    if (!pxPlayer->IsPlayerRadialAttackRequested() || !pxPlayer->IsRadialAttackAvailable())
        return false;
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    if (pxPlayer->m_fPower < xMetrics->m_fRadialAttackPowerCost)
        return false;
    return Simp_Move::ShouldStart(pxStartMsg);
}

// Bart turns into Bartman. Lisa plays her saxophone (the move loops while she plays). Marge raises her horn and drops
// the animation's leftover horn controller.
bool Simp_Move_Radial_Attack::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        if (pxOwner->m_eCharacterType == SIMP_CHARACTER_TYPE_BART) {
            static_cast<Simp_ClientEntity_Bart *>(pxOwner)->SetForceUseV2Cape(true);
            static_cast<Simp_ClientEntity_Bart *>(pxOwner)->RequestBartman();
        } else if (pxOwner->m_eCharacterType == SIMP_CHARACTER_TYPE_LISA) {
            m_bPreventWeapon = false;
            m_bLoopAnim = true;
            static_cast<Simp_ClientEntity_Lisa *>(pxOwner)->AttachSax(true);
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xdd679b82, false);    // "char_lisa_sax_spin"
            Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSoundHandle, pxOwner->GetCurrentPosition(), 1.0f);
        } else if (pxOwner->m_eCharacterType == SIMP_CHARACTER_TYPE_MARGE) {
            m_bPreventWeapon = false;
            if (!static_cast<Simp_ClientEntity_Marge *>(pxOwner)->m_pxHornAnimation)
                static_cast<Simp_ClientEntity_Marge *>(pxOwner)->AttachHorn(true);
            Asura_AnimTable *pxAnimTable = pxOwner->m_pxAnimTable;
            Asura_Animation *pxAnimation = pxOwner->m_xShapeInstance.m_pxAnimation;
            if (pxAnimation && pxAnimTable) {
                unsigned int uAnimID = pxAnimTable->GetAnimID(pxOwner->GetCurrentAnimTablePage(), 145, 0);
                if (pxAnimation->GetControllerAnimationFromHash(uAnimID))
                    pxAnimation->DestroyController(uAnimID);
            }
        }
    }
    return Simp_Move::Start(pxStartMsg);
}

// Lisa's looping attack ends after her playing time.
bool Simp_Move_Radial_Attack::HasFinished() const
{
    if (m_bLoopAnim)
        return m_fLifetimeTimer >= dbg_fLisaRadialAttackTime;
    return Simp_Move::HasFinished();
}

void Simp_Move_Radial_Attack::Finish()
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        if (pxOwner->m_eCharacterType == SIMP_CHARACTER_TYPE_BART) {
            static_cast<Simp_ClientEntity_Bart *>(pxOwner)->SetForceUseV2Cape(false);
        } else if (pxOwner->m_eCharacterType == SIMP_CHARACTER_TYPE_LISA) {
            static_cast<Simp_ClientEntity_Lisa *>(pxOwner)->DetachSax(true);
            Asura_Sound_Event_System::Stop(m_iSoundHandle);
        } else if (pxOwner->m_eCharacterType == SIMP_CHARACTER_TYPE_MARGE) {
            static_cast<Simp_ClientEntity_Marge *>(pxOwner)->DetachHorn(true);
        }
    }
    Simp_Move_Melee::Finish();
}

// Homer's and Marge's radial attacks are a short-range blast all round. The others reach the metric range in front.
void Simp_Move_Radial_Attack::FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData)
{
    if (!pxData)
        return;
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (!pxPlayer) {
        Simp_Player_Move_Melee::FillInBeginMeleeMessageData(pxData);
        return;
    }
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    pxData->m_fDamage = xMetrics->m_fRadialAttackDamage;
    pxData->m_fHeight = xMetrics->m_fRadialAttackHeight;
    pxData->m_uDamageFlags = 11;
    pxData->m_eDamageType = SIMP_DT_NORMAL;
    pxData->m_fPowerCost = xMetrics->m_fRadialAttackPowerCost;
    pxData->m_bEndImmediately = false;
    pxData->m_eRumbleEffect = 10;
    if (pxPlayer->m_eCharacterType != SIMP_CHARACTER_TYPE_HOMER && pxPlayer->m_eCharacterType != SIMP_CHARACTER_TYPE_MARGE) {
        pxData->m_fRange = xMetrics->m_fRadialAttackRange;
        pxData->m_fMinRange = 0.0f;
        pxData->m_fHalfAngleWidth = 3.14159274f;
    } else {
        pxData->m_fRange = 12.0f;
        pxData->m_fMinRange = 6.0f;
        pxData->m_fHalfAngleWidth = 0.2f;
    }
    pxPlayer->FireRadialPFX();
}

Simp_Move_Melee_Idle::Simp_Move_Melee_Idle(Simp_Movement_System *pxParentSystem)
    : Simp_Move(pxParentSystem, 0x6bf41327)    // "Simp_Move_Melee_Idle"
{
    m_uAnimID = 29;
    m_bAlwaysCheckNextMoves = true;
    m_bUseOwnerOri = true;
    m_bLoopAnim = true;
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
    m_bPreventFire = false;
}

// Standing still after a finished move, with no punch request.
bool Simp_Move_Melee_Idle::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::ShouldStart(pxStartMsg))
        return false;
    Simp_Move *pxCurrentMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxCurrentMove && !pxCurrentMove->HasFinished())
        return false;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer) {
        float fControlSpeed = pxPlayer->m_fControlSpeed;
        if (0.0f == fControlSpeed && !pxPlayer->IsPlayerPunch1Requested() && !pxPlayer->IsPlayerPunch2Requested() &&
            !pxPlayer->IsPlayerPunch3Requested())
            return true;
    }
    return false;
}

bool Simp_Move_Melee_Idle::HasFinished() const
{
    if (Simp_Move::HasFinished())
        return true;
    if (m_fLifetimeTimer > 5.0f)
        return true;
    Simp_ClientEntity_Player *pxPlayer = static_cast<Simp_ClientEntity_Player *>(m_pxParentSystem->GetOwner());
    if (pxPlayer && pxPlayer->m_fControlSpeed > 0.0f)
        return true;
    return false;
}

Simp_Move_JumpAttack::Simp_Move_JumpAttack(Simp_Movement_System *pxParentSystem)
    : Simp_Player_Move_Melee(pxParentSystem, 0x7b7de75e)    // "Simp_Move_JumpAttack"
{
    m_uAnimID = 59;
    m_bAlwaysCheckNextMoves = true;
    m_bHoldAnimAtEnd = true;
    m_bUseOwnerOri = true;
    m_bPreventTarget = false;
    m_bPreventWeapon = false;
}

// Punch request in the air, once a jump allows the kick.
bool Simp_Move_JumpAttack::ShouldStart(const Simp_Msg_Move_Start *pxStartMsg)
{
    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(m_pxParentSystem->GetOwnerGuid());
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxPlayer) {
        if (!pxPlayer->IsPlayerPunch1Requested() && !pxPlayer->IsPlayerPunch2Requested() &&
            !pxPlayer->IsPlayerPunch3Requested())
            return false;
    } else if (pxOwner) {
        if (!pxOwner->IsPunchRequested())
            return false;
    } else {
        return false;
    }
    Simp_Move *pxCurrentMove = m_pxParentSystem->m_pxCurrentMove;
    if (pxCurrentMove) {
        if (pxCurrentMove->m_uHash == 0x1b5b7f1a) {
            if (!static_cast<Simp_Move_StartJump *>(pxCurrentMove)->IsKickAvailable())
                return false;
        } else if (pxCurrentMove->m_uHash == 0xd1f04f3d) {
            if (!static_cast<Simp_Move_InAirJump *>(pxCurrentMove)->IsKickAvailable())
                return false;
        }
    }
    if (pxOwner && pxOwner->m_pxDynamicObject && !pxOwner->m_pxDynamicObject->IsInContactWithFloor())
        return Simp_Move::ShouldStart(pxStartMsg);
    return false;
}

// Attack starts with no horizontal speed and never rising.
bool Simp_Move_JumpAttack::Start(const Simp_Msg_Move_Start *pxStartMsg)
{
    if (!Simp_Move::Start(pxStartMsg))
        return false;
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        Asura_Physics_Object *pxPhysicsObject = pxOwner->m_pxDynamicObject;
        if (pxPhysicsObject) {
            Asura_Vector_3 xJumpVelocity;
            pxPhysicsObject->GetActorJumpVelocity(xJumpVelocity);
            xJumpVelocity.z = 0.0f;
            xJumpVelocity.x = 0.0f;
            xJumpVelocity.y = Max(xJumpVelocity.y, 0.0f);
            pxPhysicsObject->SetActorJumpVelocity(xJumpVelocity);
        }
    }
    return true;
}

Simp_Move *Simp_Move_JumpAttack::Update()
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        Asura_Physics_Object *pxPhysicsObject = pxOwner->m_pxDynamicObject;
        if (pxPhysicsObject) {
            Asura_Vector_3 xVelocity;
            pxPhysicsObject->GetActorJumpVelocity(xVelocity);
            xVelocity.y = Min(xVelocity.y, 10.0f);
            pxPhysicsObject->SetActorJumpVelocity(xVelocity);
        }
    }
    return Simp_Move_Melee::Update();
}

// Forwards along the owner's facing.
void Simp_Move_JumpAttack::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    Simp_ClientEntity_Actor *pxOwner = m_pxParentSystem->GetOwner();
    if (pxOwner) {
        Asura_Matrix_3x3 xOrient = *pxOwner->GetCurrentOrientation();
        xVelocity.x = xOrient.e13;
        xVelocity.y = xOrient.e23;
        xVelocity.z = xOrient.e33;
        xVelocity *= 4.0f;
    } else {
        Simp_Move::GetVelocity(xVelocity);
    }
}

void Simp_Move_JumpAttack::FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *pxData)
{
    if (!pxData)
        return;
    Simp_ClientEntity_Player *pxPlayer = FindMoveEntity<Simp_ClientEntity_Player>(m_pxParentSystem->GetOwnerGuid());
    if (!pxPlayer) {
        Simp_Player_Move_Melee::FillInBeginMeleeMessageData(pxData);
        return;
    }
    const Simp_Player_Metrics *xMetrics = pxPlayer->GetMetrics();
    pxData->m_fDamage = xMetrics->m_fJumpAttackDamage;
    pxData->m_fRange = xMetrics->m_fJumpAttackRange;
    pxData->m_fMinRange = 0.0f;
    pxData->m_fHeight = xMetrics->m_fJumpAttackHeight;
    pxData->m_fHalfAngleWidth = xMetrics->m_fJumpAttackHalfAngle;
    pxData->m_uDamageFlags = 10;
    pxData->m_eDamageType = SIMP_DT_NORMAL;
    pxData->m_fPowerCost = 0.0f;
    pxData->m_bEndImmediately = false;
    pxData->m_eRumbleEffect = 0;
}
