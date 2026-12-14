// Client half of a player character; base of client Bart, Homer, Lisa, Marge and Maggie. Owner's controls -> requests
// (moves, jumps, punches, radial attack, use, player switch); target picking. Runs the player's game camera and
// thought bubble, jump metrics, debug console switches. Moves the buddy along with the player when it falls behind.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Player.h"
#include "Simp_Player_ControlData.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ClientEntity_UsableObject.h"
#include "Simp_ClientEntity_Interactive.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_Moves.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Player_Melee_Moves.h"
#include "Simp_Player_Pole_Moves.h"
#include "Simp_Player_Ladder_Moves.h"
#include "Simp_Player_Ledge_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_Player_HUD.h"
#include "Simp_Generic_HUD.h"
#include "Simp_ThoughtBubble.h"
#include "Simp_Settings.h"
#include "Simp_GameCamera.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Timers.h"
#include "Asura_Render.h"
#include "Asura_CommandConsole.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "MSL_math.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Quat_ToEuler.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Camera.h"
#include "Asura_Viewport.h"
#include "Asura_Hierarchy.h"
#include "Asura_Collision_Object.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Teleport_Messages.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Player_Message.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Pickups.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_Menus.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Asura_Random.h"
#include "Asura_AnimTable.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }
inline Simp_Move *Simp_Movement_System::GetCurrentMove() { return m_pxCurrentMove; }

// Metrics a player starts with, before its blueprint's metrics are read.
Simp_Player_Metrics Simp_ClientEntity_Player::s_xDefaultPlayerMetrics = {
    2.0f, 3.0f, 0.5f, 2.0f, 3.0f, 0.8f, 3.6f, 0.9f, 1.75f, 5.6f, 17.0f, 0.2f, 3.0f, 1.8f, 360.0f, 0.2f, 0.1f, 720.0f,
    { 100.0f, 150.0f, 200.0f, 250.0f },
    15.0f, 1.6f, 1.5f, 0.385f, 75.0f, 1.8f, 1.5f, 0.285f, 75.0f, 2.2f, 1.5f, 0.285f, 160.0f, 2.5f, 1.5f, 50.0f, 45.0f,
    1.5f, 2.0f, 0.285f
};

// Debug console switches.
bool Simp_ClientEntity_Player::s_bShowPlayerStats;
bool Simp_ClientEntity_Player::s_bShowAnims;
bool Simp_ClientEntity_Player::s_bShowAttachments;
bool Simp_ClientEntity_Player::s_bFlyPlayer;
bool Simp_ClientEntity_Player::s_bFlyPlayerWithoutCollisions;
bool Simp_ClientEntity_Player::s_bTeleportFriendlies;
bool Simp_ClientEntity_Player::s_bFlyCamera;
bool Simp_ClientEntity_Player::s_bInvisibleToAI;
bool Simp_ClientEntity_Player::s_bRenderFeetPos;
// Server actor's allegiance while the player is invisible to the AI (-1 when it isn't).
int Simp_ClientEntity_Player::s_iStoredAllegiance = -1;
float Simp_ClientEntity_Player::s_fFlySpeed = 15.0f;
// Physics body is a stack of spheres (otherwise a box).
static bool dbg_bUseSphereStack = true;
// The player in DDR (dance) mode, 999 for none.
unsigned int Simp_ClientEntity_Player::s_uCurrentDDRPlayer = 999;

template <> inline Asura_Hashed_List<Simp_ClientEntity_Player>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Player> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Player>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client player.
Asura_Hashed_List<Simp_ClientEntity_Player> Simp_ClientEntity_Player::s_xList(1);

Simp_ClientEntity_Player::Simp_ClientEntity_Player()
    : m_uOwnerGUID(ASURA_GUID_UNREGISTERED), m_fOrientY(0.0f), m_bNeedToSetCamIdx(true), m_uTargetGuid(ASURA_GUID_UNREGISTERED), m_uLockedGuid(ASURA_GUID_UNREGISTERED),
      m_uLastLockedGuid(ASURA_GUID_UNREGISTERED), m_fTargetAngle(0.0f), m_fTargetPitch(0.0f), m_uMeleeGuid(ASURA_GUID_UNREGISTERED), m_fMeleeAngle(0.0f),
      m_fTargetStateTimer(0.0f), m_fLastTargetFlickTime(0.0f), m_fRadialChargeTime(0.0f),
      m_xRequestedAirVel(Asura_Maths::ZeroVector2), m_fRequestedAirOrientY(0.0f), m_fControlSpeed(0.0f),
      m_fControlOrientY(0.0f), m_xControlDirection(Asura_Maths::ZeroVector2),
      m_xWorldspaceControlDir(Asura_Maths::ZeroVector3), m_fControlLookHorizontal(0.0f), m_fControlLookVertical(0.0f),
      m_xAirbourneControlOverride(Asura_Maths::ZeroVector2), m_uJumpCount(0), m_iThoughtBubbleTextureIndex(0),
      m_fLastJumpHeight(0.0f), m_fLastInAirJumpHeight(0.0f), m_xStartJumpPosition(Asura_Maths::ZeroVector3),
      m_fLastJumpDistance(0.0f), m_fLastInAirJumpDistance(0.0f), m_xStartInAirJumpPosition(Asura_Maths::ZeroVector3),
      m_pxGameCamera(0), m_fCameraPitchBias(0.0f), m_uPlayerFlags(0), m_iRadialChargeSoundHandle(-1),
      m_iRadialChargedSoundHandle(-1), m_xMetrics(s_xDefaultPlayerMetrics), m_fPower(0.0f), m_uUseTargetGuid(ASURA_GUID_UNREGISTERED),
      m_fLedgeGrabPreventionTimer(0.0f), m_fJumpPreventionTimer(0.0f), m_pxThoughtBubble(0)
{
    m_uCurrentAnimTablePage = 0;
    m_pxDynamicObject = 0;

    for (unsigned int u = 0; u < 10; ++u) {
        m_auTargetList[u] = 999;
        m_afTargetAngleList[u] = 0.0f;
    }

    m_bClientControlsShapeSkinAndAnim = true;

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();

    m_pxGameCamera = new Simp_GameCamera(*this);
    m_pxThoughtBubble = new Simp_ThoughtBubble;

    m_bShowThoughtBubble = true;
    m_bImmunityPFXAttached = false;
    m_bChargingPFXAttached = false;
    m_uActivePlayerCommandsGuid = ASURA_GUID_UNREGISTERED;
}

Simp_ClientEntity_Player::~Simp_ClientEntity_Player()
{
    delete m_pxGameCamera;
    m_pxGameCamera = 0;
    if (m_pxThoughtBubble)
        delete m_pxThoughtBubble;

    RemoveActivePlayerCommands();
    if (m_bIsInDDRMode)
        SetInDDRMode(false);

    s_xList.RemoveFromList(this);
    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

// Creates the moves every player has and links which move may follow which.
void Simp_ClientEntity_Player::SetupDefaultMoves()
{
    Simp_Move_StartJump *pxStartJump = new Simp_Move_StartJump(m_pxMovementSystem);
    Simp_Move_Land *pxLand = new Simp_Move_Land(m_pxMovementSystem);
    Simp_Move_SmallFall *pxSmallFall = new Simp_Move_SmallFall(m_pxMovementSystem);
    Simp_Move_Falling *pxFalling = new Simp_Move_Falling(m_pxMovementSystem);
    Simp_Move_InAirJump *pxInAirJump = new Simp_Move_InAirJump(m_pxMovementSystem);
    Simp_Move_Flung *pxFlung = new Simp_Move_Flung(m_pxMovementSystem);
    Simp_Move_Attractor_ExitJump *pxExitJump = new Simp_Move_Attractor_ExitJump(m_pxMovementSystem);
    Simp_Move_JumpAttack *pxJumpAttack = new Simp_Move_JumpAttack(m_pxMovementSystem);
    Simp_Move_Punch *pxPunch = new Simp_Move_Punch(m_pxMovementSystem);
    Simp_Move_Punch_RunExit *pxPunchRunExit = new Simp_Move_Punch_RunExit(m_pxMovementSystem);
    Simp_Move_Punch_Combo_2 *pxCombo2 = new Simp_Move_Punch_Combo_2(m_pxMovementSystem);
    Simp_Move_Punch_Combo_2_RunExit *pxCombo2RunExit = new Simp_Move_Punch_Combo_2_RunExit(m_pxMovementSystem);
    Simp_Move_Punch_Combo_3 *pxCombo3 = new Simp_Move_Punch_Combo_3(m_pxMovementSystem);
    Simp_Move_Punch_Combo_Jump *pxComboJump = new Simp_Move_Punch_Combo_Jump(m_pxMovementSystem);
    Simp_Move_Radial_Attack *pxRadialAttack = new Simp_Move_Radial_Attack(m_pxMovementSystem);
    Simp_Move_Melee_Idle *pxMeleeIdle = new Simp_Move_Melee_Idle(m_pxMovementSystem);
    Simp_Move_LightFlinch *pxLightFlinch = new Simp_Move_LightFlinch(m_pxMovementSystem);
    Simp_Move_MediumFlinch *pxMediumFlinch = new Simp_Move_MediumFlinch(m_pxMovementSystem);
    Simp_Move_HeavyFlinch *pxHeavyFlinch = new Simp_Move_HeavyFlinch(m_pxMovementSystem);
    Simp_Move_KnockdownLand *pxKnockdownLand = new Simp_Move_KnockdownLand(m_pxMovementSystem);
    Simp_Move_KnockdownDazed *pxKnockdownDazed = new Simp_Move_KnockdownDazed(m_pxMovementSystem);
    Simp_Move_KnockdownGetUp *pxKnockdownGetUp = new Simp_Move_KnockdownGetUp(m_pxMovementSystem);
    new Simp_Move_DeathVolume(m_pxMovementSystem);
    Simp_Move_LadderEnter *pxLadderEnter = new Simp_Move_LadderEnter(m_pxMovementSystem);
    Simp_Move_LadderRest *pxLadderRest = new Simp_Move_LadderRest(m_pxMovementSystem);
    Simp_Move_LadderClimbUp *pxLadderClimbUp = new Simp_Move_LadderClimbUp(m_pxMovementSystem);
    Simp_Move_LadderSlideDown *pxLadderSlideDown = new Simp_Move_LadderSlideDown(m_pxMovementSystem);
    Simp_Move_LadderSlideStop *pxLadderSlideStop = new Simp_Move_LadderSlideStop(m_pxMovementSystem);
    Simp_Move_LadderExitBottom *pxLadderExitBottom = new Simp_Move_LadderExitBottom(m_pxMovementSystem);
    Simp_Move_LadderExitTop *pxLadderExitTop = new Simp_Move_LadderExitTop(m_pxMovementSystem);
    Simp_Move_LadderEnterTop *pxLadderEnterTop = new Simp_Move_LadderEnterTop(m_pxMovementSystem);
    Simp_Move_LadderEnterJump *pxLadderEnterJump = new Simp_Move_LadderEnterJump(m_pxMovementSystem);
    Simp_Move_LedgeEnterTop *pxLedgeEnterTop = new Simp_Move_LedgeEnterTop(m_pxMovementSystem);
    Simp_Move_LedgeEnterJump *pxLedgeEnterJump = new Simp_Move_LedgeEnterJump(m_pxMovementSystem);
    Simp_Move_LedgeRest *pxLedgeRest = new Simp_Move_LedgeRest(m_pxMovementSystem);
    Simp_Move_LedgeExitTop *pxLedgeExitTop = new Simp_Move_LedgeExitTop(m_pxMovementSystem);
    Simp_Move_LedgeMove *pxLedgeMove = new Simp_Move_LedgeMove(m_pxMovementSystem);
    Simp_Move_LedgeCorner *pxLedgeCorner = new Simp_Move_LedgeCorner(m_pxMovementSystem);
    Simp_Move_Pole_EnterBottom *pxPoleEnterBottom = new Simp_Move_Pole_EnterBottom(m_pxMovementSystem, 0xD12205E3);
    Simp_Move_Pole_EnterJump *pxPoleEnterJump = new Simp_Move_Pole_EnterJump(m_pxMovementSystem);
    Simp_Move_Pole_Rest *pxPoleRest = new Simp_Move_Pole_Rest(m_pxMovementSystem);
    Simp_Move_Pole_ClimbUp *pxPoleClimbUp = new Simp_Move_Pole_ClimbUp(m_pxMovementSystem);
    Simp_Move_Pole_SlideDown *pxPoleSlideDown = new Simp_Move_Pole_SlideDown(m_pxMovementSystem);
    Simp_Move_Pole_SlideStop *pxPoleSlideStop = new Simp_Move_Pole_SlideStop(m_pxMovementSystem);
    Simp_Move_Pole_TurnLeft *pxPoleTurnLeft = new Simp_Move_Pole_TurnLeft(m_pxMovementSystem);
    Simp_Move_Pole_TurnRight *pxPoleTurnRight = new Simp_Move_Pole_TurnRight(m_pxMovementSystem);
    Simp_Move_Pole_ExitBottom *pxPoleExitBottom = new Simp_Move_Pole_ExitBottom(m_pxMovementSystem);
    new Simp_Move_Use(m_pxMovementSystem);
    new Simp_Move_ReviveBuddy(m_pxMovementSystem);

    m_pxMovementSystem->AddInitialMove(pxStartJump);
    m_pxMovementSystem->AddInitialMove(pxSmallFall);
    m_pxMovementSystem->AddInitialMove(pxLadderEnter);
    m_pxMovementSystem->AddInitialMove(pxLadderEnterTop);
    m_pxMovementSystem->AddInitialMove(pxLedgeEnterJump);
    m_pxMovementSystem->AddInitialMove(pxLedgeEnterTop);
    m_pxMovementSystem->AddInitialMove(pxPoleEnterBottom);
    m_pxMovementSystem->AddInitialMove(pxPunch);
    m_pxMovementSystem->AddInitialMove(pxRadialAttack);
    pxPunch->SetNextMoves(4, pxMeleeIdle, pxCombo2, pxRadialAttack, pxPunchRunExit);
    pxPunchRunExit->SetNextMoves(3, pxMeleeIdle, pxCombo2, pxRadialAttack);
    pxCombo2->SetNextMoves(5, pxMeleeIdle, pxCombo3, pxComboJump, pxRadialAttack, pxCombo2RunExit);
    pxCombo2RunExit->SetNextMoves(4, pxMeleeIdle, pxCombo3, pxComboJump, pxRadialAttack);
    pxCombo3->SetNextMoves(1, pxMeleeIdle);
    pxComboJump->SetNextMoves(1, pxMeleeIdle);
    pxRadialAttack->SetNextMoves(1, pxMeleeIdle);
    pxMeleeIdle->SetNextMoves(4, pxPunch, pxStartJump, pxFalling, pxRadialAttack);
    pxLightFlinch->SetNextMoves(2, pxFalling, pxInAirJump);
    pxMediumFlinch->SetNextMoves(2, pxFalling, pxInAirJump);
    pxHeavyFlinch->SetNextMoves(1, pxKnockdownLand);
    pxKnockdownLand->SetNextMoves(1, pxKnockdownDazed);
    pxKnockdownDazed->SetNextMoves(1, pxKnockdownGetUp);
    pxLadderEnter->SetNextMoves(2, pxLadderRest, pxLadderExitTop);
    pxLadderRest->SetNextMoves(5, pxExitJump, pxLadderClimbUp, pxLadderSlideDown, pxLadderExitTop, pxLadderExitBottom);
    pxLadderEnterJump->SetNextMoves(5, pxLadderRest, pxLadderClimbUp, pxLadderSlideDown, pxLadderExitTop, pxLadderExitBottom);
    pxLadderClimbUp->SetNextMoves(4, pxExitJump, pxLadderSlideDown, pxLadderRest, pxLadderExitTop);
    pxLadderSlideDown->SetNextMoves(3, pxExitJump, pxLadderExitBottom, pxLadderSlideStop);
    pxLadderSlideStop->SetNextMoves(4, pxExitJump, pxLadderExitBottom, pxLadderClimbUp, pxLadderRest);
    pxLadderEnterTop->SetNextMoves(3, pxLadderSlideDown, pxLadderRest, pxLadderExitBottom);
    pxLadderExitTop->SetNextMoves(1, pxExitJump);
    pxLedgeEnterTop->SetNextMoves(2, pxExitJump, pxLedgeEnterJump);
    pxLedgeEnterJump->SetNextMoves(3, pxExitJump, pxLedgeExitTop, pxLedgeRest);
    pxLedgeRest->SetNextMoves(5, pxExitJump, pxLedgeExitTop, pxLedgeMove, pxLedgeCorner, pxLadderSlideDown);
    pxLedgeMove->SetNextMoves(3, pxExitJump, pxLedgeRest, pxLedgeCorner);
    pxLedgeCorner->SetNextMoves(2, pxExitJump, pxLedgeRest);
    pxLedgeExitTop->SetNextMoves(1, pxExitJump);
    pxPoleEnterBottom->SetNextMoves(1, pxPoleRest);
    pxPoleEnterJump->SetNextMoves(1, pxPoleRest);
    pxPoleRest->SetNextMoves(6, pxPoleClimbUp, pxPoleSlideDown, pxPoleTurnLeft, pxPoleTurnRight, pxPoleExitBottom, pxExitJump);
    pxPoleClimbUp->SetNextMoves(2, pxPoleRest, pxExitJump);
    pxPoleSlideDown->SetNextMoves(3, pxPoleExitBottom, pxExitJump, pxPoleSlideStop);
    pxPoleSlideStop->SetNextMoves(4, pxPoleSlideDown, pxPoleClimbUp, pxPoleRest, pxExitJump);
    pxPoleTurnLeft->SetNextMoves(2, pxPoleRest, pxExitJump);
    pxPoleTurnRight->SetNextMoves(2, pxPoleRest, pxExitJump);
    pxStartJump->SetNextMoves(7, pxLand, pxLedgeEnterJump, pxLadderEnterJump, pxJumpAttack, pxFalling, pxInAirJump, pxPoleEnterJump);
    pxSmallFall->SetNextMoves(6, pxStartJump, pxLedgeEnterJump, pxLadderEnterJump, pxFalling, pxPoleEnterJump, pxLedgeEnterTop);
    pxFalling->SetNextMoves(4, pxLand, pxLedgeEnterJump, pxLadderEnterJump, pxPoleEnterJump);
    pxInAirJump->SetNextMoves(6, pxLand, pxLedgeEnterJump, pxLadderEnterJump, pxPoleEnterJump, pxJumpAttack, pxFalling);
    pxLand->SetNextMoves(4, pxStartJump, pxLadderEnter, pxPoleEnterBottom, pxLedgeEnterTop);
    pxFlung->SetNextMoves(5, pxLand, pxLadderEnterJump, pxPoleEnterBottom, pxLedgeEnterJump, pxFalling);
    pxExitJump->SetNextMoves(1, pxStartJump);
    pxJumpAttack->SetNextMoves(1, pxLand);
}

bool Simp_ClientEntity_Player::IsActive() const
{
    return m_uOwnerGUID != ASURA_GUID_UNREGISTERED;
}

// Keeps the fly-camera debug switches exclusive and the debug fly camera in sync with them. Gives the camera its
// owner's local player index once the owner is known, then updates the camera.
void Simp_ClientEntity_Player::UpdateCamera()
{
    if (s_bFlyCamera) {
        s_bFlyPlayer = false;
        s_bFlyPlayerWithoutCollisions = false;
    } else if (s_bFlyPlayer) {
        s_bFlyPlayerWithoutCollisions = false;
    }

    if (s_bFlyCamera != (m_pxGameCamera->m_xModeList.m_apxMode[4] != 0))
        m_pxGameCamera->m_xModeList.ToggleDebugFlyCam();

    if (m_bNeedToSetCamIdx) {
        Simp_Player *pxOwner = Simp_Player::FindEntity(m_uOwnerGUID);
        if (pxOwner) {
            int iCamIdx = pxOwner->GetLocalPlayerIndex();
            Simp_GameCamera *pxCamera = m_pxGameCamera;
            if (iCamIdx < (int)(Simp_Settings::IsWiiMoment() ? 1 : Simp_Settings::s_uNumberOfLocalPlayers))
                pxCamera->m_iCameraIndex = iCamIdx;
            m_bNeedToSetCamIdx = false;
        }
    }

    Asura_Vector_3 xVelocity;
    GetCurrentVelocity(xVelocity);
    m_pxGameCamera->Update();
}

bool Simp_ClientEntity_Player::IsInFixedCamera() const
{
    return !m_pxGameCamera->IsDefaultCameraActive();
}

// The direction the camera faces.
Asura_Vector_3 Simp_ClientEntity_Player::GetCameraDirection() const
{
    Asura_Matrix_3x3 xOrientation = m_pxGameCamera->GetFinalCameraOri();
    return Asura_Vector_3(0.0f, 0.0f, 1.0f) * xOrientation;
}

void Simp_ClientEntity_Player::DetachCamera(const bool bDetach)
{
    m_pxGameCamera->m_bDetached = bDetach;
}

bool Simp_ClientEntity_Player::IsFullscreenChatCamActive() const
{
    return m_uOwnerGUID != ASURA_GUID_UNREGISTERED && m_pxGameCamera && m_pxGameCamera->IsFullscreenChatCamActive();
}

// True if any player's chat camera fills the screen.
bool Simp_ClientEntity_Player::GetChatCamHasCameraControl()
{
    for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(GetList()); !xIt.Done(); xIt.Next()) {
        const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
        if (pxPlayer && pxPlayer->IsFullscreenChatCamActive())
            return true;
    }
    return false;
}

// Debug console switches.
void Simp_ClientEntity_Player::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Player.ShowStats", &s_bShowPlayerStats, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.ShowAnims", &s_bShowAnims, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.ShowAttachments", &s_bShowAttachments, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.FlyPlayer", &s_bFlyPlayer, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.FlyPlayerWithoutCollisions", &s_bFlyPlayerWithoutCollisions,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.TeleportFriendliesToMe", &s_bTeleportFriendlies,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.FlyCamera", &s_bFlyCamera, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.InvisibleToAI", &s_bInvisibleToAI, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.RenderFeetPosition", &s_bRenderFeetPos, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.FlySpeed", &s_fFlySpeed, 0.1f, 100.0f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.UseSphereStack", &dbg_bUseSphereStack, Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

// Console tuning for the player's melee metrics: Player1 for the first player, Player2 for the other.
void Simp_ClientEntity_Player::AddActivePlayerCommands(unsigned int uPlayerGuid)
{
    RemoveActivePlayerCommands();
    if (uPlayerGuid == 1000) {
        Asura_CommandConsole::AddVar(L"Player1.Melee.NormalAttackDamage", &m_xMetrics.m_fNormalPunchDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.NormalAttackRange", &m_xMetrics.m_fNormalPunchRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.NormalAttackHeight", &m_xMetrics.m_fNormalPunchHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.NormalAttackAngle", &m_xMetrics.m_fNormalPunchHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.PowerAttackDamage", &m_xMetrics.m_fComboEndPunchDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.PowerAttackRange", &m_xMetrics.m_fComboEndPunchRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.PowerAttackHeight", &m_xMetrics.m_fComboEndPunchHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.PowerAttackAngle", &m_xMetrics.m_fComboEndPunchHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.UnblockableAttackDamage", &m_xMetrics.m_fComboEndJumpDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.UnblockableAttackRange", &m_xMetrics.m_fComboEndJumpRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.UnblockableAttackHeight", &m_xMetrics.m_fComboEndJumpHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.UnblockableAttackAngle", &m_xMetrics.m_fComboEndJumpHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.RadialAttackDamage", &m_xMetrics.m_fRadialAttackDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.RadialAttackRange", &m_xMetrics.m_fRadialAttackRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.RadialAttackHeight", &m_xMetrics.m_fRadialAttackHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.JumpAttackDamage", &m_xMetrics.m_fJumpAttackDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.JumpAttackRange", &m_xMetrics.m_fJumpAttackRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.JumpAttackHeight", &m_xMetrics.m_fJumpAttackHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player1.Melee.JumpAttackAngle", &m_xMetrics.m_fJumpAttackHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    } else {
        Asura_CommandConsole::AddVar(L"Player2.Melee.NormalAttackDamage", &m_xMetrics.m_fNormalPunchDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.NormalAttackRange", &m_xMetrics.m_fNormalPunchRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.NormalAttackHeight", &m_xMetrics.m_fNormalPunchHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.NormalAttackAngle", &m_xMetrics.m_fNormalPunchHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.PowerAttackDamage", &m_xMetrics.m_fComboEndPunchDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.PowerAttackRange", &m_xMetrics.m_fComboEndPunchRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.PowerAttackHeight", &m_xMetrics.m_fComboEndPunchHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.PowerAttackAngle", &m_xMetrics.m_fComboEndPunchHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.UnblockableAttackDamage", &m_xMetrics.m_fComboEndJumpDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.UnblockableAttackRange", &m_xMetrics.m_fComboEndJumpRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.UnblockableAttackHeight", &m_xMetrics.m_fComboEndJumpHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.UnblockableAttackAngle", &m_xMetrics.m_fComboEndJumpHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.RadialAttackDamage", &m_xMetrics.m_fRadialAttackDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.RadialAttackRange", &m_xMetrics.m_fRadialAttackRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.RadialAttackHeight", &m_xMetrics.m_fRadialAttackHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.JumpAttackDamage", &m_xMetrics.m_fJumpAttackDamage, 0.1f, 100.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.JumpAttackRange", &m_xMetrics.m_fJumpAttackRange, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.JumpAttackHeight", &m_xMetrics.m_fJumpAttackHeight, 0.1f, 10.0f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        Asura_CommandConsole::AddVar(L"Player2.Melee.JumpAttackAngle", &m_xMetrics.m_fJumpAttackHalfAngle, 0.1f, 3.2f,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    }
    m_uActivePlayerCommandsGuid = uPlayerGuid;
}

void Simp_ClientEntity_Player::RemoveActivePlayerCommands()
{
    if (m_uActivePlayerCommandsGuid != ASURA_GUID_UNREGISTERED) {
        if (m_uActivePlayerCommandsGuid == 1000) {
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.NormalAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.NormalAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.NormalAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.NormalAttackAngle");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.PowerAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.PowerAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.PowerAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.PowerAttackAngle");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.UnblockableAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.UnblockableAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.UnblockableAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.UnblockableAttackAngle");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.RadialAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.RadialAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.RadialAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.JumpAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.JumpAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.JumpAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player1.Melee.JumpAttackAngle");
        } else {
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.NormalAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.NormalAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.NormalAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.NormalAttackAngle");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.PowerAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.PowerAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.PowerAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.PowerAttackAngle");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.UnblockableAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.UnblockableAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.UnblockableAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.UnblockableAttackAngle");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.RadialAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.RadialAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.RadialAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.JumpAttackDamage");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.JumpAttackRange");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.JumpAttackHeight");
            Asura_CommandConsole::RemoveVar(L"Player2.Melee.JumpAttackAngle");
        }
        m_uActivePlayerCommandsGuid = ASURA_GUID_UNREGISTERED;
    }
}

void Simp_ClientEntity_Player::Render()
{
    if (m_pxThoughtBubble && m_bShowThoughtBubble) {
        UpdateThoughtBubble();
        if (CanShowThoughtBubble()) {
            Simp_ThoughtBubble::s_bHidden = false;
            m_pxThoughtBubble->Render(this);
        } else {
            Simp_ThoughtBubble::s_bHidden = true;
            m_pxThoughtBubble->Render(this);
        }
    }
    Simp_ClientEntity_Actor::Render();
}

// Draws the feet position for the debug switch. Release build draws nothing.
void Simp_ClientEntity_Player::RenderFeetPos()
{
}

// Player frame. HUD first. Then, unless a player is dancing: commands, moves, animations, dynamics, posing, the
// radial attack, the immunity and charging effects, eyelids and dialogue, debug switches, and the jump and
// ledge-grab timers. Last, the command message to the server.
void Simp_ClientEntity_Player::Update()
{
    m_bHasUpdated = true;
    if (m_pxHUD)
        m_pxHUD->Update();

    if (s_uCurrentDDRPlayer != 999) {
        UpdateDDRCommandData();
        return;
    }

    UpdateCommandData();
    if (m_pxMovementSystem)
        m_pxMovementSystem->Update();
    UpdateMotionAnims();
    UpdateAnimFlagEvents();
    UpdateDynamics();
    UpdatePosing();
    UpdateRadialAttack();
    UpdateImmunityPFX();
    UpdateChargingPFX();

    if (m_bHasEyelids)
        UpdateEyelids();
    if (m_uDialogueAnimHash)
        UpdateDialogue();

    if (s_bTeleportFriendlies)
        TeleportFriendlies();

    if (s_bInvisibleToAI && s_iStoredAllegiance < 0) {
        Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(GetGuid());
        s_iStoredAllegiance = pxServerActor->m_eAllegiance;
        pxServerActor->m_eAllegiance = SIMP_ALLEGIANCE_CIVILIAN;
    } else if (!s_bInvisibleToAI && s_iStoredAllegiance > -1) {
        Simp_ServerEntity_Actor *pxServerActor = Simp_ServerEntity_Actor::FindEntity(GetGuid());
        pxServerActor->m_eAllegiance = (SIMP_ALLEGIANCE)s_iStoredAllegiance;
        s_iStoredAllegiance = -1;
    }

    UpdateLedgeGrabPrevention();
    UpdateJumpPrevention();
    MakeCommandMessageForServer();
}

// Jump and fall metrics come from the blueprint. Release build changes nothing here.
void Simp_ClientEntity_Player::UpdateMetrics()
{
}

Asura_Animation *Simp_ClientEntity_Player::GetCurrentAnim()
{
    return GetShapeInstance()->GetAnimation();
}

// While dancing, a stick flick (or the dance pad arrows) reports the dance move to the server.
void Simp_ClientEntity_Player::UpdateDDRCommandData()
{
    if (m_bIsInDDRMode) {
        Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
        if (pxPlayer) {
            const Simp_Player_ControlData *pxControlData = pxPlayer->GetControlData();
            if (pxControlData) {
                if (pxControlData->m_bDPadRight ||
                    (pxControlData->m_xDirection.x >= 0.5f && pxControlData->m_xDirectionLastFrame.x < 0.5f))
                    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_0_MOVERIGHT);
                else if (pxControlData->m_bDPadLeft ||
                         (pxControlData->m_xDirection.x <= -0.5f && pxControlData->m_xDirectionLastFrame.x > -0.5f))
                    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_0_MOVELEFT);
                else if (pxControlData->m_bDPadUp ||
                         (pxControlData->m_xDirection.y >= 0.5f && pxControlData->m_xDirectionLastFrame.y < 0.5f))
                    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_0_MOVEFORWARDS);
                else if (pxControlData->m_bDPadDown ||
                         (pxControlData->m_xDirection.y <= -0.5f && pxControlData->m_xDirectionLastFrame.y > -0.5f))
                    Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_0_MOVEBACKWARDS);
            }
        }
    }
}

// Reads the owner's controls into the player: switch request, thing to use, target, jump and attack requests,
// movement direction (camera-relative, turned at most at the turn speed), speed and look input. The tilt direction
// stands in for the stick when asked.
void Simp_ClientEntity_Player::UpdatePlayerCommandData(bool bUseTiltMovement)
{
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    if (pxPlayer) {
        const Simp_Player_ControlData *pxControlData = pxPlayer->GetControlData();
        if (pxControlData) {
            if (pxControlData->m_bTogglePlayer && CanSwitch()) {
                m_bPlayerSwitchRequested = true;
            } else if (pxControlData->m_bTogglePlayer && !CanSwitch()) {
                m_bPlayerSwitchRequested = false;
                Simp_Player_HUD::s_bShowNoSwitchIcon = true;
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x1c5f02e3, false);    // "ui_char_switch_neg"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
            } else {
                m_bPlayerSwitchRequested = false;
            }

            m_uUseTargetGuid = ASURA_GUID_UNREGISTERED;
            if (!s_bFlyCamera && m_uUseGuid != ASURA_GUID_UNREGISTERED) {
                bool bUse = pxControlData->m_bUse || pxControlData->m_bMaggieUse;
                Simp_ClientEntity_UsableObject *pxUsable =
                    FindAttractorParent(Simp_ClientEntity_UsableObject::s_xList, m_uUseGuid);
                Simp_ClientEntity_Actor *pxActor = Simp_ClientEntity_Actor::FindEntity(m_uUseGuid);
                bool bCanAutoUse = true;
                if (m_pxMovementSystem && m_pxMovementSystem->m_pxCurrentMove &&
                    m_pxMovementSystem->m_pxCurrentMove->m_uHash == 0x916b6b1f)    // "Simp_Move_Use"
                    bCanAutoUse = false;
                if (pxUsable && ((pxUsable->m_bAutoUse && bCanAutoUse) || bUse)) {
                    m_uUseTargetGuid = m_uUseGuid;
                    m_uUseGuid = ASURA_GUID_UNREGISTERED;
                } else if (pxActor && bUse) {
                    if (!m_pxMovementSystem || !m_pxMovementSystem->m_pxCurrentMove ||
                        m_pxMovementSystem->m_pxCurrentMove->m_uHash != 0xf262d429) {    // "Simp_Move_ReviveBuddy"
                        m_uUseTargetGuid = pxActor->GetGuid();
                        m_uUseGuid = ASURA_GUID_UNREGISTERED;
                    }
                } else if (FindAttractorParent(Simp_ClientEntity_Interactive::s_xList, m_uUseGuid) ||
                           Simp_ClientEntity_Actor::FindEntity(m_uUseGuid)) {
                    if ((pxUsable && !pxUsable->m_bAutoUse) || !pxUsable) {
                        m_bUsingThoughtBubble = true;
                        m_iThoughtBubbleTextureIndex = 3;
                        UpdateThoughtBubble();
                    }
                }
            } else if (m_pxThoughtBubble->GetBubbleTextureIndex(m_uOwnerGUID) == 3) {
                m_bUsingThoughtBubble = false;
                UpdateThoughtBubble();
            }

            if (pxControlData->m_bResetCamera)
                m_pxGameCamera->SetDefaultCameraOrient(0.0f, m_fOrientY);

            UpdateTargetGuid(pxControlData->m_bTarget);
            if (m_uUseTargetGuid == ASURA_GUID_UNREGISTERED)
                UpdateJumpRequest(pxControlData);

            m_bPlayerPunch1Requested = pxControlData->m_bPunch;
            m_bPlayerPunch2Requested = pxControlData->m_bPunch;
            m_bPlayerPunch3Requested = pxControlData->m_bPunch3;
            m_bRadialAttackRequested = pxControlData->m_bRadialAttack;
            m_bBerserkRequested = pxControlData->m_bGoBerserk;
            m_bRadialChargingRequested = pxControlData->m_bRadialCharge;
            m_xMovementStickDirection = pxControlData->m_xTargetDirection;

            Asura_Vector_3 xRelativeDir;
            xRelativeDir.Zero();
            Asura_Vector_2 xDirection(bUseTiltMovement ? pxControlData->m_xTiltDirection : pxControlData->m_xDirection);
            if (s_bFlyCamera)
                xDirection.Zero();
            float fSpeed = xDirection.Magnitude();

            if (m_bJumpingUpAttractor && xDirection.y < 0.8f) {
                m_bJumpingUpAttractor = false;
                m_bAirbourneControlOverride = false;
            }

            if (fSpeed > 0.0f && !m_bJumpingUpAttractor) {
                m_bAirbourneControlOverride = false;
                xDirection.Normalise();
                xRelativeDir.x = xDirection.x;
                xRelativeDir.y = 0.0f;
                xRelativeDir.z = xDirection.y;
                Asura_Matrix_3x3 xCameraOri;
                m_pxGameCamera->GetFlatCameraOri(xCameraOri);
                xRelativeDir = xRelativeDir * xCameraOri;
                xRelativeDir.y = 0.0f;
                xRelativeDir.Normalise();
                if (ClampRotationSpeed(m_fControlOrientY, Asura_Maths::ArcTangent(xRelativeDir.x, xRelativeDir.z),
                                       Asura_Maths::DegToRad(m_xMetrics.m_fPlayerTurnSpeed), 0) &&
                    m_fControlSpeed == 0.0f) {
                    fSpeed = 0.0f;
                    xDirection.Zero();
                    xRelativeDir.Zero();
                }
            }

            if (m_pxMovementSystem && m_pxMovementSystem->m_pxCurrentMove &&
                m_pxMovementSystem->m_pxCurrentMove->IsVelocityBased()) {
                if (m_bAirbourneControlOverride) {
                    xRelativeDir.x = m_xAirbourneControlOverride.x;
                    xRelativeDir.y = 0.0f;
                    xRelativeDir.z = m_xAirbourneControlOverride.y;
                    float fOverrideSpeed = xRelativeDir.Normalise();
                    float fOrientY = Asura_Maths::ArcTangent(xRelativeDir.x, xRelativeDir.z);
                    ClampRotationSpeed(m_fControlOrientY, Asura_Maths::ArcTangent(xRelativeDir.x, xRelativeDir.z),
                                       Asura_Maths::DegToRad(m_xMetrics.m_fPlayerTurnSpeed), 0);
                    m_xRequestedAirVel.x = xRelativeDir.x * fOverrideSpeed;
                    m_xRequestedAirVel.y = xRelativeDir.z * fOverrideSpeed;
                    m_fRequestedAirOrientY = fOrientY;
                } else {
                    if (m_xMovementStickDirection.MagnitudeSquared() > 0.001f) {
                        Asura_Vector_3 xRelativeStickDirection(m_xMovementStickDirection.x, 0.0f,
                                                               m_xMovementStickDirection.y);
                        Asura_Matrix_3x3 xCameraOri;
                        m_pxGameCamera->GetFlatCameraOri(xCameraOri);
                        xRelativeStickDirection = xRelativeStickDirection * xCameraOri;
                        xRelativeStickDirection.y = 0.0f;
                        float fActualStickMagnitude = xRelativeStickDirection.Normalise();
                        fActualStickMagnitude = Asura_Maths::ClampToRange(fActualStickMagnitude, 0.0f, 1.0f);
                        m_xRequestedAirVel.x = xRelativeStickDirection.x * fActualStickMagnitude;
                        m_xRequestedAirVel.y = xRelativeStickDirection.z * fActualStickMagnitude;
                    } else {
                        m_xRequestedAirVel.Zero();
                    }
                    m_fRequestedAirOrientY = m_fControlOrientY;
                }
            }

            m_xWorldspaceControlDir = xRelativeDir;
            Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
            if (pxMove && pxMove->m_bSetYOrientOnFinish) {
                Asura_Vector_3 xVelocity;
                pxMove->GetVelocity(xVelocity);
                m_xControlDirection.x = xVelocity.x;
                m_xControlDirection.y = xVelocity.z;
                m_fControlSpeed = m_xControlDirection.Normalise();
            } else {
                m_fControlSpeed = fSpeed;
                m_xControlDirection = bUseTiltMovement ? pxControlData->m_xTiltDirection : pxControlData->m_xDirection;
            }
            m_fControlLookHorizontal = pxControlData->m_fLookHorizontal;
            m_fControlLookVertical = pxControlData->m_fLookVertical;
        }
    }
}

// Target picking. Holding the target button locks the current target while it's in range; a quick press after letting
// go goes back to the last lock. Look-stick flick while locked moves the lock to the next target left/right.
// Otherwise the best visible target ahead (by direction and distance). Without the target button, closest enemy in
// front within reach = melee target.
void Simp_ClientEntity_Player::UpdateTargetGuid(bool bTargetPressed)
{
    Asura_Euler_3 xCameraEuler;
    if (TargetOnCamera()) {
        xCameraEuler.FromMatrix(m_pxGameCamera->GetFinalCameraOri());
        m_fTargetAngle = xCameraEuler.y;
        m_fMeleeAngle = xCameraEuler.y;
        m_fTargetPitch = xCameraEuler.x;
    } else {
        xCameraEuler.Zero();
        m_fMeleeAngle = m_fOrientY;
        m_fTargetAngle = m_fOrientY;
        m_fTargetPitch = 0.0f;
    }

    if (m_pxMovementSystem && m_pxMovementSystem->m_pxCurrentMove &&
        m_pxMovementSystem->m_pxCurrentMove->m_bPreventTarget) {
        m_uMeleeGuid = ASURA_GUID_UNREGISTERED;
        m_uTargetGuid = ASURA_GUID_UNREGISTERED;
        m_uLockedGuid = ASURA_GUID_UNREGISTERED;
        return;
    }

    float fInnerRange = GetTargetRange();
    float fOuterRange = fInnerRange + 5.0f;
    bool bMeleeing = IsMeleeing();
    if (bMeleeing && m_uMeleeGuid != ASURA_GUID_UNREGISTERED)
        m_bMeleedCurrent = true;

    bool bFlick = false;
    bool bFlickLeft = false;
    bool bFlickRight = false;
    unsigned int uLocalPlayer = 1;
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    if (pxPlayer && pxPlayer->GetLocalPlayerIndex() == 1)
        uLocalPlayer = 2;
    float fLookHorizontal =
        m_fControlLookHorizontal * Asura_Maths::Sign(Simp_Menus::GetCameraHorzMultiplier(uLocalPlayer));

    if (bTargetPressed) {
        bool bMeleeLocked = false;
        if (m_uLockedGuid == ASURA_GUID_UNREGISTERED) {
            m_uLockedGuid = m_uTargetGuid;
            if (m_uTargetGuid != ASURA_GUID_UNREGISTERED && Asura_Timers::s_fLocalScaledTime - m_fLastTargetFlickTime < 0.75f) {
                bFlick = true;
                m_uLockedGuid = m_uLastLockedGuid;
            }
        }
        if (Asura_Maths::Abs(fLookHorizontal) <= 0.5f)
            m_fLastTargetFlickTime = 0.0f;
        if (Asura_Maths::Abs(fLookHorizontal) > 0.5f &&
            Asura_Timers::s_fLocalScaledTime - m_fLastTargetFlickTime > 0.75f) {
            if (fLookHorizontal > 0.0f)
                bFlickRight = true;
            else
                bFlickLeft = true;
            m_fLastTargetFlickTime = Asura_Timers::s_fLocalScaledTime;
        }

        if (m_uLockedGuid != ASURA_GUID_UNREGISTERED) {
            Simp_ClientEntity_PhysicalObject *pxTarget =
                Simp_ClientEntity_PhysicalObject::s_xTargetList.FindObject(m_uLockedGuid, false);
            if (pxTarget) {
                Asura_Vector_3 xDisplace = *pxTarget->GetCurrentPosition();
                xDisplace -= *GetCurrentPosition();
                float fMagSquared = xDisplace.MagnitudeSquared();
                if (fMagSquared > fOuterRange * fOuterRange || pxTarget->IsDead())
                    pxTarget = 0;
                else if (fMagSquared <= 9.0f)
                    bMeleeLocked = true;
            }
            if (pxTarget) {
                m_uTargetGuid = m_uLockedGuid;
                Asura_Vector_3 xDisplace = *pxTarget->GetCurrentPosition();
                if (pxTarget->m_xShapeInstance.m_pxAnimation) {
                    const Asura_Hierarchy_Skin *pxSkin = pxTarget->m_xShapeInstance.m_pxAnimation->Skin;
                    if (pxSkin)
                        xDisplace.y += pxSkin->m_xBB.GetMax().y;
                }
                xDisplace -= *GetCurrentPosition();
                if (xDisplace.x != 0.0f || xDisplace.z != 0.0f) {
                    float fAngle = Asura_Maths::ArcTangent(xDisplace.x, xDisplace.z);
                    m_fTargetAngle = fAngle;
                    m_fMeleeAngle = fAngle;
                }
                if (xDisplace.x != 0.0f || xDisplace.y != 0.0f || xDisplace.z != 0.0f) {
                    float fHoriz = AsuraPlatformSqrt(xDisplace.x * xDisplace.x + xDisplace.z * xDisplace.z);
                    m_fTargetPitch = -Asura_Maths::ArcTangent(xDisplace.y, fHoriz);
                }
            } else {
                m_fTargetAngle = m_fControlOrientY;
                m_uTargetGuid = ASURA_GUID_UNREGISTERED;
                m_uLockedGuid = ASURA_GUID_UNREGISTERED;
            }
        }
        m_uLastLockedGuid = m_uLockedGuid;
        if (m_uLockedGuid == ASURA_GUID_UNREGISTERED)
            m_uTargetGuid = ASURA_GUID_UNREGISTERED;
        if (bMeleeLocked) {
            if (m_uMeleeGuid != m_uLockedGuid) {
                m_bMeleedCurrent = false;
                m_uMeleeGuid = m_uLockedGuid;
            }
        } else {
            m_bMeleedCurrent = false;
            m_uMeleeGuid = ASURA_GUID_UNREGISTERED;
        }
    } else {
        if (m_uLockedGuid != ASURA_GUID_UNREGISTERED)
            m_fLastTargetFlickTime = Asura_Timers::s_fLocalScaledTime;
        m_uLockedGuid = ASURA_GUID_UNREGISTERED;
    }

    if (!bTargetPressed || bFlickLeft || bFlickRight || bFlick) {
        float fBestScore = 0.0f;
        unsigned int uBestTarget = 999;
        float fBestMeleeScore = 0.0f;
        unsigned int uBestMelee = 999;
        Asura_Vector_3 xDir;
        xDir.Zero();
        float fOrient = m_fControlOrientY;
        if ((bTargetPressed && !bFlick) || IsMeleeing() || m_bLockCameraBehind)
            fOrient = m_fOrientY;
        if (TargetOnCamera())
            fOrient = xCameraEuler.y;
        xDir.x = (float)sin(fOrient);
        xDir.z = (float)cos(fOrient);
        Asura_Vector_2 xFlatDir(xDir.x, xDir.z);

        unsigned int auTargetList[10];
        float afScoreList[10];
        float afTargetAngleList[10];
        float afTargetPitchList[10];
        if (bFlick) {
            for (unsigned int u = 0; u < 10; ++u) {
                auTargetList[u] = 999;
                afScoreList[u] = 0.0f;
                afTargetAngleList[u] = fOrient;
                afTargetPitchList[u] = 0.0f;
            }
        }

        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_PhysicalObject> xIt(
                 &Simp_ClientEntity_PhysicalObject::s_xTargetList);
             !xIt.Done(); xIt.Next()) {
            const Simp_ClientEntity_PhysicalObject *pxObject = xIt.GetCurrent();
            if (pxObject->m_fHealth > 0.1f) {
                unsigned int uResistance = pxObject->m_uResistance;
                if (GetTargettingDamageTypes() & ~uResistance) {
                    Simp_ClientEntity_Actor *pxActor = Simp_ClientEntity_Actor::FindEntity(pxObject->GetGuid());
                    if (!pxActor || !pxActor->m_bIsDazed) {
                        Asura_Vector_3 xDisplace = *pxObject->GetCurrentPosition();
                        const Asura_Hierarchy_Skin *pxSkin = 0;
                        const Asura_Animation *pxAnimation = pxObject->m_xShapeInstance.m_pxAnimation;
                        Asura_Vector_3 xCentreOffset = Asura_Maths::ZeroVector3;
                        if (pxAnimation) {
                            pxSkin = pxAnimation->Skin;
                            if (pxSkin) {
                                Asura_Bounding_Box xBB = pxSkin->m_xBB;
                                xDisplace.y += xBB.GetMax().y;
                                xCentreOffset = xBB.CalculateCentre();
                            }
                        }
                        xDisplace -= *GetCurrentPosition();
                        float fHeight = xDisplace.y;
                        Asura_Vector_2 xFlatDisplace(xDisplace.x, xDisplace.z);

                        if (Asura_Maths::Abs(xDisplace.y) < 10.0f &&
                            xDisplace.MagnitudeSquared() < fInnerRange * fInnerRange) {
                            float fRange = xDisplace.Normalise();
                            float fDP = xDisplace * xDir;
                            if ((bTargetPressed && fDP > -0.5f) || fDP > 0.0f) {
                                Asura_Vector_3 xLOSDir = *pxObject->GetCurrentPosition();
                                if (pxSkin)
                                    xLOSDir += xCentreOffset;
                                xLOSDir -= Asura_Vector_3(m_pxGameCamera->m_xFinalPosition);
                                float fLOSRange = xLOSDir.Normalise();
                                Asura_Vector_3 xTestPos = m_pxGameCamera->m_xFinalPosition;
                                Asura_LOS_InputData xOcclusionTest;
                                xOcclusionTest.Initialise(xTestPos, xLOSDir, 999, fLOSRange, false);
                                Asura_LOS_OutputData *pxLOSResult = Asura_LOS::TestAgainstEnvironment(&xOcclusionTest);
                                bool bIgnoreLOSTest = false;
                                unsigned int uGuid = pxObject->GetGuid();
                                Simp_ClientEntity_DestructibleObject *pxDestructible =
                                    FindAttractorParent(Simp_ClientEntity_DestructibleObject::s_xList, uGuid);
                                if (pxDestructible && pxDestructible->m_bTargetIfHidden)
                                    bIgnoreLOSTest = true;
                                if (!pxLOSResult->m_bHitEnvironment || bIgnoreLOSTest) {
                                    float fScore = (1.0f + fDP) / (1.0f + fRange);
                                    if (bFlickLeft) {
                                        fScore = 0.0f;
                                        if (m_uLockedGuid != uGuid && (xDisplace.x != 0.0f || xDisplace.z != 0.0f))
                                            fScore = Asura_Maths::RadiansToZeroMinimumRange(
                                                Asura_Maths::ArcTangent(xDisplace.x, xDisplace.z) - fOrient);
                                    }
                                    if (bFlickRight) {
                                        fScore = 0.0f;
                                        if (m_uLockedGuid != uGuid && (xDisplace.x != 0.0f || xDisplace.z != 0.0f))
                                            fScore = Asura_Maths::RadiansToZeroMinimumRange(
                                                fOrient - Asura_Maths::ArcTangent(xDisplace.x, xDisplace.z));
                                    }
                                    if (bFlick) {
                                        if (fScore > afScoreList[9]) {
                                            for (unsigned int u = 0; u < 10; ++u) {
                                                if (fScore > afScoreList[u]) {
                                                    for (unsigned int v = 9; v > u; --v) {
                                                        auTargetList[v] = auTargetList[v - 1];
                                                        afScoreList[v] = afScoreList[v - 1];
                                                        afTargetAngleList[v] = afTargetAngleList[v - 1];
                                                        afTargetPitchList[v] = afTargetPitchList[v - 1];
                                                    }
                                                    auTargetList[u] = pxObject->GetGuid();
                                                    afScoreList[u] = fScore;
                                                    if (xDisplace.x != 0.0f || xDisplace.z != 0.0f)
                                                        afTargetAngleList[u] =
                                                            Asura_Maths::ArcTangent(xDisplace.x, xDisplace.z);
                                                    if (xDisplace.x != 0.0f || xDisplace.y != 0.0f ||
                                                        xDisplace.z != 0.0f) {
                                                        float fHoriz = AsuraPlatformSqrt(xDisplace.x * xDisplace.x +
                                                                                         xDisplace.z * xDisplace.z);
                                                        afTargetPitchList[u] =
                                                            -Asura_Maths::ArcTangent(xDisplace.y, fHoriz);
                                                    }
                                                    break;
                                                }
                                            }
                                        }
                                    } else if (fScore > fBestScore) {
                                        fBestScore = fScore;
                                        uBestTarget = uGuid;
                                        if (xDisplace.x != 0.0f || xDisplace.z != 0.0f)
                                            m_fTargetAngle = Asura_Maths::ArcTangent(xDisplace.x, xDisplace.z);
                                        if (xDisplace.x != 0.0f || xDisplace.y != 0.0f || xDisplace.z != 0.0f) {
                                            float fHoriz =
                                                AsuraPlatformSqrt(xDisplace.x * xDisplace.x + xDisplace.z * xDisplace.z);
                                            m_fTargetPitch = -Asura_Maths::ArcTangent(xDisplace.y, fHoriz);
                                        }
                                    }
                                }
                            }
                        }

                        if (!bTargetPressed && !(pxObject->m_uResistance & 1)) {
                            float fHorizDist = xFlatDisplace.Normalise();
                            float fVertDist = Asura_Maths::Abs(fHeight + 1.0f);
                            if (pxObject->m_xShapeInstance.m_pxAnimation) {
                                const Asura_Hierarchy_Skin *pxMeleeSkin = pxObject->m_xShapeInstance.m_pxAnimation->Skin;
                                if (pxMeleeSkin) {
                                    fHorizDist -= pxMeleeSkin->GetBoundingRadius();
                                    fVertDist -= pxMeleeSkin->GetBoundingRadius();
                                }
                            }
                            if (fHorizDist < 3.0f && fVertDist < 1.0f) {
                                float fMeleeScore = xFlatDisplace * xFlatDir;
                                if (fMeleeScore > 0.0f) {
                                    if (m_bMeleedCurrent) {
                                        if (m_uMeleeGuid == pxObject->GetGuid()) {
                                            uBestMelee = pxObject->GetGuid();
                                            if (fHorizDist != 0.0f)
                                                m_fMeleeAngle = Asura_Maths::ArcTangent(xFlatDisplace.x, xFlatDisplace.y);
                                        }
                                    } else if ((!bMeleeing || m_uMeleeGuid == ASURA_GUID_UNREGISTERED) && fHorizDist < 2.5f &&
                                               fMeleeScore > 0.707f && fMeleeScore > fBestMeleeScore) {
                                        fBestMeleeScore = fMeleeScore;
                                        uBestMelee = pxObject->GetGuid();
                                        if (fHorizDist != 0.0f)
                                            m_fMeleeAngle = Asura_Maths::ArcTangent(xFlatDisplace.x, xFlatDisplace.y);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        if (bFlick) {
            unsigned int uCurrent = 9;
            for (unsigned int u = 0; u < 10; ++u) {
                if (m_uTargetGuid == auTargetList[u]) {
                    uCurrent = u;
                    break;
                }
                if (auTargetList[u] == 999)
                    break;
            }
            ++uCurrent;
            if (uCurrent >= 10 || auTargetList[uCurrent] == 999)
                uCurrent = 0;
            uBestTarget = auTargetList[uCurrent];
            m_fTargetAngle = afTargetAngleList[uCurrent];
            m_fTargetPitch = afTargetPitchList[uCurrent];
        }

        if (!bTargetPressed || uBestTarget != 999) {
            m_uTargetGuid = uBestTarget;
            if (bTargetPressed) {
                m_uLockedGuid = uBestTarget;
                uBestMelee = uBestTarget;
            }
        }

        if (!bMeleeing && !bTargetPressed) {
            if (uBestMelee != m_uMeleeGuid)
                m_bMeleedCurrent = false;
            m_uMeleeGuid = uBestMelee;
        }
    }
}

// What the player's punches target.
unsigned int Simp_ClientEntity_Player::GetTargettingDamageTypes() const
{
    return 1;
}

// Buddy of the owning server player (the one to talk to besides the player), if it has one.
unsigned int Simp_ClientEntity_Player::GetSecondaryDialogueGuid()
{
    if (m_uOwnerGUID != ASURA_GUID_UNREGISTERED) {
        Simp_ServerEntity_Player *pxServerPlayer = FindAttractorParent(Simp_ServerEntity_Player::s_xList, GetGuid());
        Simp_ServerActor_NPC *pxBuddy = 0;
        Simp_ServerActor_NPC *pxOther = 0;
        Simp_ServerEntity_Player::FindBuddyPointers(pxServerPlayer, &pxBuddy, &pxOther);
        if (pxBuddy)
            return pxBuddy->GetGuid();
    }
    return 999;
}

// Strafing: locked on, meleeing a target, or in a move that doesn't move by velocity.
bool Simp_ClientEntity_Player::IsStrafing() const
{
    if (m_uLockedGuid != ASURA_GUID_UNREGISTERED)
        return true;
    if (IsMeleeing() && m_uMeleeGuid != ASURA_GUID_UNREGISTERED)
        return true;
    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (pxMove && !pxMove->IsVelocityBased())
        return true;
    return false;
}

// A jump press requests a jump, and an in-air jump after the first.
void Simp_ClientEntity_Player::UpdateJumpRequest(const Simp_Player_ControlData *pxControlData)
{
    m_bInAirJumpRequested = false;
    m_bJumpRequested = false;
    if (pxControlData->m_bJump) {
        if (m_uJumpCount == 1)
            m_bInAirJumpRequested = true;
        m_bJumpRequested = true;
    }
}

// Radial attack charging. After a short hold, the charging sound; once fully charged, the charged sound.
// Letting go clears the charge time and stops both sounds.
void Simp_ClientEntity_Player::UpdateRadialAttack()
{
    if (!IsRadialChargingRequested() || !CanCharge()) {
        m_fRadialChargeTime = 0.0f;
        if (m_iRadialChargeSoundHandle != -1)
            Asura_Sound_Event_System::Stop(m_iRadialChargeSoundHandle);
        if (m_iRadialChargedSoundHandle != -1)
            Asura_Sound_Event_System::Stop(m_iRadialChargedSoundHandle);
    } else {
        m_fRadialChargeTime += Asura_Timers::GetGameTimeSlice();
        if (m_fRadialChargeTime < 0.2f)
            return;
        if (m_fRadialChargeTime >= 0.2f && m_fRadialChargeTime < 0.7f) {
                if (m_iRadialChargeSoundHandle == -1) {
                    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9bd50081, false);    // "hud_power_while_charging"
                    if (pxEvent)
                        Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iRadialChargeSoundHandle, 0, 1.0f);
                }
        } else if (m_fRadialChargeTime >= 0.7f && m_iRadialChargedSoundHandle == -1) {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf4d4019a, false);    // "hud_power_charge_ready"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iRadialChargedSoundHandle, 0, 1.0f);
                Asura_Sound_Event_System::Stop(m_iRadialChargeSoundHandle);
        }
    }
}

// True if a move plays its own primary animation.
static inline bool IsPrimaryAnimMove(const Simp_Move *pxMove)
{
    return pxMove->m_uAnimID && !pxMove->m_bSecondaryAnim;
}

// A fidget is playing.
static inline bool IsFidgetSet(const Simp_ClientEntity_Player *pxPlayer)
{
    return pxPlayer->m_uFidgetHash != 0;
}

// Animations while no move plays its own. Strafe animation picked by the angle between control direction and
// facing, else run or walk, else idle (sometimes, after the shortest fidget time, a random fidget from the table).
// In a move with its own animation, the move's fidget once the player has stood still long enough.
void Simp_ClientEntity_Player::UpdateMotionAnims()
{
    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (!pxMove || !IsPrimaryAnimMove(pxMove)) {
        unsigned int uAnim = 0;
        bool bLoop = true;
        if (IsStrafing()) {
            if (m_fControlSpeed > 0.9f) {
                float fMoveAngle = Asura_Maths::RadiansToZeroCentredRange(m_fControlOrientY - m_fOrientY);
                if (Asura_Maths::Abs(fMoveAngle) < 0.52359879f)
                    uAnim = 53;
                else if (Asura_Maths::Abs(fMoveAngle) < 1.5707964f)
                    uAnim = fMoveAngle > 0.0f ? 55 : 54;
                else if (Asura_Maths::Abs(fMoveAngle) < 2.61799383f)
                    uAnim = fMoveAngle > 0.0f ? 58 : 57;
                else
                    uAnim = 56;
            }
        } else if (m_fControlSpeed > 0.9f) {
            uAnim = 12;
        } else if (m_fControlSpeed > 0.0f) {
            uAnim = 11;
        }

        if (!uAnim) {
            m_fFidgetTimer += Asura_Timers::GetGameTimeSlice();
            if (m_fFidgetTimer > s_fMinFidgetTime &&
                Asura_Random::GetFloat(0.0f, 1.0f) > s_fMinFidgetTime / m_fFidgetTimer) {
                m_fFidgetTimer = 0.0f;
                bLoop = false;
                int iSafety = 0;
                do {
                    ++iSafety;
                    uAnim = Asura_Random::GetInt(1, 10);
                    m_uFidgetHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnim, 0);
                } while (iSafety < 20 && (!m_uFidgetHash || m_uFidgetHash == 3507));
            }
            if (!uAnim && IsFidgetSet(this)) {
                Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
                if (pxAnimation) {
                    Asura_AnimationController_Animation *pxFidget = pxAnimation->GetControllerAnimationFromHash(m_uFidgetHash);
                    if (pxFidget && !pxFidget->IsFinished())
                        return;
                }
                m_uFidgetHash = 0;
            }
        } else {
            m_uFidgetHash = 0;
            m_fFidgetTimer = 0.0f;
        }
        PlayAnim(uAnim, 0x400000 | (bLoop ? 0x10000 : 0), 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f,
                 false);
    } else {
        if (IsFidgetSet(this)) {
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation) {
                Asura_AnimationController_Animation *pxFidget = pxAnimation->GetControllerAnimationFromHash(m_uFidgetHash);
                if (pxFidget && !pxFidget->IsFinished())
                    return;
            }
            m_uFidgetHash = 0;
        } else {
            Asura_Vector_3 xVelocity;
            GetCurrentVelocity(xVelocity);
            if (xVelocity.MagnitudeSquared() < 0.1f) {
                m_fFidgetTimer += Asura_Timers::GetGameTimeSlice();
                if (m_fFidgetTimer > s_fMinFidgetTime &&
                    Asura_Random::GetFloat(0.0f, 1.0f) > s_fMinFidgetTime / m_fFidgetTimer) {
                    Simp_Move *pxCurrentMove = m_pxMovementSystem->m_pxCurrentMove;
                    if (pxCurrentMove) {
                        unsigned int uAnim = pxCurrentMove->GetFidgetAnim();
                        if (uAnim && m_pxAnimTable) {
                            m_uFidgetHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnim, 0);
                            if (m_uFidgetHash != 3507) {
                                PlayAnim(uAnim, 0, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                                m_fFidgetTimer = 0.0f;
                            } else {
                                m_uFidgetHash = 0;
                            }
                        }
                    }
                }
            } else {
                m_fFidgetTimer = 0.0f;
            }
        }
    }
}

// The player's head follows the actor's.
bool Simp_ClientEntity_Player::GetHeadEuler(Asura_Euler_3 &xEuler) const
{
    return Simp_ClientEntity_Actor::GetHeadEuler(xEuler);
}

// No posing while a fidget plays.
bool Simp_ClientEntity_Player::PreventPosing() const
{
    if (m_uFidgetHash)
        return true;
    return Simp_ClientEntity_Actor::PreventPosing();
}

#pragma dont_inline on
// Moves the physics object. Debug fly modes: stick relative to the camera (the second one goes through walls).
// Otherwise a move with its own position puts the physics object under external control; the player turns towards the
// control dir (strafing: target or melee angle) at the turn rate; velocity from the move or the anim's root movement,
// turned into the control dir.
void Simp_ClientEntity_Player::UpdateDynamics()
{
    if (dbg_bUseSphereStack) {
        if (GetPhysicsObject()->GetCollisionProxy() != Asura_Physics_Object::COLLISION_PROXY_SPHERESTACK)
            GetPhysicsObject()->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERESTACK);
    } else {
        if (GetPhysicsObject()->GetCollisionProxy() != Asura_Physics_Object::COLLISION_PROXY_OBB)
            GetPhysicsObject()->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_OBB);
    }

    if (m_pxDynamicObject->GetHandleToIgnore() == -1) {
        Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(GetList());
        while (!xIt.Done()) {
            const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && Guid != pxPlayer->GetGuid() && pxPlayer->GetCharacterType() != 6 &&
                pxPlayer->GetPhysicsObject()) {
                m_pxDynamicObject->SetHandleToIgnore(pxPlayer->GetPhysicsObject()->GetHandle());
                break;
            }
            xIt.Next(true);
        }
    }

    if (s_bFlyPlayer || s_bFlyPlayerWithoutCollisions) {
        const Simp_Player_ControlData *pxControlData = GetControlData();
        const Asura_Matrix_3x3 &xCamOri = m_pxGameCamera->GetFinalCameraOri();
        Asura_Vector_3 xVelocity(pxControlData->m_xDirection.x, 0.0f, pxControlData->m_xDirection.y);
        xVelocity = xVelocity * xCamOri;
        xVelocity *= s_fFlySpeed;
        m_pxDynamicObject->SetFeelsGravity(false);
        Asura_Vector_3 xPosition(*m_pxDynamicObject->GetPosition());
        if (s_bFlyPlayerWithoutCollisions) {
            m_pxDynamicObject->SetIgnore(true);
            xPosition += xVelocity * Asura_Timers::GetGameTimeSlice();
            m_pxDynamicObject->TeleportTo(xPosition);
        } else {
            m_pxDynamicObject->SetIgnore(false);
            m_pxDynamicObject->SetLinVelocity(xVelocity);
        }
        Asura_Quat xCamQuat;
        xCamQuat.FromMatrix(xCamOri);
        ProcessNewPositionAndOrientationData(xPosition, xCamQuat, Asura_Timers::GetServerAbsoluteTime());
        GetShapeInstance()->SetNewPosAndOri(xPosition, xCamOri);
        m_bWasFlying = true;
    } else {
        if (m_bWasFlying) {
            m_bWasFlying = false;
            m_pxDynamicObject->SetFeelsGravity(true);
            m_pxDynamicObject->SetIgnore(false);
        }

        bool bAbsoluteMovement = false;
        if (m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress() &&
            !m_pxMovementSystem->GetCurrentMove()->IsVelocityBased())
            bAbsoluteMovement = true;
        if (bAbsoluteMovement && m_pxDynamicObject->GetType() != ASURA_PHYSICS_OBJECT_EXTERNALCONTROL)
            UseExternalControlObject(true);
        else if (!bAbsoluteMovement && m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_EXTERNALCONTROL)
            UseExternalControlObject(false);

        if (m_bAirbourneControlOverride && bAbsoluteMovement && m_pxDynamicObject->IsInContactWithFloor())
            m_bAirbourneControlOverride = false;

        Asura_Vector_3 xVelocity(Asura_Maths::ZeroVector3);
        Asura_Matrix_3x3 xOrient;
        bool bStrafing = IsStrafing();
        bool bMeleeing = IsMeleeing();
        xOrient.Identity();

        if (!bStrafing) {
            float fTurn = Asura_Maths::Min(1.0f, 20.0f * Asura_Timers::GetGameTimeSlice());
            float fDelta = Asura_Maths::RadiansToZeroCentredRange(m_fControlOrientY - m_fOrientY);
            m_fOrientY = Asura_Maths::RadiansToZeroMinimumRange(m_fOrientY + fDelta * fTurn);
        }

        Asura_Euler_3 xInputEuler(0.0f, m_fControlOrientY, 0.0f);
        Asura_Matrix_3x3 xInputMat;
        xInputEuler.ToMatrix(xInputMat);

        if (bStrafing) {
            if (bMeleeing) {
                bool bJumpAttack = false;
                bool bHasMove = false;
                if (m_pxMovementSystem && m_pxMovementSystem->GetCurrentMove())
                    bHasMove = true;
                if (bHasMove && m_pxMovementSystem->GetCurrentMove()->GetHash() == Simp_Move_JumpAttack::GetClassHash())
                    bJumpAttack = true;
                float fTurnRate = bJumpAttack ? 2.5f : 20.0f;
                float fTurn = Asura_Maths::Min(1.0f, fTurnRate * Asura_Timers::GetGameTimeSlice());
                float fDelta = Asura_Maths::RadiansToZeroCentredRange(m_fMeleeAngle - m_fOrientY);
                m_fOrientY = Asura_Maths::RadiansToZeroMinimumRange(m_fOrientY + fDelta * fTurn);
                m_fControlOrientY = m_fOrientY;
            } else if (!m_pxMovementSystem->GetCurrentMove() ||
                       m_pxMovementSystem->GetCurrentMove()->IsVelocityBased()) {
                float fTurn = Asura_Maths::Min(1.0f, 20.0f * Asura_Timers::GetGameTimeSlice());
                float fDelta = Asura_Maths::RadiansToZeroCentredRange(m_fTargetAngle - m_fOrientY);
                m_fOrientY = Asura_Maths::RadiansToZeroMinimumRange(m_fOrientY + fDelta * fTurn);
            }
        }

        Asura_Euler_3 xPlayerEuler(0.0f, m_fOrientY, 0.0f);
        Asura_Quat xQuat;
        xQuat.FromEuler(xPlayerEuler);

        if (!Asura_Render::GetCutsceneHasCameraControl()) {
            if (m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress()) {
                xVelocity = m_pxMovementSystem->GetMoveVelocity();
                if (m_pxMovementSystem->GetCurrentMove() && !m_pxMovementSystem->GetCurrentMove()->GetUseOwnerOri()) {
                    Asura_Matrix_3x3 xOrient(m_pxMovementSystem->GetMoveOrientation());
                    Asura_Euler_3 xEuler;
                    xEuler.FromMatrix(xOrient);
                    m_fOrientY = xEuler.y;
                    xQuat.FromEuler(xEuler);
                }
            } else {
                GetShapeInstance()->GetAnimation()->GetVelocity(&xVelocity);
                Asura_Vector_3 xReorientDir(xVelocity);
                xReorientDir.Normalise();
                Asura_Matrix_3x3 xReorientOri;
                Asura_Maths::OrientationFromDirection(xReorientOri, xReorientDir);
                xVelocity = xReorientOri.ApplyTranspose(xVelocity);
                xVelocity = xVelocity * xInputMat;
            }
        }

        if (bAbsoluteMovement) {
            Asura_Vector_3 xPosition(m_pxMovementSystem->GetMovePosition());
            m_pxDynamicObject->SetPosition(xPosition);
            m_pxDynamicObject->SetLinVelocity(Asura_Maths::ZeroVector3);
        } else {
            m_pxDynamicObject->SetLinVelocity(xVelocity);
            m_xLastActorLinVelocity = xVelocity;
        }
    }
}
#pragma dont_inline reset

// Places the next friendly in a square spiral around the point in front of the player. Tracks the step direction,
// the side length (in steps), how far along the current side, and how many turns at this length.
class Simp_Player_TeleportData {
public:
    int iForwardLimit;
    float fDeltaX;
    float fDeltaZ;
    int iForwardMoves;
    int iTurnCount;
    Asura_Vector_3 xTeleportPos;
};

// Moves the teleport position one step along the spiral, turning at the end of each side.
static inline void StepTeleportData(Simp_ClientEntity_Player *pxPlayer, Simp_Player_TeleportData &xTeleportData)
{
    if (xTeleportData.iForwardMoves == xTeleportData.iForwardLimit) {
        if (++xTeleportData.iTurnCount == 4) {
            xTeleportData.xTeleportPos += Asura_Vector_3(xTeleportData.fDeltaX, 0.0f, xTeleportData.fDeltaZ);
            pxPlayer->AdjustTeleportDeltas(xTeleportData.fDeltaX, xTeleportData.fDeltaZ);
            xTeleportData.iTurnCount = 0;
            xTeleportData.iForwardLimit += 2;
        } else {
            pxPlayer->AdjustTeleportDeltas(xTeleportData.fDeltaX, xTeleportData.fDeltaZ);
            xTeleportData.xTeleportPos += Asura_Vector_3(xTeleportData.fDeltaX, 0.0f, xTeleportData.fDeltaZ);
        }
        xTeleportData.iForwardMoves = 0;
    } else {
        xTeleportData.xTeleportPos += Asura_Vector_3(xTeleportData.fDeltaX, 0.0f, xTeleportData.fDeltaZ);
    }
    ++xTeleportData.iForwardMoves;
}

// Debug command: teleports the active buddies and the mob to the player, spread out in a square spiral.
void Simp_ClientEntity_Player::TeleportFriendlies()
{
    Simp_Player_TeleportData xTeleportData;
    xTeleportData.iForwardLimit = 2;
    xTeleportData.fDeltaX = 1.0f;
    xTeleportData.fDeltaZ = 0.0f;
    xTeleportData.iForwardMoves = 1;
    xTeleportData.iTurnCount = 0;
    xTeleportData.xTeleportPos = *GetCurrentPosition() + Asura_Vector_3(0.0f, -1.0f, 1.0f);
    Asura_Matrix_3x3 xOri = *GetCurrentOrientation();

    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xBuddyIt(&Simp_ServerActor_NPC::s_xBuddies); !xBuddyIt.Done();
         xBuddyIt.Next()) {
        Simp_ServerActor_NPC *pxBuddy = xBuddyIt.GetCurrent();
        if (pxBuddy->m_bIsActive) {
            pxBuddy->TeleportTo(xTeleportData.xTeleportPos, xOri, true);
            StepTeleportData(this, xTeleportData);
        }
    }

    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xMobIt(&Simp_ServerActor_NPC::s_xMob); !xMobIt.Done();
         xMobIt.Next()) {
        Simp_ServerActor_NPC *pxMob = xMobIt.GetCurrent();
        pxMob->TeleportTo(xTeleportData.xTeleportPos, xOri, true);
        StepTeleportData(this, xTeleportData);
    }

    s_bTeleportFriendlies = false;
}

// Turns the spiral's step a quarter turn: +z, +x, -z, -x.
void Simp_ClientEntity_Player::AdjustTeleportDeltas(float &fDeltaX, float &fDeltaZ)
{
    if (0.0f == fDeltaX && 1.0f == fDeltaZ) {
        fDeltaX = 1.0f;
        fDeltaZ = 0.0f;
    } else if (1.0f == fDeltaX && 0.0f == fDeltaZ) {
        fDeltaX = 0.0f;
        fDeltaZ = -1.0f;
    } else if (0.0f == fDeltaX && -1.0f == fDeltaZ) {
        fDeltaX = -1.0f;
        fDeltaZ = 0.0f;
    } else if (-1.0f == fDeltaX && 0.0f == fDeltaZ) {
        fDeltaX = 0.0f;
        fDeltaZ = 1.0f;
    }
}

// Sends the player's commands to its server entity.
void Simp_ClientEntity_Player::MakeCommandMessageForServer()
{
    Asura_Message *pxMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_COMMAND, sizeof(Simp_ClientEntity_Player_CommandMessage), 0, 0);
    if (pxMessage) {
        Simp_ClientEntity_Player_CommandMessage *pxData =
            (Simp_ClientEntity_Player_CommandMessage *)pxMessage->m_pData;
        if (pxData) {
            pxData->FillIn_Command(this);
            Send(pxMessage, Guid);
        }
    }
}

// Player message handler: impulses, death and respawn, client update, teleports, camera detach, ownership changes,
// collectibles, DDR mode and the thought bubble. Everything else goes to the actor.
bool Simp_ClientEntity_Player::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_IMPULSE: {
        const Simp_Msg_Impulse *pxImpulse = (const Simp_Msg_Impulse *)pxMessage->m_pData;
        if (!pxImpulse)
            return false;
        if (m_pxDynamicObject &&
            (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR ||
             m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC)) {
            if (pxImpulse->m_bKillMomentum)
                m_pxDynamicObject->ZeroMomentum();
            Asura_Vector_3 xImpulse = pxImpulse->m_xVector;
            if (pxImpulse->m_bIsForce)
                xImpulse *= m_pxDynamicObject->GetInvMass(true);
            if (xImpulse.MagnitudeSquared() > 10000.0f) {
                xImpulse.Normalise();
                xImpulse *= 100.0f;
            }
            m_pxDynamicObject->ApplyImpulse(xImpulse, true);
        }
        return true;
    }
    case ASURA_MSG_ACTIVATE:
        if (IsDead())
            return true;
        if (Guid != 2004)
            ResetAnimations(true);
        SyncToBuddy();
        break;
    case ASURA_MSG_DEACTIVATE:
        if (IsDead())
            return true;
        UpdateImmunityPFX();
        UpdateChargingPFX();
        RemoveActivePlayerCommands();
        break;
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_Player_ClientUpdate *pxUpdate = (const Simp_Message_Player_ClientUpdate *)pxMessage->m_pData;
        pxUpdate->Extract_Player(this, pxMessage->GetSentTime());
        ProcessClientUpdate(pxUpdate, pxMessage->GetSentTime(), !m_bDoneInitialUpdate);
        if (!m_bDoneInitialUpdate) {
            m_pxDynamicObject->SetPosition(*GetCurrentPosition());
            m_pxDynamicObject->SetOrientation(*GetCurrentOrientation());
            m_bDoneInitialUpdate = true;
        }
        return true;
    }
    case ASURA_MSGID_TELEPORT: {
        if (m_pxMovementSystem->m_pxCurrentMove)
            m_pxMovementSystem->AbortCurrentMove(true);
        Simp_ClientEntity_Actor::HandleMessage(pxMessage);
        const Asura_Message_Teleport *pxTeleport = (const Asura_Message_Teleport *)pxMessage->m_pData;
        Asura_Matrix_3x3 xOri;
        pxTeleport->GetOrientation(xOri);
        Asura_Euler_3 xOriEuler;
        xOriEuler.FromMatrix(xOri);
        m_pxGameCamera->SetDefaultCameraOrient(0.0f, xOriEuler.y);
        m_pxGameCamera->m_bSnapNextUpdate = true;
        return true;
    }
    case SIMP_MSGID_DETACH_CAMERA:
        m_pxGameCamera->m_bDetached = true;
        return true;
    case SIMP_MSGID_PLAYER_OWNERSHIP: {
        const Simp_Msg_PlayerOwnership *pxOwnership = (const Simp_Msg_PlayerOwnership *)pxMessage->m_pData;
        if (pxOwnership->m_uOwnerGUID == ASURA_GUID_UNREGISTERED && m_pxThoughtBubble)
            m_pxThoughtBubble->SetState(Simp_ThoughtBubble::SIMP_THOUGHTBUBBLE_DISABLED, this);
        unsigned int uNewOwner = pxOwnership->m_uOwnerGUID;
        if (uNewOwner != m_uOwnerGUID) {
            if (m_uOwnerGUID != ASURA_GUID_UNREGISTERED) {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf371ccd7, false);    // "code_UI_switch_character"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, 0, 1.0f);
            }
            m_uOwnerGUID = uNewOwner;
            m_bNeedToSetCamIdx = true;
        }
        if (pxOwnership->m_uOwnerGUID == ASURA_GUID_UNREGISTERED)
            RemoveActivePlayerCommands();
        else
            AddActivePlayerCommands(pxOwnership->m_uOwnerGUID);
        return true;
    }
    case SIMP_MSGID_COLLECTIBLE_COLLECTED: {
        const unsigned int *puData = (const unsigned int *)pxMessage->m_pData;
        Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
        switch (puData[0]) {
        case SIMP_PU_BARTCOUPON:
            xProfile->SetBartCollected(puData[1], true);
            break;
        case SIMP_PU_HOMERBEER:
            xProfile->SetHomerCollected(puData[1], true);
            break;
        case SIMP_PU_LISADOLL:
            xProfile->SetLisaCollected(puData[1], true);
            break;
        case SIMP_PU_MARGEHAIR:
            xProfile->SetMargeCollected(puData[1], true);
            break;
        }
        return true;
    }
    case SIMP_MSGID_START_DDR_MODE:
        SetInDDRMode(true);
        return true;
    case SIMP_MSGID_USABLE_SIMPSON_NEEDED: {
        const Simp_Msg_UsableSimpsonNeeded *pxNeeded = (const Simp_Msg_UsableSimpsonNeeded *)pxMessage->m_pData;
        if (pxNeeded) {
            m_bUsingThoughtBubble = pxNeeded->m_bNeeded;
            m_iThoughtBubbleTextureIndex = pxNeeded->m_uIconID;
            UpdateThoughtBubble();
        }
        return true;
    }
    }
    return Simp_ClientEntity_Actor::HandleMessage(pxMessage);
}

// With or without external control the player keeps an actor body: upright, sphere stack or box, no friction,
// triple gravity, not slippery, doesn't push other actors, doesn't collide with group 1.
void Simp_ClientEntity_Player::UseExternalControlObject(bool bUse)
{
    SetPhysicsObjectType(1, false);
    SetPhysicsObjectAxisConstraint(Asura_Physics_Object::AXIS_CONSTRAINT_ALL_AXES);
    m_pxDynamicObject->SetCollisionProxy(dbg_bUseSphereStack ? Asura_Physics_Object::COLLISION_PROXY_SPHERESTACK
                                                             : Asura_Physics_Object::COLLISION_PROXY_OBB);
    m_pxDynamicObject->SetFriction(0.0f);
    m_pxDynamicObject->SetGravityScale(3.0f);
    m_pxDynamicObject->SetActorIsSuperSlidy(false);
    m_pxDynamicObject->SetActorDontPushActors(true);
    Asura_Physics_Object *pxDynamicObject = m_pxDynamicObject;
    pxDynamicObject->SetCollisionGroupsToCollideWith(pxDynamicObject->GetCollisionGroupsToCollideWith() & ~2u);
}

// Switches the physics object to a new type (1..3: actor, dynamic, kinematic), creating it the first time. Keeps
// position and orientation, and velocity too if asked.
void Simp_ClientEntity_Player::SetPhysicsObjectType(int iType, bool bPreserveVelocity)
{
    if ((unsigned int)(iType - 1) <= 2) {
        Asura_Vector_3 xInitialVel = Asura_Maths::ZeroVector3;
        Asura_Vector_3 xInitialPos = Asura_Maths::ZeroVector3;
        Asura_Matrix_3x3 xInitialOri = Asura_Maths::IdentityMatrix3x3;
        if (m_pxDynamicObject) {
            if (bPreserveVelocity) {
                if (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR) {
                    m_pxDynamicObject->GetActorJumpVelocity(xInitialVel);
                } else if (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC) {
                    Asura_Vector_3 xTempAngular;
                    m_pxDynamicObject->GetVelocities(xInitialVel, xTempAngular);
                }
            }
            xInitialPos = *m_pxDynamicObject->GetPosition();
            xInitialOri = *m_pxDynamicObject->GetOrientation();
            m_pxDynamicObject->ChangeType((ASURA_PHYSICS_OBJECT_TYPE)iType);
        } else {
            m_pxDynamicObject = Asura_Physics_Object::Create((ASURA_PHYSICS_OBJECT_TYPE)iType);
            m_pxDynamicObject->SetAssociatedEntityGuid(GetGuid());
            m_pxDynamicObject->SetCollisionProxy((Asura_Physics_Object::COLLISION_PROXY)0);
            m_pxDynamicObject->SetFriction(0.0f);
            m_pxDynamicObject->SetGravityScale(3.0f);
            m_pxDynamicObject->SetActorsShouldSlideOffMe(true);
        }
        m_pxDynamicObject->SetPosition(xInitialPos);
        m_pxDynamicObject->SetOrientation(xInitialOri);
        if (bPreserveVelocity && (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR ||
                                  m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC))
            m_pxDynamicObject->ApplyImpulse(xInitialVel, true);
    }
}

void Simp_ClientEntity_Player::SetPhysicsObjectAxisConstraint(int iConstraint)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetAxisConstraint((Asura_Physics_Object::AXIS_CONSTRAINT_ID)iConstraint);
}

void Simp_ClientEntity_Player::GetLookAtPosition(Asura_Vector_3 &xLookAtPosition) const
{
    xLookAtPosition = *GetCurrentPosition();
}

const Asura_Vector_3 &Simp_ClientEntity_Player::GetPlayerPosition() const
{
    return *GetCurrentPosition();
}

const Asura_Matrix_3x3 &Simp_ClientEntity_Player::GetPlayerOrientation() const
{
    return *GetCurrentOrientation();
}

// The owning player's controls, if it has an owner.
Simp_Player_ControlData *Simp_ClientEntity_Player::GetControlData() const
{
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    return pxPlayer ? const_cast<Simp_Player_ControlData *>(pxPlayer->GetControlData()) : 0;
}

void Simp_ClientEntity_Player::SetAirbourneControlOverride(Asura_Vector_2 xDirection, bool bJumpingUpAttractor)
{
    m_xAirbourneControlOverride = xDirection;
    m_bAirbourneControlOverride = true;
    m_bJumpingUpAttractor = bJumpingUpAttractor;
}

bool Simp_ClientEntity_Player::GetAirbourneControlOverride(Asura_Vector_2 *pxDirection) const
{
    if (m_bAirbourneControlOverride && pxDirection)
        *pxDirection = m_xAirbourneControlOverride;
    return m_bAirbourneControlOverride;
}

// Worldspace control direction, stick direction and speed, each only if asked for.
void Simp_ClientEntity_Player::GetInputMovement(Asura_Vector_3 *pxWorldDirection, Asura_Vector_2 *pxStickDirection,
                                                float *pfSpeed) const
{
    if (pxWorldDirection)
        *pxWorldDirection = m_xWorldspaceControlDir;
    if (pxStickDirection)
        *pxStickDirection = m_xControlDirection;
    if (pfSpeed)
        *pfSpeed = m_fControlSpeed;
}

const Simp_Player_Metrics *Simp_ClientEntity_Player::GetMetrics() const
{
    return &m_xMetrics;
}

bool Simp_ClientEntity_Player::IsMeleeing() const
{
    if (m_pxMovementSystem && m_pxMovementSystem->m_pxCurrentMove)
        return m_pxMovementSystem->m_pxCurrentMove->IsMeleeMove();
    return false;
}

// Switching is allowed outside cutscenes and the fly camera, in no move but the idle, with at least two players and
// nobody dancing.
bool Simp_ClientEntity_Player::CanSwitch() const
{
    if (Asura_Render::s_bCutsceneHasCameraControl)
        return false;
    if (s_bFlyCamera)
        return false;
    if (m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress() &&
        m_pxMovementSystem->m_pxCurrentMove->m_uHash != 0x6bf41327)    // "Simp_Move_Melee_Idle"
        return false;
    unsigned int uNumPlayers = 0;
    for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next(true))
        uNumPlayers++;
    if (uNumPlayers < 2)
        return false;
    return s_uCurrentDDRPlayer == 999;
}

bool Simp_ClientEntity_Player::CanCurrentlyUseMoves() const
{
    if (s_bFlyPlayer || s_bFlyPlayerWithoutCollisions || s_bFlyCamera)
        return false;
    return true;
}

// Turns the angle towards the direction by at most the turn speed this frame. True while it hasn't got there.
bool Simp_ClientEntity_Player::ClampRotationSpeed(float &fEulerY, float fDirection, float fTurnSpeed,
                                                  float *pfOrientDiff) const
{
    float fOrientDiff = Asura_Maths::RadiansToZeroCentredRange(fDirection - fEulerY);
    if (pfOrientDiff)
        *pfOrientDiff = fOrientDiff;
    float fMaxOrientDiff = fTurnSpeed * Asura_Timers::GetGameTimeSlice();
    if (Asura_Maths::Abs(fOrientDiff) > fMaxOrientDiff) {
        fEulerY += fMaxOrientDiff * Asura_Maths::Sign(fOrientDiff);
        return true;
    }
    fEulerY = fDirection;
    return false;
}

// Teleports the player and turns it (and its control direction) to the new heading.
void Simp_ClientEntity_Player::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    Simp_ClientEntity_Actor::TeleportTo(xPosition, xOrientation);
    Asura_Euler_3 xEulerOrientation;
    xEulerOrientation.FromMatrix(xOrientation);
    m_fControlOrientY = m_fOrientY = xEulerOrientation.y;
}

// After a switch or respawn, the new player's camera takes the view of the other player who's been updating. It
// takes over the active buddy's dialogue animation and forgets its targets. If dead, it's knocked down dazed.
void Simp_ClientEntity_Player::SyncToBuddy()
{
    for (Asura_Hashed_List_It<Simp_ClientEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next(true)) {
        const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
        if (pxPlayer->m_eCharacterType != m_eCharacterType && pxPlayer->m_eCharacterType != 6 &&
            pxPlayer->m_bHasUpdated) {
            Asura_Matrix_3x3 xOri = pxPlayer->m_pxGameCamera->m_xFinalOrientation;
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(xOri);
            m_pxGameCamera->SetDefaultCameraOrient(xEuler.x, xEuler.y);
            m_pxGameCamera->m_bSnapNextUpdate = true;
        }
    }

    Simp_ClientEntity_Actor *pxBuddy = 0;
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xBuddyIt(&Simp_ServerActor_NPC::s_xBuddies); !xBuddyIt.Done();
         xBuddyIt.Next(true)) {
        const Simp_ServerActor_NPC *pxServerBuddy = xBuddyIt.GetCurrent();
        if (pxServerBuddy->m_bIsActive) {
            pxBuddy = Simp_ClientEntity_Actor::FindEntity(pxServerBuddy->GetGuid());
            break;
        }
    }
    if (pxBuddy && pxBuddy->m_uDialogueAnimHash) {
        Asura_AnimationController_Animation *pxAnim =
            PlayAnim(65, 0x10008, 0.2f, false, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        if (pxAnim) {
            m_uDialogueAnimHash = pxAnim->m_uControllerHash;
            m_bDialogueAnimStarted = true;
        }
    }

    m_uMeleeGuid = ASURA_GUID_UNREGISTERED;
    m_uTargetGuid = ASURA_GUID_UNREGISTERED;
    m_uLockedGuid = ASURA_GUID_UNREGISTERED;

    if (GetHealth() < 0.01f) {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
        if (pxMessage) {
            Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMessage->m_pData;
            if (pxStart) {
                pxStart->m_uID = Simp_Move_KnockdownDazed::GetClassHash();
                pxStart->m_uMsgFlags = 0;
                pxStart->m_uStartFlags = 0;
                pxStart->m_bForceAbort = true;
                pxStart->m_xDirection.Zero();
            }
            pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxMessage->From = Guid;
            pxMessage->UseGuaranteedDelivery();
            Asura_Network::Send(pxMessage, true, true);
        }
    }
}

Asura_Vector_3 Simp_ClientEntity_Player::GetFeetPos() const
{
    return *GetCurrentPosition();
}

// Height the camera looks from: depth of the physics object's box below its origin.
float Simp_ClientEntity_Player::GetHeightForCamera() const
{
    return -m_pxDynamicObject->GetCollisionObject()->GetBoundingBox().MinY;
}

// Shakes every player's camera, fading with distance from the source entity.
void Simp_ClientEntity_Player::StartShakeForAllPlayers(float fAmplitude, float fFrequency, float fDuration,
                                                       unsigned int uSourceGuid, float fMaxDist)
{
    for (Asura_Hashed_List_It<Simp_ClientEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next())
        xIt.GetCurrent()->m_pxGameCamera->StartShake(fAmplitude, fFrequency, fDuration, uSourceGuid, fMaxDist);
}

// Shakes every player's camera, fading with distance from the source position.
void Simp_ClientEntity_Player::StartShakeForAllPlayers(float fAmplitude, float fFrequency, float fDuration,
                                                       const Asura_Vector_3 &xSourcePosition, float fMaxDist)
{
    for (Asura_Hashed_List_It<Simp_ClientEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next())
        xIt.GetCurrent()->m_pxGameCamera->StartShake(fAmplitude, fFrequency, fDuration, xSourcePosition, fMaxDist);
}

// Places the shape where the move puts it (else at the physics object), facing the move's orientation (else the
// player's heading).
void Simp_ClientEntity_Player::UpdateRenderingPosition()
{
    Asura_Vector_3 xPosition(Asura_Maths::ZeroVector3);
    if (m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress() &&
        !m_pxMovementSystem->m_pxCurrentMove->IsVelocityBased())
        xPosition = m_pxMovementSystem->GetMovePosition();
    else
        xPosition = *m_pxDynamicObject->GetPosition();

    Asura_Matrix_3x3 xOrientation;
    if (m_pxMovementSystem && m_pxMovementSystem->m_pxCurrentMove &&
        !m_pxMovementSystem->m_pxCurrentMove->GetUseOwnerOri()) {
        xOrientation = m_pxMovementSystem->GetMoveOrientation();
    } else {
        Asura_Euler_3 xPlayerEuler(0.0f, m_fOrientY, 0.0f);
        xPlayerEuler.ToMatrix(xOrientation);
    }

    Asura_Quat xQuat;
    xQuat.FromMatrix(xOrientation);
    ProcessNewPositionAndOrientationData(xPosition, xQuat, Asura_Timers::GetServerAbsoluteTime());
    GetShapeInstance()->SetNewPosAndOri(xPosition, xOrientation);
}

// First update: external control off, then the actor's set-up, then the heading (and the camera's) from the
// update's orientation.
void Simp_ClientEntity_Player::InitialiseFromUpdateMsg(const Asura_Message *pxMsg)
{
    UseExternalControlObject(false);
    Simp_ClientEntity_Actor::InitialiseFromUpdateMsg(pxMsg);
    const Simp_Message_Player_ClientUpdate *pxUpdate = (const Simp_Message_Player_ClientUpdate *)pxMsg->m_pData;
    Asura_Euler_3 xOri;
    pxUpdate->m_xOrientation.ToEuler(xOri);
    m_fControlOrientY = m_fOrientY = xOri.y;
    m_pxGameCamera->SetDefaultCameraOrient(0.0f, xOri.y);
    m_pxGameCamera->m_bSnapNextUpdate = true;
}

// Screen position of the top of the player's skin box (if it's in view), and the player's distance from the camera.
bool Simp_ClientEntity_Player::GetThoughtBubbleSourceScreenPosition(Asura_Vector_2 &xOutPosition,
                                                                    float &fDistanceFromCamera)
{
    xOutPosition.x = 0.0f;
    xOutPosition.y = 0.0f;
    fDistanceFromCamera = 1.0f;
    Asura_Animation *pxAnimation = GetShapeInstance()->GetAnimation();
    if (pxAnimation && pxAnimation->GetSkin()) {
        Asura_Bounding_Box xBox = pxAnimation->GetSkin()->GetCollisionBB();
        Asura_Vector_3 xPos;
        xPos.x = 0.5f * (xBox.MinX + xBox.MaxX);
        xPos.y = xBox.MinY - 0.3f;
        xPos.z = 0.5f * (xBox.MinZ + xBox.MaxZ);
        xPos += pxAnimation->GetPosition();
        if (Asura_Camera::IsSphereInFrustum(xPos, 0.01f) && Asura_Camera::ProjectWorldCoordsToScreenSpace(xPos, true)) {
            xOutPosition.x = xPos.x;
            xOutPosition.y = xPos.y;
            fDistanceFromCamera = (*GetCurrentPosition() - Asura_Camera::GetPosition()).Magnitude();
            return true;
        }
    }
    return false;
}

// Outside the Wii moments, the thought bubble shows its picture above an owned player that wants it. Drawn from the
// player's own camera (shifted across for a split-screen camera on the right).
void Simp_ClientEntity_Player::UpdateThoughtBubble()
{
    if (Simp_Settings::IsWiiMoment())
        return;
    m_pxThoughtBubble->SetBubbleTextureIndex(m_iThoughtBubbleTextureIndex, this);
    if (m_uOwnerGUID == ASURA_GUID_UNREGISTERED || !m_bUsingThoughtBubble) {
        m_pxThoughtBubble->SetState(Simp_ThoughtBubble::SIMP_THOUGHTBUBBLE_DISABLED, this);
        return;
    }
    if (IsDestroyed() ||
        (!m_bUsingThoughtBubble && m_pxThoughtBubble->GetState() == Simp_ThoughtBubble::SIMP_THOUGHTBUBBLE_DISABLED))
        return;

    Asura_Camera::SetCameraIndex(m_pxGameCamera->m_iCameraIndex);
    Asura_Render::Platform_ApplyCameraSettings();
    Asura_Vector_2 xBubblePos;
    float fDist = 0.0f;
    if (GetThoughtBubbleSourceScreenPosition(xBubblePos, fDist) && m_bUsingThoughtBubble) {
        if (Asura_Camera::GetViewingArea()->XOffset > 0.0f)
            xBubblePos.x += 0.03125f * (Asura_Camera::GetViewingArea()->Width * (float)Asura_Viewport::Width);
        m_pxThoughtBubble->SetRender(true, this);
        m_pxThoughtBubble->Update(xBubblePos, this);
    } else {
        if (Asura_Camera::GetViewingArea()->XOffset > 0.0f)
            xBubblePos.x += 0.03125f * (Asura_Camera::GetViewingArea()->Width * (float)Asura_Viewport::Width);
        m_pxThoughtBubble->SetRender(false, this);
        m_pxThoughtBubble->Update(xBubblePos, this);
    }
}

// True if the player's box overlaps the active buddy or, with no buddy, another owned player. The box is moved by
// the offset (relative to the player's orientation if asked) and grown all round and upwards.
bool Simp_ClientEntity_Player::DoesBoxIntersectWithBuddy(const Asura_Vector_3 &xOffset, bool bRelative, float fGrow,
                                                         float fRaise) const
{
    if (!m_pxDynamicObject)
        return false;
    Asura_Bounding_Box xBox = m_pxDynamicObject->GetCollisionObject()->GetBoundingBox();
    xBox.Displace(*GetCurrentPosition());
    if (fGrow > 0.0f)
        xBox.Grow(fGrow);
    if (fRaise > 0.0f) {
        xBox.MinY -= fRaise;
        xBox.MaxY += fRaise;
    }
    if (bRelative)
        xBox.Displace(xOffset * *GetCurrentOrientation());
    else
        xBox.Displace(xOffset);

    bool bFound = false;
    Asura_Bounding_Box xBuddyBox;
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xBuddyIt(&Simp_ServerActor_NPC::s_xBuddies); !xBuddyIt.Done();
         xBuddyIt.Next(true)) {
        const Simp_ServerActor_NPC *pxBuddy = xBuddyIt.GetCurrent();
        if (pxBuddy && pxBuddy->m_bIsActive) {
            xBuddyBox = pxBuddy->m_pxDynamicObject->GetBoundingBox();
            bFound = true;
            break;
        }
    }
    if (!bFound) {
        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next(true)) {
            const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->m_uOwnerGUID != ASURA_GUID_UNREGISTERED && pxPlayer->GetGuid() != GetGuid()) {
                xBuddyBox = pxPlayer->m_pxDynamicObject->GetCollisionObject()->GetBoundingBox();
                xBuddyBox.Displace(*pxPlayer->GetCurrentPosition());
                bFound = true;
                break;
            }
        }
    }
    if (bFound && xBox.Intersects(xBuddyBox))
        return true;
    return false;
}

// A hidden player's physics object is ignored.
void Simp_ClientEntity_Player::OnVisibilityChanged()
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetIgnore(IsInvisible());
    Simp_ClientEntity_Actor::OnVisibilityChanged();
}

void Simp_ClientEntity_Player::HealthChanged(float fOldHealth)
{
}

// Radial attack only starts from idle, run, walk, two of the landing moves, or no move.
bool Simp_ClientEntity_Player::IsRadialAttackAvailable() const
{
    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (pxMove) {
        unsigned int uHash = pxMove->m_uHash;
        if (uHash == 0x6bf41327 || uHash == 0xe3f7c0c6 || uHash == 0xe62077b0 || uHash == 0xc2565348 ||    // "Simp_Move_Melee_Idle", "Simp_Move_Punch", "Simp_Move_Punch_RunExit", "Simp_Move_Punch_Combo_2"
            uHash == 0xd88d6832)    // "Simp_Move_Punch_Combo_2_RunExit"
            return true;
        return false;
    }
    return true;
}

// Only one player has dance mode at a time. Entering it takes it from the other owned player.
void Simp_ClientEntity_Player::SetInDDRMode(bool bInDDRMode)
{
    if (bInDDRMode) {
        for (Asura_Hashed_List_It<Simp_ClientEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
            Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer && pxPlayer->m_uOwnerGUID != ASURA_GUID_UNREGISTERED && pxPlayer->GetGuid() != GetGuid()) {
                pxPlayer->SetInDDRMode(false);
                break;
            }
        }
        s_uCurrentDDRPlayer = GetGuid();
    } else {
        s_uCurrentDDRPlayer = 999;
    }
    m_bIsInDDRMode = bInDDRMode;
}

bool Simp_ClientEntity_Player::IsAnyPlayerInDDRMode()
{
    return s_uCurrentDDRPlayer != 999;
}

void Simp_ClientEntity_Player::PreventLedgeGrab()
{
    m_fLedgeGrabPreventionTimer = 0.2f;
}

void Simp_ClientEntity_Player::UpdateLedgeGrabPrevention()
{
    if (m_fLedgeGrabPreventionTimer > 0.0f)
        m_fLedgeGrabPreventionTimer = Asura_Maths::Max(m_fLedgeGrabPreventionTimer - Asura_Timers::GetGameTimeSlice(),
                                                       0.0f);
}

// Shows the immunity effect on the player's root bone while the server player is immune; removes it after.
#pragma push
#pragma inline_max_auto_size(100)
void Simp_ClientEntity_Player::UpdateImmunityPFX()
{
    Simp_ServerEntity_Player *pxServerPlayer = FindAttractorParent(Simp_ServerEntity_Player::s_xList, GetGuid());
    if (!pxServerPlayer)
        return;
    if (!m_bImmunityPFXAttached) {
        if (pxServerPlayer->ShouldDisplayImmunityPFX()) {
            Asura_Animation *pxAnimation = GetShapeInstance()->GetAnimation();
            if (pxAnimation) {
                Asura_AnimationAttachment_BoneRelativePFX *pxPFX =
                    new Asura_AnimationAttachment_BoneRelativePFX(GetImmunityPFX(), (unsigned short)128);
                if (pxPFX->LinkAttachment_BoneRelative(pxAnimation, Asura_Maths::ZeroVector3,
                                                       Asura_Maths::IdentityQuat, 1, true))
                    pxPFX->SetID(50068);
                m_bImmunityPFXAttached = true;
            }
        }
    } else if (!pxServerPlayer->ShouldDisplayImmunityPFX()) {
        Asura_Animation *pxAnimation = GetShapeInstance()->GetAnimation();
        if (pxAnimation) {
            Asura_AnimationAttachment *pxAttachment = pxAnimation->GetAttachmentByID(50068);
            if (pxAttachment)
                pxAttachment->UnlinkAttachment();
            m_bImmunityPFXAttached = false;
        }
    }
}
#pragma pop

unsigned int Simp_ClientEntity_Player::GetImmunityPFX()
{
    return 0;
}

// No thought bubble during cutscenes, or while a cliche, collectible or power-up message is on screen.
bool Simp_ClientEntity_Player::CanShowThoughtBubble()
{
    return !(Asura_Render::s_bCutsceneHasCameraControl || Simp_Player_HUD::s_uNumActiveClicheInterrupts ||
             Simp_Player_HUD::s_uNumActiveCollectibleInterrupts || Simp_Player_HUD::s_uNumActivePowerupInterrupts);
}

bool Simp_ClientEntity_Player::IsJumpPermitted() const
{
    return m_fJumpPreventionTimer <= 0.0f;
}

void Simp_ClientEntity_Player::PreventJump()
{
    m_fJumpPreventionTimer = 0.5f;
}

void Simp_ClientEntity_Player::UpdateJumpPrevention()
{
    if (m_fJumpPreventionTimer > 0.0f) {
        m_fJumpPreventionTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fJumpPreventionTimer <= 0.0f)
            m_fJumpPreventionTimer = 0.0f;
    }
}

// Charging needs a move the radial attack can start from, and enough power.
bool Simp_ClientEntity_Player::CanCharge() const
{
    return Simp_ClientEntity_Player::IsRadialAttackAvailable() && m_fPower >= m_xMetrics.m_fRadialAttackPowerCost;
}

// Shows the charging effect on the player's root bone once the radial attack has charged for a fifth of a second.
// Removed when the charge stops or can't be paid for any more.
#pragma push
#pragma inline_max_auto_size(100)
void Simp_ClientEntity_Player::UpdateChargingPFX()
{
    if (!m_bChargingPFXAttached) {
        if (m_fRadialChargeTime >= 0.2f && CanCharge()) {
            Asura_Animation *pxAnimation = GetShapeInstance()->GetAnimation();
            if (pxAnimation) {
                Asura_AnimationAttachment_BoneRelativePFX *pxPFX =
                    new Asura_AnimationAttachment_BoneRelativePFX(0xddebaa66, (unsigned short)128);    // "Gen_Charging_E"
                if (pxPFX->LinkAttachment_BoneRelative(pxAnimation, Asura_Maths::ZeroVector3,
                                                       Asura_Maths::IdentityQuat, 1, true))
                    pxPFX->SetID(50075);
                m_bChargingPFXAttached = true;
            }
        }
    } else if (m_fRadialChargeTime < 0.2f || !CanCharge()) {
        Asura_Animation *pxAnimation = GetShapeInstance()->GetAnimation();
        if (pxAnimation) {
            Asura_AnimationAttachment *pxAttachment = pxAnimation->GetAttachmentByID(50075);
            if (pxAttachment)
                pxAttachment->UnlinkAttachment();
            m_bChargingPFXAttached = false;
        }
    }
}
#pragma pop
