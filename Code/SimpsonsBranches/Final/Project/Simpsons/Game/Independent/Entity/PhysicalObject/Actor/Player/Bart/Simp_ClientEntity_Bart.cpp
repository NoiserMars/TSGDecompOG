// Client Bart. The slingshot is a separate anim linked to his model: draw plays the draw anim, fire sends a
// projectile of the current ammo type to the server, and it's put away after a while idle or when a move needs his
// hands. Bartman: cape + belt (contrail effects while gliding) for 30s. Wire grab moves link the wire grab object;
// grapple moves use a beam to the best grapple attractor in reach. In Bart Wings he's Bartman throughout and steers
// with the stick tilt.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_Bart_Message.h"
#include "Simp_Player.h"
#include "Simp_Player_ControlData.h"
#include "Simp_Moves.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Player_Melee_Moves.h"
#include "Simp_Player_Pole_Moves.h"
#include "Simp_Player_Ladder_Moves.h"
#include "Simp_Player_Ledge_Moves.h"
#include "Simp_Bart_Moves.h"
#include "Simp_Bart_WireGrab_Moves.h"
#include "Simp_Bart_WallClimb_Moves.h"
#include "Simp_Bart_Grapple_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_HUD_System.h"
#include "Simp_Bart_HUD.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Settings.h"
#include "Simp_Rumble_System.h"
#include "Simp_ClientEntity_BartRing.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_PFX_Effect.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_Animation_System.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_Hierarchy.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Timers.h"
#include "Asura_Render.h"
#include "Asura_RGBA.h"
#include "Asura_Beam.h"
#include "Asura_Beam_System.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Chunk_Attractors.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_TextureManagement.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_CommandConsole.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "MSL_math.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_Hash.h"
#include "Simp_GameCamera.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// The Bart list uses a specialised ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_Bart>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Bart> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Bart>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

inline unsigned int Asura_Animation::GetSkinHashID() const
{
    return Skin ? Skin->m_uNameHashID : 0;
}

inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

// The player's header inlines.
inline void Simp_ClientEntity_Player::ClearFidgetHash() { m_uFidgetHash = 0; }
inline unsigned int Simp_ClientEntity_Player::GetFidgetHashID() const { return m_uFidgetHash; }
inline bool Simp_ClientEntity_Player::IsBerserkRequested() const { return m_bBerserkRequested; }
inline bool Simp_ClientEntity_Player::IsRadialChargingRequested() const { return m_bRadialChargingRequested; }
inline bool Simp_ClientEntity_Player::IsPlayerRadialAttackRequested() const { return m_bRadialAttackRequested; }
inline bool Simp_ClientEntity_Player::IsPlayerPunch3Requested() const { return m_bPlayerPunch3Requested; }
inline bool Simp_ClientEntity_Player::IsPlayerPunch2Requested() const { return m_bPlayerPunch2Requested; }
inline bool Simp_ClientEntity_Player::IsPlayerPunch1Requested() const { return m_bPlayerPunch1Requested; }
inline float Simp_ClientEntity_Player::GetTargetRange() const { return 30.0f; }
inline bool Simp_ClientEntity_Player::IsRequestingAttractor() const { return m_bAttractorRequested; }
inline bool Simp_ClientEntity_Player::TargetOnCamera() const { return false; }

static inline Asura_AnimationController_Animation *FindController(Asura_Animation *pxAnimation, const unsigned int &uHash)
{
    return pxAnimation->GetControllerAnimationFromHash(uHash);
}

// The slingshot's current controller.
static inline Asura_AnimationController_Animation *FindSlingshotController(const Simp_ClientEntity_Bart *pxBart)
{
    return pxBart->m_pxSlingshotAnimation->GetControllerAnimationFromHash(pxBart->m_uSlingshotAnimHash);
}

// Adds an animation's mirror and reverse flags from the animation table.
static inline void AddAnimTableFlags(const Simp_ClientEntity_Actor *pxActor, unsigned int uAnimID, unsigned int &uFlags)
{
    const Asura_AnimTable *pxTable = pxActor->m_pxAnimTable;
    if (pxTable->m_ppxAnimFlags) {
        const Asura_AnimTable_AnimFlags &xFlags = pxTable->GetAnimFlags(pxActor->m_uCurrentAnimTablePage, uAnimID, 1);
        if (xFlags.m_bMirrored)
            uFlags |= 0x40000;
        if (xFlags.m_bReversed)
            uFlags |= 0x20000;
    }
}

// True if a move plays its own animation (not a secondary one).
static inline bool IsPrimaryAnimMove(const Simp_Move *pxMove)
{
    return pxMove->m_uAnimID && !pxMove->m_bSecondaryAnim;
}

// Finds a compiled attractor by ID in the attractor system's hashed list; 999 is no attractor.
static inline const Asura_Attractor_Compiled *FindGrappleAttractor(unsigned int uID)
{
    Asura_Attractor_System *pxSystem = Asura_Attractor_System::s_pxInstance;
    if (uID == 999) return 0;
    const Asura_Hashed_List<Asura_Attractor_Compiled> &xList = pxSystem->m_xHandler.m_xAttractorList;
    Asura_Attractor_Compiled *pxAttractor;
    Asura_Hashed_Node<Asura_Attractor_Compiled> *pxNode = xList.m_ppxHeadOfList[uID & (xList.m_uHashSize - 1)];
    for (; pxNode; pxNode = pxNode->m_pxNext) {
        pxAttractor = pxNode->m_pxObject;
        if (uID == pxAttractor->m_uID && !pxNode->m_bDeleted) return pxAttractor;
    }
    return 0;
}

// Whether Bart is Bartman.
static inline bool IsBartman(const Simp_ClientEntity_Bart *pxBart)
{
    return pxBart->m_fBartmanRemainingTime > 0.0f;
}

// Shows a line in the debug display. Release build shows nothing.
static inline void DebugLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd, const Asura_RGBA &xColour,
                             float fRenderTime, unsigned int uID)
{
}

// Angle limits for Bart's aim and head while posing.
static Asura_Euler_3 xSIMP_BART_POSE_AIM_LIMTS_HIGH(0.34906587f, 1.3962634f, 0.0f);
static Asura_Euler_3 xSIMP_BART_POSE_AIM_LIMTS_LOW(-0.34906587f, -1.3962634f, 0.0f);
static Asura_Euler_3 xSIMP_BART_POSE_HEAD_LIMTS_HIGH(0.34906587f, 1.5707964f, 0.0f);
static Asura_Euler_3 xSIMP_BART_POSE_HEAD_LIMTS_LOW(-0.5235988f, -1.5707964f, 0.0f);

// Effect for a flak hit in Bart Wings.
static unsigned int uFLAK_HIT_PFX_TEMPLATE = Asura_GetHashID("bwings_flakburst_01_E");

// The grapple beam.
static Asura_Beam_Template g_xGrappleBeamTemplate = {
    0.1f, 0.1f, 0.0f, 0.0f, 0.0f, 0xf6de6152, -1,    // "Rope.tga"
    {{1.0f, 1.0f, 1.0f, 1.0f}}, {{1.0f, 1.0f, 1.0f, 1.0f}}, {{1.0f, 1.0f, 1.0f, 1.0f}}, {{1.0f, 1.0f, 1.0f, 1.0f}}
};

// Cape's two contrail markers and their effect IDs.
static const unsigned int auContrailMarkerPoints[2] = {0x47467656, 0x4746765c};    // "ribbonL", "ribbonR"
static const unsigned int auContrailAttachIDs[2] = {50009, 50010};

// Ammo type picked from the console (0 = default).
static int s_iAmmoType;

float Simp_ClientEntity_Bart::s_fSlingshotDamage = 40.0f;
float Simp_ClientEntity_Bart::s_fWristRocketDamage = 60.0f;
float Simp_ClientEntity_Bart::s_fSlingshotSpecialDamage = 80.0f;
float Simp_ClientEntity_Bart::s_fWristRocketSpecialDamage = 120.0f;

// Every client Bart.
Asura_Hashed_List<Simp_ClientEntity_Bart> Simp_ClientEntity_Bart::s_xList;

// True if Bart's model wears the alternate skin.
static inline bool IsAlternateSkin(const Simp_ClientEntity_Bart *pxBart)
{
    const Asura_Animation *pxAnimation = pxBart->m_xShapeInstance.m_pxAnimation;
    if (pxAnimation && pxAnimation->GetSkinHashID() == 0xec256720)    // "bart_Gi"
        return true;
    return false;
}

// Cape skin. The second version when forced or allowed by the glide level, for either model skin.
static inline unsigned int GetCapeSkinHash(const Simp_ClientEntity_Bart *pxBart)
{
    unsigned int uLevel;
    if (pxBart->m_bForceUseV2Cape) {
        uLevel = 2;
    } else {
        uLevel = 1;
        if (pxBart->m_bAllowUseV2Cape)
            uLevel = Simp_PlayerUpgrades::m_uBartGlideLevel;
    }
    bool bAlternate = IsAlternateSkin(pxBart);
    unsigned int uSkin;
    if (uLevel == 1) {
        uSkin = 0x98893914;    // "Bartcape"; "bartcape"
        if (bAlternate)
            uSkin = 0xe6431cca;    // "bartman_GI_cape"
    } else {
        uSkin = 0x789de99e;    // "bartcape2"
        if (bAlternate)
            uSkin = 0x61ef184c;    // "bartman_GI_cape02"
    }
    return uSkin;
}

// Gives the eyelid linked at a marker the model's texture.
static inline void CopyTexIDToEyelid(Asura_Animation *pxAnimation, unsigned int uMarkerHash, int iBartID, int iHomerID,
                                     int iMargeID, int iLisaID)
{
    int iIndex = -1;
    if (pxAnimation->Skin && pxAnimation->Skin->GetMarkerPointIndex(uMarkerHash, iIndex)) {
        Asura_AnimationAttachment *pxAttachment = pxAnimation->GetAttachmentFromMarkerIndex(iIndex);
        if (pxAttachment) {
            int iID = pxAttachment->GetID();
            if (iID == iBartID || iID == iHomerID || iID == iMargeID || iID == iLisaID)
                pxAttachment->GetAttachedAnimation()->SetAnimTexID(pxAnimation->GetAnimTexID());
        }
    }
}

Simp_ClientEntity_Bart::Simp_ClientEntity_Bart()
    : m_uBartFlags(0), m_fSlingshotCharge(0.0f), m_eSlingshotState(0), m_fSlingshotIdleTimer(0.0f),
      m_fMaxCapeFallSpeed(0.0f), m_fBartmanRemainingTime(0.0f), m_uGrappleBeamID(0), m_fGrappleLifetime(0.0f),
      m_xGrappleTarget(Asura_Maths::ZeroVector3), m_pxCapeAnimation(0), m_uCapeAnimControllerHash(0),
      m_pxBeltAnimation(0), m_pxWireGrabObjectAnimation(0), m_uCapePFXTemplate(0), m_pxSlingshotAnimation(0),
      m_uSlingshotAnimHash(0), m_uSlingshotPlayerAnimHash(0),
      m_xLastGrappleAttractorCachePoint(1.0e30f, 1.0e30f, 1.0e30f), m_uNumGrappleAttractors(0),
      m_uBestGrappleAttractorID(0), m_uGrappleAttractorNode(0), m_fGrappleAttractorCacheTimer(0.0f),
      m_xBartWingsTiltDirection(Asura_Maths::ZeroVector2), m_fFlakHitTimer(0.0f)
{
    Classification = SIMP_ENTITYCLASS_BART;

    for (unsigned int u = 0; u < NUM_SIMP_PROJECTILES; ++u)
        m_auAmmoCounts[u] = 0;
    for (unsigned int u = 0; u < 16; ++u)
        m_auGrappleAttractorIDs[u] = 0;

    m_pxMovementSystem = new Simp_Movement_System(this);

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS)
        m_pxMovementSystem->AddInitialMove(new Simp_Bart_Move_Wings(m_pxMovementSystem));
    else
        SetupMoves();

    s_xList.AddToList(this);

    m_pxHUD = Simp_HUD_System::RegisterHUD(this);

    if (g_xGrappleBeamTemplate.iTileHandle == -1)
        Asura_Beam_System::SetupTemplates(&g_xGrappleBeamTemplate, 1);
}

// Creates Bart's moves, gives the jump and flinch moves his sound events and links which move may follow which.
void Simp_ClientEntity_Bart::SetupMoves()
{
    Simp_Move_StartJump *pxStartJump = new Simp_Move_StartJump(m_pxMovementSystem);
    Simp_Move_Land *pxLand = new Simp_Move_Land(m_pxMovementSystem);
    Simp_Move_SmallFall *pxSmallFall = new Simp_Move_SmallFall(m_pxMovementSystem);
    Simp_Move_Falling *pxFalling = new Simp_Move_Falling(m_pxMovementSystem);
    Simp_Move_InAirJump *pxInAirJump = new Simp_Move_InAirJump(m_pxMovementSystem);
    Simp_Bart_Move_Glide *pxGlide = new Simp_Bart_Move_Glide(m_pxMovementSystem);
    Simp_Move_Flung *pxFlung = new Simp_Move_Flung(m_pxMovementSystem);
    Simp_Move_Attractor_ExitJump *pxExitJump = new Simp_Move_Attractor_ExitJump(m_pxMovementSystem);
    Simp_Move_JumpAttack *pxJumpAttack = new Simp_Move_JumpAttack(m_pxMovementSystem);
    Simp_Move_Punch *pxPunch = new Simp_Move_Punch(m_pxMovementSystem);
    Simp_Move_Punch_RunExit *pxPunchRunExit = new Simp_Move_Punch_RunExit(m_pxMovementSystem);
    Simp_Move_Punch_Combo_2 *pxPunchCombo2 = new Simp_Move_Punch_Combo_2(m_pxMovementSystem);
    Simp_Move_Punch_Combo_2_RunExit *pxPunchCombo2RunExit = new Simp_Move_Punch_Combo_2_RunExit(m_pxMovementSystem);
    Simp_Move_Punch_Combo_3 *pxPunchCombo3 = new Simp_Move_Punch_Combo_3(m_pxMovementSystem);
    Simp_Move_Punch_Combo_Jump *pxPunchComboJump = new Simp_Move_Punch_Combo_Jump(m_pxMovementSystem);
    Simp_Move_Radial_Attack *pxRadialAttack = new Simp_Move_Radial_Attack(m_pxMovementSystem);
    Simp_Move_Melee_Idle *pxMeleeIdle = new Simp_Move_Melee_Idle(m_pxMovementSystem);
    Simp_Move_LightFlinch *pxLightFlinch = new Simp_Move_LightFlinch(m_pxMovementSystem);
    Simp_Move_MediumFlinch *pxMediumFlinch = new Simp_Move_MediumFlinch(m_pxMovementSystem);
    Simp_Move_HeavyFlinch *pxHeavyFlinch = new Simp_Move_HeavyFlinch(m_pxMovementSystem);
    Simp_Move_KnockdownLand *pxKnockdownLand = new Simp_Move_KnockdownLand(m_pxMovementSystem);
    Simp_Move_KnockdownDazed *pxKnockdownDazed = new Simp_Move_KnockdownDazed(m_pxMovementSystem);
    Simp_Move_KnockdownGetUp *pxKnockdownGetUp = new Simp_Move_KnockdownGetUp(m_pxMovementSystem);
    new Simp_Move_DeathVolume(m_pxMovementSystem);
    new Simp_Move_Use(m_pxMovementSystem);
    new Simp_Move_ReviveBuddy(m_pxMovementSystem);
    Simp_Move_Pole_EnterBottom *pxPoleEnterBottom = new Simp_Move_Pole_EnterBottom(m_pxMovementSystem, 0xd12205e3);
    Simp_Move_Pole_EnterJump *pxPoleEnterJump = new Simp_Move_Pole_EnterJump(m_pxMovementSystem);
    Simp_Move_Pole_Rest *pxPoleRest = new Simp_Move_Pole_Rest(m_pxMovementSystem);
    Simp_Move_Pole_ClimbUp *pxPoleClimbUp = new Simp_Move_Pole_ClimbUp(m_pxMovementSystem);
    Simp_Move_Pole_SlideDown *pxPoleSlideDown = new Simp_Move_Pole_SlideDown(m_pxMovementSystem);
    Simp_Move_Pole_SlideStop *pxPoleSlideStop = new Simp_Move_Pole_SlideStop(m_pxMovementSystem);
    Simp_Move_Pole_TurnLeft *pxPoleTurnLeft = new Simp_Move_Pole_TurnLeft(m_pxMovementSystem);
    Simp_Move_Pole_TurnRight *pxPoleTurnRight = new Simp_Move_Pole_TurnRight(m_pxMovementSystem);
    Simp_Move_Pole_ExitBottom *pxPoleExitBottom = new Simp_Move_Pole_ExitBottom(m_pxMovementSystem);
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
    Simp_Move_LedgeEnterWallClimb *pxLedgeEnterWallClimb = new Simp_Move_LedgeEnterWallClimb(m_pxMovementSystem);
    Simp_Move_LedgeRest *pxLedgeRest = new Simp_Move_LedgeRest(m_pxMovementSystem);
    Simp_Move_LedgeExitTop *pxLedgeExitTop = new Simp_Move_LedgeExitTop(m_pxMovementSystem);
    Simp_Move_LedgeMove *pxLedgeMove = new Simp_Move_LedgeMove(m_pxMovementSystem);
    Simp_Move_LedgeCorner *pxLedgeCorner = new Simp_Move_LedgeCorner(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_Mount *pxWireGrabMount = new Simp_Bart_Move_WireGrab_Mount(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_Idle *pxWireGrabIdle = new Simp_Bart_Move_WireGrab_Idle(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_Forward *pxWireGrabForward = new Simp_Bart_Move_WireGrab_Forward(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_Stop *pxWireGrabStop = new Simp_Bart_Move_WireGrab_Stop(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_Turn_Left *pxWireGrabTurnLeft = new Simp_Bart_Move_WireGrab_Turn_Left(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_Turn_Right *pxWireGrabTurnRight = new Simp_Bart_Move_WireGrab_Turn_Right(m_pxMovementSystem);
    Simp_Bart_Move_WireGrab_ExitDrop *pxWireGrabExitDrop = new Simp_Bart_Move_WireGrab_ExitDrop(m_pxMovementSystem);
    Simp_Bart_Move_WallClimb_Rest *pxWallClimbRest = new Simp_Bart_Move_WallClimb_Rest(m_pxMovementSystem);
    Simp_Bart_Move_WallClimb_Climb *pxWallClimbClimb = new Simp_Bart_Move_WallClimb_Climb(m_pxMovementSystem);
    Simp_Bart_Move_WallClimb_EnterTop *pxWallClimbEnterTop = new Simp_Bart_Move_WallClimb_EnterTop(m_pxMovementSystem);
    Simp_Bart_Move_WallClimb_EnterBottom *pxWallClimbEnterBottom =
        new Simp_Bart_Move_WallClimb_EnterBottom(m_pxMovementSystem, 0x7eb6a079);    // "Simp_Bart_Move_WallClimb_EnterBottom"
    Simp_Bart_Move_WallClimb_ExitBottom *pxWallClimbExitBottom = new Simp_Bart_Move_WallClimb_ExitBottom(m_pxMovementSystem);
    Simp_Bart_Move_WallClimb_EnterJump *pxWallClimbEnterJump = new Simp_Bart_Move_WallClimb_EnterJump(m_pxMovementSystem);
    Simp_Bart_Move_GrappleThrow *pxGrappleThrow = new Simp_Bart_Move_GrappleThrow(m_pxMovementSystem);
    Simp_Bart_Move_GrappleThrowFall *pxGrappleThrowFall = new Simp_Bart_Move_GrappleThrowFall(m_pxMovementSystem);
    Simp_Bart_Move_GrappleFly *pxGrappleFly = new Simp_Bart_Move_GrappleFly(m_pxMovementSystem);

    pxStartJump->m_pxSoundEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2de9b1a, false);    // "code_bart_jump"
    pxInAirJump->m_pxSoundEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xeff88771, false);    // "code_bart_in_air_jump"
    pxLightFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2e109c2, false);    // "code_bart_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2e109c2, false);    // "code_bart_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa2e109c2, false);    // "code_bart_pain"

    m_pxMovementSystem->AddInitialMove(pxStartJump);
    m_pxMovementSystem->AddInitialMove(pxSmallFall);
    m_pxMovementSystem->AddInitialMove(pxLadderEnter);
    m_pxMovementSystem->AddInitialMove(pxLadderEnterTop);
    m_pxMovementSystem->AddInitialMove(pxLedgeEnterJump);
    m_pxMovementSystem->AddInitialMove(pxLedgeEnterTop);
    m_pxMovementSystem->AddInitialMove(pxPoleEnterBottom);
    m_pxMovementSystem->AddInitialMove(pxPunch);
    m_pxMovementSystem->AddInitialMove(pxRadialAttack);
    m_pxMovementSystem->AddInitialMove(pxWallClimbEnterBottom);
    m_pxMovementSystem->AddInitialMove(pxGrappleThrow);

    pxPunch->SetNextMoves(4, pxMeleeIdle, pxPunchCombo2, pxRadialAttack, pxPunchRunExit);
    pxPunchRunExit->SetNextMoves(3, pxMeleeIdle, pxPunchCombo2, pxRadialAttack);
    pxPunchCombo2->SetNextMoves(5, pxMeleeIdle, pxPunchCombo3, pxPunchComboJump, pxRadialAttack, pxPunchCombo2RunExit);
    pxPunchCombo2RunExit->SetNextMoves(4, pxMeleeIdle, pxPunchCombo3, pxPunchComboJump, pxRadialAttack);
    pxPunchCombo3->SetNextMoves(1, pxMeleeIdle);
    pxPunchComboJump->SetNextMoves(1, pxMeleeIdle);
    pxRadialAttack->SetNextMoves(1, pxMeleeIdle);
    pxMeleeIdle->SetNextMoves(5, pxPunch, pxStartJump, pxFalling, pxGrappleThrow, pxRadialAttack);

    pxLightFlinch->SetNextMoves(2, pxFalling, pxInAirJump);
    pxMediumFlinch->SetNextMoves(2, pxFalling, pxInAirJump);
    pxHeavyFlinch->SetNextMoves(1, pxKnockdownLand);
    pxKnockdownLand->SetNextMoves(1, pxKnockdownDazed);
    pxKnockdownDazed->SetNextMoves(1, pxKnockdownGetUp);

    pxLadderEnter->SetNextMoves(2, pxLadderRest, pxLadderExitTop);
    pxLadderRest->SetNextMoves(5, pxExitJump, pxLadderClimbUp, pxLadderSlideDown, pxLadderExitTop, pxLadderExitBottom);
    pxLadderEnterJump->SetNextMoves(5, pxLadderRest, pxLadderClimbUp, pxLadderSlideDown, pxLadderExitTop,
                                    pxLadderExitBottom);
    pxLadderClimbUp->SetNextMoves(4, pxExitJump, pxLadderSlideDown, pxLadderRest, pxLadderExitTop);
    pxLadderSlideDown->SetNextMoves(3, pxExitJump, pxLadderExitBottom, pxLadderSlideStop);
    pxLadderSlideStop->SetNextMoves(4, pxExitJump, pxLadderExitBottom, pxLadderClimbUp, pxLadderRest);
    pxLadderEnterTop->SetNextMoves(3, pxLadderSlideDown, pxLadderRest, pxLadderExitBottom);
    pxLadderExitTop->SetNextMoves(1, pxExitJump);

    pxLedgeEnterTop->SetNextMoves(2, pxExitJump, pxLedgeEnterJump);
    pxLedgeEnterJump->SetNextMoves(3, pxExitJump, pxLedgeExitTop, pxLedgeRest);
    pxLedgeEnterWallClimb->SetNextMoves(2, pxExitJump, pxLedgeRest);
    pxLedgeRest->SetNextMoves(6, pxExitJump, pxLedgeExitTop, pxLedgeMove, pxLedgeCorner, pxWallClimbEnterTop,
                              pxLadderSlideDown);
    pxLedgeMove->SetNextMoves(4, pxExitJump, pxLedgeRest, pxLedgeCorner, pxWallClimbEnterTop);
    pxLedgeCorner->SetNextMoves(2, pxExitJump, pxLedgeRest);
    pxLedgeExitTop->SetNextMoves(1, pxExitJump);

    pxWireGrabMount->SetNextMoves(6, pxWireGrabExitDrop, pxStartJump, pxWireGrabForward, pxWireGrabTurnLeft,
                                  pxWireGrabTurnRight, pxWireGrabIdle);
    pxWireGrabIdle->SetNextMoves(5, pxWireGrabExitDrop, pxStartJump, pxWireGrabForward, pxWireGrabTurnLeft,
                                 pxWireGrabTurnRight);
    pxWireGrabForward->SetNextMoves(5, pxWireGrabExitDrop, pxStartJump, pxWireGrabTurnLeft, pxWireGrabTurnRight,
                                    pxWireGrabStop);
    pxWireGrabStop->SetNextMoves(6, pxWireGrabExitDrop, pxStartJump, pxWireGrabForward, pxWireGrabTurnLeft,
                                 pxWireGrabTurnRight, pxWireGrabIdle);
    pxWireGrabTurnLeft->SetNextMoves(3, pxWireGrabExitDrop, pxStartJump, pxWireGrabIdle);
    pxWireGrabTurnRight->SetNextMoves(3, pxWireGrabExitDrop, pxStartJump, pxWireGrabIdle);

    pxWallClimbRest->SetNextMoves(2, pxWallClimbClimb, pxExitJump);
    pxWallClimbClimb->SetNextMoves(4, pxWallClimbRest, pxWallClimbExitBottom, pxLedgeEnterWallClimb, pxExitJump);
    pxWallClimbEnterBottom->SetNextMoves(1, pxWallClimbRest);
    pxWallClimbEnterJump->SetNextMoves(1, pxWallClimbRest);
    pxWallClimbEnterTop->SetNextMoves(2, pxWallClimbClimb, pxWallClimbRest);

    pxPoleEnterBottom->SetNextMoves(1, pxPoleRest);
    pxPoleEnterJump->SetNextMoves(1, pxPoleRest);
    pxPoleRest->SetNextMoves(6, pxPoleClimbUp, pxPoleSlideDown, pxPoleTurnLeft, pxPoleTurnRight, pxPoleExitBottom,
                             pxExitJump);
    pxPoleClimbUp->SetNextMoves(2, pxPoleRest, pxExitJump);
    pxPoleSlideDown->SetNextMoves(3, pxPoleExitBottom, pxExitJump, pxPoleSlideStop);
    pxPoleSlideStop->SetNextMoves(4, pxPoleSlideDown, pxPoleClimbUp, pxPoleRest, pxExitJump);
    pxPoleTurnLeft->SetNextMoves(2, pxPoleRest, pxExitJump);
    pxPoleTurnRight->SetNextMoves(2, pxPoleRest, pxExitJump);

    pxStartJump->SetNextMoves(11, pxLand, pxGlide, pxLedgeEnterJump, pxWireGrabMount, pxLadderEnterJump,
                              pxPoleEnterJump, pxWallClimbEnterJump, pxGrappleThrowFall, pxJumpAttack, pxFalling,
                              pxInAirJump);
    pxSmallFall->SetNextMoves(10, pxStartJump, pxGlide, pxLedgeEnterJump, pxWireGrabMount, pxLadderEnterJump,
                              pxPoleEnterJump, pxWallClimbEnterJump, pxGrappleThrowFall, pxFalling, pxLedgeEnterTop);
    pxInAirJump->SetNextMoves(10, pxLand, pxGlide, pxLedgeEnterJump, pxWireGrabMount, pxLadderEnterJump,
                              pxPoleEnterJump, pxWallClimbEnterJump, pxGrappleThrowFall, pxJumpAttack, pxFalling);
    pxFlung->SetNextMoves(9, pxLand, pxGlide, pxLedgeEnterJump, pxWireGrabMount, pxLadderEnterJump, pxPoleEnterJump,
                          pxWallClimbEnterJump, pxGrappleThrowFall, pxFalling);
    pxFalling->SetNextMoves(8, pxLand, pxGlide, pxLedgeEnterJump, pxWireGrabMount, pxLadderEnterJump, pxPoleEnterJump,
                            pxWallClimbEnterJump, pxGrappleThrowFall);
    pxGlide->SetNextMoves(8, pxLand, pxFalling, pxLedgeEnterJump, pxWireGrabMount, pxLadderEnterJump, pxPoleEnterJump,
                          pxWallClimbEnterJump, pxGrappleThrowFall);
    pxLand->SetNextMoves(6, pxStartJump, pxLadderEnter, pxPoleEnterBottom, pxLedgeEnterTop, pxWallClimbEnterBottom,
                         pxGrappleThrowFall);
    pxExitJump->SetNextMoves(1, pxStartJump);
    pxJumpAttack->SetNextMoves(1, pxLand);
    pxGrappleThrow->SetNextMoves(1, pxGrappleFly);
    pxGrappleThrowFall->SetNextMoves(1, pxGrappleFly);
    pxGrappleFly->SetNextMoves(1, pxFalling);
}

Simp_ClientEntity_Bart::~Simp_ClientEntity_Bart()
{
    s_xList.RemoveFromList(this);

    delete m_pxCapeAnimation;
    delete m_pxBeltAnimation;
    delete m_pxWireGrabObjectAnimation;
    delete m_pxSlingshotAnimation;

    DestroyGrappleBeam();

    Simp_HUD_System::UnregisterHUD(m_pxHUD);
}

void Simp_ClientEntity_Bart::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Bart)->InitialiseFromUpdateMsg(pxMsg);
}

// Client update. The first one places his physics body. A flak hit in Bart Wings shows its effect in front of him and
// slows him down for a moment.
bool Simp_ClientEntity_Bart::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_Bart_ClientUpdate *pxUpdate = (const Simp_Message_Bart_ClientUpdate *)pxMessage->m_pData;
        if (pxUpdate) {
            pxUpdate->Extract_Bart(this, pxMessage->GetSentTime());
            ProcessClientUpdate(pxUpdate, pxMessage->GetSentTime(), !m_bDoneInitialUpdate);
            if (!m_bDoneInitialUpdate) {
                m_pxDynamicObject->SetPosition(*GetCurrentPosition());
                m_pxDynamicObject->SetOrientation(*GetCurrentOrientation());
                m_bDoneInitialUpdate = true;
            }
        }
        return true;
    }
    case SIMP_MSGID_FLAK_HIT:
        if (pxMessage->m_pData) {
            Asura_Vector_3 xFlakHit = *GetCurrentPosition();
            xFlakHit.x -= 25.0f;
            Simp_PFX_Effect::Create(xFlakHit, Asura_Maths::IdentityMatrix3x3, uFLAK_HIT_PFX_TEMPLATE, 0, 15);
            m_fFlakHitTimer = 1.5f;
        }
        return true;
    }
    return Simp_ClientEntity_Player::HandleMessage(pxMessage);
}

unsigned int Simp_ClientEntity_Bart::GetTargettingDamageTypes() const
{
    return m_auAmmoCounts[SIMP_PROJECTILE_M80] ? 545 : 513;
}

// Slingshot out, no move anim: holds it while standing, walking, running or strafing (six directions). Bartman
// contrails while gliding. The slingshot's own anim follows its state: fires when the draw ends, idle puts it away
// after 10s.
void Simp_ClientEntity_Bart::UpdateMotionAnims()
{
    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if ((pxMove && IsPrimaryAnimMove(pxMove)) || !m_eSlingshotState) {
        Simp_ClientEntity_Player::UpdateMotionAnims();
    } else {
        bool bPlay;
        unsigned int uAnim = 173;
        if (IsStrafing()) {
            if (m_fControlSpeed > 0.0f) {
                float fMoveAngle = Asura_Maths::RadiansToZeroCentredRange(m_fControlOrientY - m_fOrientY);
                if (Asura_Maths::Abs(fMoveAngle) < 0.5235988f)
                    uAnim = 180;
                else if (Asura_Maths::Abs(fMoveAngle) < 1.5707964f)
                    uAnim = fMoveAngle > 0.0f ? 182 : 181;
                else if (Asura_Maths::Abs(fMoveAngle) < 2.6179938f)
                    uAnim = fMoveAngle > 0.0f ? 179 : 178;
                else
                    uAnim = 177;
            }
        } else {
            if (m_fControlSpeed > 0.9f)
                uAnim = 206;
            else if (m_fControlSpeed > 0.0f)
                uAnim = 205;
        }

        bPlay = true;
        if (uAnim == 173 && m_uFidgetHash) {
            Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
            if (pxAnimation) {
                Asura_AnimationController_Animation *pxAnim = FindController(pxAnimation, m_uFidgetHash);
                if (pxAnim && !pxAnim->IsFinished())
                    bPlay = false;
            }
            if (bPlay)
                m_uFidgetHash = 0;
        }
        if (bPlay)
            PlayAnim(uAnim, 0x410000, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    }

    pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (pxMove && IsPrimaryAnimMove(pxMove) && pxMove->m_bPreventWeapon)
        DetachSlingshot(true);

    if (IsBartman(this)) {
        bool bIsGliding = false;
        pxMove = m_pxMovementSystem->m_pxCurrentMove;
        if (pxMove && pxMove->m_uHash == 0xbe6f402f)    // "Simp_Bart_Move_Glide"
            bIsGliding = true;
        if (!m_bBartmanPFXActive) {
            if (bIsGliding)
                AddBartmanPFXAttachments();
        } else if (!bIsGliding) {
            RemoveBartmanPFXAttachments();
        }
    }

    if (m_pxSlingshotAnimation) {
        Asura_AnimationController_Animation *pxAnim = FindSlingshotController(this);
        if (!pxAnim || pxAnim->IsFinished()) {
            switch (m_eSlingshotState) {
            case 1:
                pxMove = m_pxMovementSystem->m_pxCurrentMove;
                if (!pxMove || !IsPrimaryAnimMove(pxMove) || !pxMove->m_bPreventFire) {
                    FireSlingshot();
                    break;
                }
            default:
                if (m_eSlingshotState != 2)
                    m_fSlingshotIdleTimer = 0.0f;
                m_eSlingshotState = 2;
                {
                    unsigned int uLevel = Simp_PlayerUpgrades::m_uBartSlingshotLevel;
                    bool bIdle = false;
                    if (IsStrafing() || m_fControlSpeed <= 0.0f)
                        bIdle = true;
                    Asura_AnimationController_Animation *pxCurrent = GetCurrentAnimationController();
                    if (pxCurrent && m_pxAnimTable) {
                        unsigned int uCurrentHash = pxCurrent->m_uAnimationHash;
                        bIdle |= m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 205, 0) == uCurrentHash;
                        bIdle |= m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 206, 0) == uCurrentHash;
                    }
                    if (m_pxMovementSystem && m_pxMovementSystem->m_pxCurrentMove)
                        bIdle = false;
                    unsigned int uHash;
                    if (uLevel > 1)
                        uHash = bIdle ? 0x5abc69 : 0xb006130;
                    else
                        uHash = bIdle ? 0x5abc69 : 0xb006130;
                    if (!m_pxSlingshotAnimation->GetControllerAnimationFromHash(uHash)) {
                        pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                            uHash, 9, 16, uHash, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);
                        if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
                            m_uSlingshotAnimHash = pxAnim->m_uAnimationHash;
                    }
                }
                break;
            case 0:
            case 4:
                DetachSlingshot(true);
                break;
            }
        }
        if (m_eSlingshotState == 2) {
            m_fSlingshotIdleTimer += Asura_Timers::GetGameTimeSlice();
            if (m_fSlingshotIdleTimer > 10.0f)
                DetachSlingshot(false);
        }
    }
}

// As Bartman the cape plays the same animation as Bart, or its fall pose while falling fast.
Asura_AnimationController_Animation *Simp_ClientEntity_Bart::PlayAnim(unsigned int uAnimID, unsigned int uFlags,
    float fTweenTime, bool bUsingActualHashID, unsigned int uPriority, bool bForceStart, bool bPrimary,
    float fTweenOutTime, bool bAnimatedTween, float fStartTime, float fEndTime, float fAnimDuration,
    bool bAllowMultipleInstances)
{
    Asura_AnimationController_Animation *pxRetAnim = Simp_ClientEntity_Actor::PlayAnim(uAnimID, uFlags, fTweenTime,
        bUsingActualHashID, uPriority, bForceStart, bPrimary, fTweenOutTime, bAnimatedTween, fStartTime, fEndTime,
        fAnimDuration, false);

    if (!IsBartman(this))
        return pxRetAnim;
    if (bUsingActualHashID) {
        uAnimID = 0;
        bUsingActualHashID = false;
    }
    Asura_Animation *pxDefaultAnim = m_pxCapeAnimation;
    if (!pxDefaultAnim)
        return pxRetAnim;
    if (!m_pxAnimTable)
        return pxRetAnim;
    {
        {
            if (m_fMaxCapeFallSpeed < -0.01f) {
                switch (uAnimID) {
                case 0:
                case 1:
                case 2:
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                case 8:
                case 9:
                case 10:
                case 29:
                case 60:
                    uAnimID = 11;
                    break;
                case 18:
                    uAnimID = 11;
                    fTweenTime = 0.5f;
                    break;
                }
            }
            unsigned int uAnimHashID = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnimID, 1);
            if (!uAnimHashID)
                return pxRetAnim;
            {
                if (uAnimHashID == 3507)
                    return pxRetAnim;
                if (!Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHashID))
                    return pxRetAnim;
                if (!bUsingActualHashID)
                    AddAnimTableFlags(this, uAnimID, uFlags);
                uFlags &= ~0x1000000;
                if (!bAllowMultipleInstances) {
                    Asura_AnimationController_Animation *pxAnim =
                        pxDefaultAnim->GetControllerAnimationFromHash(m_uCapeAnimControllerHash);
                    if (pxAnim && uAnimHashID == pxAnim->m_uAnimationHash &&
                        pxAnim->m_eNewState != Asura_AnimationController_Animation::FINISHED && !pxAnim->IsFinished() &&
                        !((uFlags ^ pxAnim->m_uFlags) & 0x60000)) {
                        if (bForceStart)
                            pxDefaultAnim->DestroyController(uAnimHashID);
                        else
                            return pxRetAnim;
                    }
                }
                if (fTweenOutTime < 0.0f)
                    fTweenOutTime = bPrimary ? 0.0f : fTweenTime;
                Asura_AnimationBlend *pxBlend;
                if (fTweenTime == 0.0f && fTweenOutTime == 0.0f) {
                    pxBlend = new Asura_AnimationBlend(1.0f, false);
                } else {
                    if (bAnimatedTween)
                        pxBlend = new Asura_AnimationBlend_AnimatedTween(fTweenTime, fTweenOutTime, false);
                    else
                        pxBlend = new Asura_AnimationBlend_Tween(fTweenTime, fTweenOutTime, false);
                    uFlags |= 8;
                }
                Asura_AnimationController_Group *pxParentGroup = 0;
                if (bPrimary)
                    pxParentGroup = pxDefaultAnim->GetControllerGroupFromHash(GetMovementAnimationGroup());
                Asura_AnimationController_Animation *pxAnim = pxDefaultAnim->CreateControllerAnimation(
                    uAnimHashID, uFlags | 5, uPriority, uAnimHashID, pxBlend, pxParentGroup);
                if (pxAnim) {
                    if (fStartTime >= 0.0f)
                        pxAnim->SetParametricStartTime(fStartTime);
                    if (fEndTime >= 0.0f)
                        pxAnim->SetParametricEndTime(fEndTime);
                    if (fAnimDuration >= 0.0f)
                        pxAnim->SetDuration(fAnimDuration);
                    if (bPrimary)
                        m_uCapeAnimControllerHash = pxAnim->m_uControllerHash;
                    pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING);
                }
            }
        }
    }
    return pxRetAnim;
}

// With the slingshot out he aims at his target (turned a little further while firing on the move).
bool Simp_ClientEntity_Bart::GetAimEuler(Asura_Euler_3 &xEuler) const
{
    if (m_eSlingshotState) {
        xEuler.x = m_fTargetPitch;
        xEuler.y = m_fTargetAngle - m_fOrientY;
        if (m_eSlingshotState == 3 && m_fControlSpeed > 0.0f && m_pxMovementSystem->m_pxCurrentMove)
            xEuler.y += 0.7853982f;
        return true;
    }
    return Simp_ClientEntity_Actor::GetAimEuler(xEuler);
}

bool Simp_ClientEntity_Bart::PreventPosing() const
{
    if (m_eSlingshotState) {
        Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
        if (!pxMove || !IsPrimaryAnimMove(pxMove) || !pxMove->m_bPreventWeapon)
            return false;
    }
    return Simp_ClientEntity_Player::PreventPosing();
}

const Asura_Euler_3 &Simp_ClientEntity_Bart::GetPosingAimLimitsHigh() const
{
    return xSIMP_BART_POSE_AIM_LIMTS_HIGH;
}

const Asura_Euler_3 &Simp_ClientEntity_Bart::GetPosingAimLimitsLow() const
{
    return xSIMP_BART_POSE_AIM_LIMTS_LOW;
}

const Asura_Euler_3 &Simp_ClientEntity_Bart::GetPosingHeadLimitsHigh() const
{
    return xSIMP_BART_POSE_HEAD_LIMTS_HIGH;
}

const Asura_Euler_3 &Simp_ClientEntity_Bart::GetPosingHeadLimitsLow() const
{
    return xSIMP_BART_POSE_HEAD_LIMTS_LOW;
}

// Owner's grapple and glide buttons, then the slingshot: draw, then fire from idle (not while punching at a melee
// target). Alternate ammo makes him Bartman. Bart Wings: stick tilt, steered towards the next ring cloud for a moment
// after a flak hit. Then the player commands.
void Simp_ClientEntity_Bart::UpdateCommandData()
{
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    if (pxPlayer) {
        const Simp_Player_ControlData *pxControlData = pxPlayer->GetControlData();
        if (pxControlData) {
            m_bGrappleRequested = pxControlData->m_bBartGrapple;
            m_bGlideRequested = pxControlData->m_bBartGlide;

            Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
            if (pxMove && IsPrimaryAnimMove(pxMove) && pxMove->m_bPreventFire)
                m_fSlingshotCharge = 0.0f;

            bool bSlingShot = pxControlData->m_bSlingshot;
            if (bSlingShot && (pxControlData->m_bPunch || pxControlData->m_bPunch3) && m_uMeleeGuid != ASURA_GUID_UNREGISTERED)
                bSlingShot = false;
            if (bSlingShot) {
                if (IsAlternateAmmo(GetAmmoType())) {
                    pxMove = m_pxMovementSystem->m_pxCurrentMove;
                    if (!pxMove || !pxMove->m_bPreventWeapon)
                        RequestBartman();
                }
                if (!m_eSlingshotState) {
                    pxMove = m_pxMovementSystem->m_pxCurrentMove;
                    if (!pxMove || !IsPrimaryAnimMove(pxMove) || !pxMove->m_bPreventWeapon) {
                        if (pxMove && pxMove->m_uHash == 0x6bf41327)    // "Simp_Move_Melee_Idle"
                            m_pxMovementSystem->AbortCurrentMove(true);
                        AttachSlingshot();
                    }
                }
                if (m_eSlingshotState == 2) {
                    pxMove = m_pxMovementSystem->m_pxCurrentMove;
                    if (!pxMove || !IsPrimaryAnimMove(pxMove) || !pxMove->m_bPreventFire)
                        FireSlingshot();
                }
            }

            if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS) {
                if (m_fFlakHitTimer > 0.0f) {
                    m_fFlakHitTimer -= Asura_Timers::GetGameTimeSlice();
                    if (m_fFlakHitTimer < 0.0f)
                        m_fFlakHitTimer = 0.0f;
                    Asura_Vector_3 xBart = *GetCurrentPosition();
                    if (Simp_Bart_HUD::s_xNextRingGuid != 999) {
                        Simp_ClientEntity_BartRing *pxRing =
                            FindAttractorParent(Simp_ClientEntity_BartRing::s_xList, Simp_Bart_HUD::s_xNextRingGuid);
                        if (pxRing) {
                            if (m_fFlakHitTimer <= 0.5f) {
                                if (m_xBartWingsTiltDirection.x > pxControlData->m_xTiltDirection.x) {
                                    m_xBartWingsTiltDirection.x -= 3.0f * Asura_Timers::GetGameTimeSlice();
                                    if (m_xBartWingsTiltDirection.x < pxControlData->m_xTiltDirection.x)
                                        m_xBartWingsTiltDirection.x = pxControlData->m_xTiltDirection.x;
                                } else if (m_xBartWingsTiltDirection.x < pxControlData->m_xTiltDirection.x) {
                                    m_xBartWingsTiltDirection.x += 3.0f * Asura_Timers::GetGameTimeSlice();
                                    if (m_xBartWingsTiltDirection.x > pxControlData->m_xTiltDirection.x)
                                        m_xBartWingsTiltDirection.x = pxControlData->m_xTiltDirection.x;
                                }
                                if (m_xBartWingsTiltDirection.y > pxControlData->m_xTiltDirection.y) {
                                    m_xBartWingsTiltDirection.y -= 3.0f * Asura_Timers::GetGameTimeSlice();
                                    if (m_xBartWingsTiltDirection.y < pxControlData->m_xTiltDirection.y)
                                        m_xBartWingsTiltDirection.y = pxControlData->m_xTiltDirection.y;
                                } else if (m_xBartWingsTiltDirection.y < pxControlData->m_xTiltDirection.y) {
                                    m_xBartWingsTiltDirection.y += 3.0f * Asura_Timers::GetGameTimeSlice();
                                    if (m_xBartWingsTiltDirection.y > pxControlData->m_xTiltDirection.y)
                                        m_xBartWingsTiltDirection.y = pxControlData->m_xTiltDirection.y;
                                }
                            } else {
                                if (Asura_Maths::Abs(xBart.y - pxRing->GetPosition().y) > 1.0f) {
                                    if (xBart.y < pxRing->GetPosition().y)
                                        m_xBartWingsTiltDirection.y = 0.75f;
                                    else if (xBart.y > pxRing->GetPosition().y)
                                        m_xBartWingsTiltDirection.y = -0.75f;
                                } else {
                                    m_xBartWingsTiltDirection.y = 0.0f;
                                }
                                if (Asura_Maths::Abs(xBart.z - pxRing->GetPosition().z) > 1.0f) {
                                    if (xBart.z < pxRing->GetPosition().z)
                                        m_xBartWingsTiltDirection.x = 0.75f;
                                    else if (xBart.z > pxRing->GetPosition().z)
                                        m_xBartWingsTiltDirection.x = -0.75f;
                                } else {
                                    m_xBartWingsTiltDirection.x = 0.0f;
                                }
                            }
                        }
                    }
                } else {
                    m_xBartWingsTiltDirection.x = pxControlData->m_xTiltDirection.x;
                    m_xBartWingsTiltDirection.y = pxControlData->m_xTiltDirection.y;
                    m_bBartWingsSpeedBoost = pxControlData->m_bCharge;
                }
            }

            UpdatePlayerCommandData(false);

            if (bSlingShot) {
                if (m_bPlayerPunch1Requested || m_bPlayerPunch2Requested || m_bPlayerPunch3Requested) {
                    m_bPlayerPunch1Requested = false;
                    m_bPlayerPunch2Requested = false;
                    m_bPlayerPunch3Requested = false;
                }
            }
        }
    }
}

// Sends the projectile from just below his position, in his facing with the camera's pitch, with the damage for his
// slingshot level and ammo. Plays the fire animations and the effect at the slingshot.
void Simp_ClientEntity_Bart::FireSlingshot()
{
    Simp_Msg_FireProjectile *pxData;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
    if (pxMessage) {
        pxData = (Simp_Msg_FireProjectile *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_xPosition = *GetCurrentPosition();
            pxData->m_xPosition.y -= 1.0f;
            Asura_Matrix_3x3 xCameraOrientation = m_pxGameCamera->m_xFinalOrientation;
            Asura_Vector_3 xCamera(xCameraOrientation.e13, xCameraOrientation.e23, xCameraOrientation.e33);
            Asura_Vector_2 xHoriz(xCamera.x, xCamera.z);
            float fHorizMag = xHoriz.Magnitude();
            float fOrient = m_fOrientY;
            float fSin = sin(fOrient);
            float fCos = cos(fOrient);
            xCamera.x = fHorizMag * fSin;
            xCamera.z = fHorizMag * fCos;
            pxData->m_xDirection = xCamera;
            pxData->m_xDirection.y -= 0.1f;
            pxData->m_xDirection.Normalise();
            pxData->m_fSpeed = 60.0f;
            pxData->m_fPower = s_fSlingshotDamage;
            if (Simp_PlayerUpgrades::m_uBartSlingshotLevel > 1) {
                pxData->m_fPower = s_fWristRocketDamage;
                if (GetAmmoType() > 1)
                    pxData->m_fPower = s_fWristRocketSpecialDamage;
            } else {
                if (GetAmmoType() > 1)
                    pxData->m_fPower = s_fSlingshotSpecialDamage;
            }
            pxData->m_eType = GetAmmoType();
            pxData->m_uTarget = m_uTargetGuid;
        }
        Send(pxMessage, Guid);

        if (m_pxSlingshotAnimation) {
            if (m_pxSlingshotAnimation->GetControllerAnimationFromHash(0xaff1792))
                m_pxSlingshotAnimation->DestroyController(0xaff1792);
            Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                0xaff1792, 9, 16, 0xaff1792, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);
            if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING)) {
                m_eSlingshotState = 3;
                m_uSlingshotAnimHash = 0xaff1792;
                bool bStrafing = false;
                if (m_fControlSpeed > 0.0f && IsStrafing())
                    bStrafing = true;
                unsigned int uAnim = bStrafing ? 183 : 175;
                m_uSlingshotPlayerAnimHash = m_pxAnimTable->GetAnimID(GetCurrentAnimTablePage(), uAnim, 0);
                PlayAnim(uAnim, 0, 0.1f, false, 1, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                Asura_Vector_3 xPosition;
                Asura_Matrix_3x3 xOrientation;
                if (m_xShapeInstance.GetAnimation()->GetMarkerLocationFromHash(108498, &xPosition, &xOrientation, true,
                                                                               -1) == true)
                    Asura_PFX_Entity_Effect::Create(xPosition, xOrientation, 0xacbb0fa6, 0, 15);    // "Gen_Muzzleflash_E"
            }
        }
    }
}

void Simp_ClientEntity_Bart::MakeCommandMessageForServer()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_COMMAND, sizeof(Simp_ClientEntity_Bart_CommandMessage), 0, 0);
    if (pxMessage) {
        Simp_ClientEntity_Bart_CommandMessage *pxData = (Simp_ClientEntity_Bart_CommandMessage *)pxMessage->m_pData;
        if (pxData) {
            pxData->FillIn_BartCommand(this);
            Send(pxMessage, Guid);
        }
    }
}

// Turns Bart into Bartman for 30s (not while a cutscene has the camera). The server plays the change effect, the cape
// and belt get linked to his model, his texture changes (eyelids too) and the pad rumbles.
void Simp_ClientEntity_Bart::RequestBartman()
{
    if (!Asura_Render::s_bCutsceneHasCameraControl) {
        if (!IsBartman(this)) {
            Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX_WITH_ID, sizeof(Simp_MsgData_PlayPFXWithID),
                                                                Classification, 0);
            if (pxMsg) {
                Simp_MsgData_PlayPFXWithID *pxData = (Simp_MsgData_PlayPFXWithID *)pxMsg->GetData();
                pxData->m_uPFXEffectHash = 0x87649ce6;    // "Bart_Trans_BM_E"
                pxData->m_uMarkerHash = 0;
                pxData->m_bAttach = true;
                pxData->m_iID = 50070;
                pxMsg->From = Guid;
                Send(pxMsg, Guid);
            }

            Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
            unsigned int uCapeSkin = GetCapeSkinHash(this);
            m_pxCapeAnimation = new Asura_Animation(uCapeSkin);
            if (m_pxCapeAnimation) {
                if (Simp_PlayerUpgrades::m_uBartGlideLevel <= 1)
                    m_uCapePFXTemplate = 0x5b6df1bd;    // "Bartcape_pfx_E"
                else
                    m_uCapePFXTemplate = 0x5b96f630;    // "Bartcape_2_pfx_E"
                pxOwnerAnim->LinkAnimation(m_pxCapeAnimation, 0x2e7ad3, false, 50012);
                if (m_pxAnimTable) {
                    unsigned int uAnimHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 0, 1);
                    Asura_AnimationController_Animation *pxAnim = m_pxCapeAnimation->CreateControllerAnimation(
                        uAnimHash, 13, 16, uAnimHash, 0,
                        m_pxCapeAnimation->GetControllerGroupFromHash(GetMovementAnimationGroup()));
                    if (pxAnim) {
                        m_uCapeAnimControllerHash = pxAnim->m_uControllerHash;
                        pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING);
                    }
                }
            }

            bool bAlternate = IsAlternateSkin(this);
            m_pxBeltAnimation = new Asura_Animation(bAlternate ? 0x8b6e652e : 0x5b9a2691);    // "Batman_GI_Belt", "bartman_belt"
            if (m_pxBeltAnimation)
                pxOwnerAnim->LinkAnimation(m_pxBeltAnimation, 0x2e150b, false, 50013);

            int iBartmanTexID = Asura_Texture_Management::GetIndexFromHashID(bAlternate ? 0x0de2cc2d : 0x9c920c21);    // "/characters/bart_gi/bartman_gi"; "/characters/bart_gi/bartman_gi.tga", "/characters/bart/bartman.tga"
            if (iBartmanTexID != -1)
                pxOwnerAnim->SetAnimTexID(iBartmanTexID);
            CopyTexIDToEyelid(pxOwnerAnim, 0x27a109e9, 50000, 50002, 50006, 50004);    // "l_eyelid"
            CopyTexIDToEyelid(pxOwnerAnim, 0x96e81723, 50001, 50003, 50007, 50005);    // "r_eyelid"

            Simp_Rumble_System::PlayRumble(SimpRumbleEffect(1), Guid);
        }
        m_fBartmanRemainingTime = 30.0f;
    }
}

// Ends Bartman. Server plays the change effect, the cape and belt go, and his texture goes back.
void Simp_ClientEntity_Bart::DismissBartman()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX_WITH_ID, sizeof(Simp_MsgData_PlayPFXWithID), Classification, 0);
    if (pxMsg) {
        Simp_MsgData_PlayPFXWithID *pxData = (Simp_MsgData_PlayPFXWithID *)pxMsg->GetData();
        pxData->m_uPFXEffectHash = 0x4010c89c;    // "Bart_Trans_Bart_E"
        pxData->m_uMarkerHash = 0;
        pxData->m_bAttach = true;
        pxData->m_iID = 50071;
        pxMsg->From = Guid;
        Send(pxMsg, Guid);
    }

    Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
    if (m_pxCapeAnimation) {
        pxOwnerAnim->UnlinkAnimation(m_pxCapeAnimation);
        delete m_pxCapeAnimation;
        m_pxCapeAnimation = 0;
    }
    if (m_pxBeltAnimation) {
        pxOwnerAnim->UnlinkAnimation(m_pxBeltAnimation);
        delete m_pxBeltAnimation;
        m_pxBeltAnimation = 0;
    }
    m_uCapePFXTemplate = 0;

    pxOwnerAnim->SetAnimTexID(-1);
    CopyTexIDToEyelid(pxOwnerAnim, 0x27a109e9, 50000, 50002, 50006, 50004);    // "l_eyelid"
    CopyTexIDToEyelid(pxOwnerAnim, 0x96e81723, 50001, 50003, 50007, 50005);    // "r_eyelid"

    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x991306ef, false);    // "code_bart_cape_off"
    if (pxEvent)
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);

    m_fBartmanRemainingTime = 0.0f;
}

// Forces (or stops forcing) the cape's second version. Swaps the cape's skin straight away while Bartman.
void Simp_ClientEntity_Bart::SetForceUseV2Cape(bool bForce)
{
    m_bForceUseV2Cape = bForce;
    if (IsBartman(this)) {
        Asura_Animation *pxCape = m_pxCapeAnimation;
        if (pxCape) {
            unsigned int uSkin = GetCapeSkinHash(this);
            if (uSkin != pxCape->GetSkinHashID())
                pxCape->SetSkin(uSkin, false);
        }
    }
}

// Allows (or stops allowing) the cape's second version. Swaps the cape's skin straight away while Bartman.
void Simp_ClientEntity_Bart::SetAllowUseV2Cape(bool bAllow)
{
    m_bAllowUseV2Cape = bAllow;
    if (IsBartman(this)) {
        Asura_Animation *pxCape = m_pxCapeAnimation;
        if (pxCape) {
            unsigned int uSkin = GetCapeSkinHash(this);
            if (uSkin != pxCape->GetSkinHashID())
                pxCape->SetSkin(uSkin, false);
        }
    }
}

// Links the wire grab object to his hand the first time, then shows or removes its sparks.
void Simp_ClientEntity_Bart::RequestWireGrab(bool bDisplaySparks)
{
    m_bRemoveWireGrabRequested = false;
    Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
    if (!m_bHasWireGrabObjectOut) {
        if (pxOwnerAnim) {
            m_pxWireGrabObjectAnimation = new Asura_Animation(0x25fe639c);    // "controller"
            if (m_pxWireGrabObjectAnimation)
                pxOwnerAnim->LinkAnimation(m_pxWireGrabObjectAnimation, 0x25fe639c, false, 50014);    // "controller"
        }
        m_bHasWireGrabObjectOut = true;
    }
    if (m_bHasWireGrabObjectOut) {
        Asura_AnimationAttachment *pxAttachment = pxOwnerAnim->GetAttachmentByID(50053);
        if (bDisplaySparks) {
            if (!pxAttachment) {
                Asura_AnimationAttachment_PFX *pxSparks = new Asura_AnimationAttachment_PFX(0xbc9ad09b, (unsigned short)128);    // "Gen_Wiregrab_sparks_E"
                if (pxSparks->LinkAttachment(pxOwnerAnim, 0x25fe639c, true))    // "controller"
                    pxSparks->SetID(50053);
            }
        } else if (pxAttachment) {
            pxAttachment->UnlinkAttachment();
        }
    }
}

// The wire grab object goes at the next update.
void Simp_ClientEntity_Bart::DismissWireGrab()
{
    m_bRemoveWireGrabRequested = true;
}

#pragma auto_inline off
void Simp_ClientEntity_Bart::RemoveWiregrab()
{
    if (m_bHasWireGrabObjectOut) {
        Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
        if (pxOwnerAnim) {
            if (m_pxWireGrabObjectAnimation) {
                pxOwnerAnim->UnlinkAnimation(m_pxWireGrabObjectAnimation);
                delete m_pxWireGrabObjectAnimation;
                m_pxWireGrabObjectAnimation = 0;
            }
            Asura_AnimationAttachment *pxAttachment = pxOwnerAnim->GetAttachmentByID(50053);
            if (pxAttachment)
                pxAttachment->UnlinkAttachment();
        }
        m_bHasWireGrabObjectOut = false;
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf50603ae, false);    // "char_bart_wiregrab_release"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
    }
}

#pragma auto_inline reset

// Bartman runs out, or ends when a cutscene takes the camera. In Bart Wings he's always Bartman.
void Simp_ClientEntity_Bart::Update()
{
    Simp_ClientEntity_Player::Update();

    UpdateBartFireSlingshotSound(false);

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS) {
        if (!IsBartman(this))
            RequestBartman();
    } else if (IsBartman(this)) {
        m_fBartmanRemainingTime -= Asura_Timers::GetGameTimeSlice();
        if (m_fBartmanRemainingTime <= 0.0f || Asura_Render::s_bCutsceneHasCameraControl) {
            m_fBartmanRemainingTime = 0.0f;
            DismissBartman();
        }
    }

    UpdateGrappleAttractors();
    UpdateBartmanCapePFX();

    if (m_bRemoveWireGrabRequested)
        RemoveWiregrab();
}

// The grapple beam runs from his grapple marker to the target, reaching it over its first fifth of a second.
static inline void UpdateGrappleBeamPositions(Simp_ClientEntity_Bart *pxBart, Asura_Beam *pxBeam)
{
    Asura_Vector_3 xPosition;
    if (pxBart->m_xShapeInstance.GetMarkerLocationFromHash(0x10b5d14f, &xPosition, 0, true, -1)) {    // "grapple"
        Asura_Vector_3 xTarget = pxBart->m_xGrappleTarget;
        if (pxBart->m_fGrappleLifetime < 0.2f)
            xTarget = xPosition + (xTarget - xPosition) * (5.0f * pxBart->m_fGrappleLifetime);
        pxBeam->SetPositions(xPosition, xTarget);
    }
}

// Bart, then the grapple beam if he has one (a beam that's gone is forgotten).
void Simp_ClientEntity_Bart::Render()
{
    Simp_ClientEntity_Player::Render();

    if (m_uGrappleBeamID) {
        Asura_Beam *pxBeam = Asura_Beam_System::GetBeamByID(m_uGrappleBeamID);
        if (!pxBeam) {
            m_uGrappleBeamID = 0;
        } else {
            m_fGrappleLifetime += Asura_Timers::GetGameTimeSlice();
            UpdateGrappleBeamPositions(this, pxBeam);
        }
    }
}

// Gathers the grapple attractors within 35m when he's moved 5m or after a second. Then picks the closest one 5-30m
// in front of him that a line from his feet reaches unblocked.
void Simp_ClientEntity_Bart::UpdateGrappleAttractors()
{
    const Asura_Vector_3 *xCurrentPos = GetCurrentPosition();
    Asura_Vector_3 xMovement = *xCurrentPos - m_xLastGrappleAttractorCachePoint;
    m_fGrappleAttractorCacheTimer += Asura_Timers::GetGameTimeSlice();
    if (Asura_Maths::Abs(xMovement.x) > 5.0f || Asura_Maths::Abs(xMovement.y) > 5.0f ||
        Asura_Maths::Abs(xMovement.z) > 5.0f || m_fGrappleAttractorCacheTimer > 1.0f) {
        m_xLastGrappleAttractorCachePoint = *xCurrentPos;
        Asura_Bounding_Box xBB;
        xBB.SetToPoint(*xCurrentPos);
        xBB.Grow(35.0f);
        m_uNumGrappleAttractors = 0;
        Asura_Attractor_System::s_pxInstance->CollectAttractors(xBB, _GrappleAttractor_Callback, this);
        m_fGrappleAttractorCacheTimer = 0.0f;
    }

    m_uBestGrappleAttractorID = 0;
    float fClosestDistance = 1.0e30f;
    for (unsigned int uAttractor = 0; uAttractor < m_uNumGrappleAttractors; ++uAttractor) {
        unsigned int uAttractorID = m_auGrappleAttractorIDs[uAttractor];
        const Asura_Attractor_Compiled *pxAttractor = FindGrappleAttractor(uAttractorID);
        if (pxAttractor) {
            unsigned int uNode = 0;
            const Asura_Vector_3 &xAttractorPos = pxAttractor->m_axNodes[uNode].m_xPosition;
            Asura_Vector_3 xDiff = xAttractorPos - *xCurrentPos;
            float fDistSquared = xDiff.MagnitudeSquared();
            if (fDistSquared > 900.0f || fDistSquared < 25.0f)
                continue;
            {
                float fDist = xDiff.Normalise();
                const Asura_Matrix_3x3 *xOrientation = GetCurrentOrientation();
                Asura_Vector_3 xPlayerDir(xOrientation->e13, xOrientation->e23, xOrientation->e33);
                float fDotProd = xDiff * xPlayerDir;
                if (fDotProd < 0.5f)
                    continue;
                {
                    Asura_Vector_3 xStartPoint(xCurrentPos->x, xCurrentPos->y - GetHeight(), xCurrentPos->z);
                    Asura_Vector_3 xTargetDirection = xAttractorPos - xStartPoint;
                    xTargetDirection.Normalise();
                    Asura_LOS_InputData xInputData;
                    xInputData.Initialise(xStartPoint, xTargetDirection, Guid, fDist - 0.5f, false, 4);
                    Asura_LOS_OutputData *pxOutputData = Asura_LOS::TestAgainstEverything(&xInputData);
                    bool bHit = false;
                    if (pxOutputData->m_bHitEnvironment || pxOutputData->m_uHitEntity)
                        bHit = true;
                    Asura_RGBA xRed(0xffff0000);
                    Asura_RGBA xGreen(0xff00ff00);
                    DebugLine(xStartPoint, xStartPoint + xTargetDirection * pxOutputData->m_fDistanceToIntersection,
                              bHit ? xRed : xGreen, 0.0f, 0);
                    if (!bHit && fDist < fClosestDistance) {
                        fClosestDistance = fDist;
                        m_uBestGrappleAttractorID = uAttractorID;
                        m_uGrappleAttractorNode = uNode;
                    }
                }
            }
        }
    }
}

// Keeps every grapple attractor the collection finds.
inline void Simp_ClientEntity_Bart::_GrappleAttractor_Callback(void *pData, const Asura_Attractor_Compiled *const pxAttractor)
{
    if (pxAttractor->m_xType == 0x10b5d14f) {    // "grapple"
        Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)pData;
        pxBart->m_auGrappleAttractorIDs[pxBart->m_uNumGrappleAttractors] = pxAttractor->m_uID;
        pxBart->m_uNumGrappleAttractors++;
    }
}

inline float Simp_ClientEntity_Bart::GetHeight() const
{
    return 0.8f;
}

// Links the slingshot (or the wrist rocket) to his hand and plays its draw. Standing still, he plays his own draw.
void Simp_ClientEntity_Bart::AttachSlingshot()
{
    if (!m_pxSlingshotAnimation) {
        m_eSlingshotState = 1;
        unsigned int uLevel = Simp_PlayerUpgrades::m_uBartSlingshotLevel;
        m_pxSlingshotAnimation = new Asura_Animation(uLevel > 1 ? 0x7757bc56 : 0xe1c17d63);    // "Slingshot_2", "slingshot"; "slingshot_2"
        if (m_pxSlingshotAnimation) {
            m_xShapeInstance.GetAnimation()->LinkAnimation(m_pxSlingshotAnimation, 0xd0cdc21c, false, 50011);    // "weapon"
            Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                0xafe4ea0, 9, 16, 0xafe4ea0, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);
            if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
                m_uSlingshotAnimHash = 0xafe4ea0;
        }
        if (m_fControlSpeed <= 0.9f && m_xShapeInstance.GetAnimation()) {
            if (!m_pxMovementSystem || !m_pxMovementSystem->m_pxCurrentMove ||
                !IsPrimaryAnimMove(m_pxMovementSystem->m_pxCurrentMove)) {
                m_uFidgetHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 174, 0);
                if (m_uFidgetHash && m_uFidgetHash != 3507)
                    PlayAnim(174, 0, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
        }
    }
}

// Unlinks the slingshot at once, or plays its put-away (and his own while standing still).
void Simp_ClientEntity_Bart::DetachSlingshot(bool bInstant)
{
    if (bInstant) {
        if (m_eSlingshotState) {
            Asura_Animation *pxAnim = m_pxSlingshotAnimation;
            m_eSlingshotState = 0;
            if (pxAnim) {
                m_xShapeInstance.GetAnimation()->UnlinkAnimation(pxAnim);
                delete m_pxSlingshotAnimation;
                m_pxSlingshotAnimation = 0;
            }
        }
    } else if (m_pxSlingshotAnimation) {
        if (m_eSlingshotState != 4) {
            m_eSlingshotState = 4;
            Asura_AnimationController_Animation *pxAnim = m_pxSlingshotAnimation->CreateControllerAnimation(
                0x16aa89b3, 9, 16, 0x16aa89b3, new Asura_AnimationBlend_AnimatedTween(0.2f, false), 0);    // "Slingshot_conceal"
            if (pxAnim && pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING))
                m_uSlingshotAnimHash = 0x16aa89b3;    // "Slingshot_conceal"
        }
        if (m_fControlSpeed <= 0.9f && m_xShapeInstance.GetAnimation()) {
            if (!m_pxMovementSystem || !m_pxMovementSystem->m_pxCurrentMove ||
                !IsPrimaryAnimMove(m_pxMovementSystem->m_pxCurrentMove)) {
                m_uFidgetHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 176, 0);
                if (m_uFidgetHash && m_uFidgetHash != 3507)
                    PlayAnim(176, 0, 0.1f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
        }
    }
}

void Simp_ClientEntity_Bart::SetAmmoCount(unsigned int uCount, SIMP_PROJECTILE eProjectile)
{
    m_auAmmoCounts[eProjectile] = uCount;
}

// Count for one of his ammo types; 0xffff for the rest.
unsigned int Simp_ClientEntity_Bart::GetAmmoCount(SIMP_PROJECTILE eProjectile) const
{
    if (eProjectile < SIMP_PROJECTILE_EGG || eProjectile > SIMP_PROJECTILE_HALO)
        return 0xffff;
    return m_auAmmoCounts[eProjectile];
}

// Last ammo type he has rounds of. Otherwise the console's choice, or the default for his slingshot level.
SIMP_PROJECTILE Simp_ClientEntity_Bart::GetAmmoType() const
{
    SIMP_PROJECTILE eType = (SIMP_PROJECTILE)s_iAmmoType;
    if (!eType && Simp_PlayerUpgrades::m_uBartSlingshotLevel > 1)
        eType = SIMP_PROJECTILE_STEELBALL;
    for (unsigned int u = 0; u < NUM_SIMP_PROJECTILES; ++u)
        if (m_auAmmoCounts[u])
            eType = (SIMP_PROJECTILE)u;
    return eType;
}

bool Simp_ClientEntity_Bart::IsAlternateAmmo(SIMP_PROJECTILE eProjectile)
{
    return (unsigned int)(eProjectile - SIMP_PROJECTILE_EGG) <= SIMP_PROJECTILE_GUMMI - SIMP_PROJECTILE_EGG;
}

// The contrail effects at the cape's markers on his model and on the cape.
void Simp_ClientEntity_Bart::AddBartmanPFXAttachments()
{
    Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
    if (!pxOwnerAnim || !m_pxCapeAnimation)
        return;
    for (unsigned int uAnim = 0; uAnim < 2; ++uAnim) {
        Asura_Animation *pxAnim = uAnim ? m_pxCapeAnimation : pxOwnerAnim;
        for (unsigned int uMarker = 0; uMarker < 2; ++uMarker) {
            Asura_AnimationAttachment_PFX *pxAttachment =
                new Asura_AnimationAttachment_PFX(m_uCapePFXTemplate, (unsigned short)0);
            if (pxAttachment->LinkAttachment(pxAnim, auContrailMarkerPoints[uMarker], true))
                pxAttachment->SetID(auContrailAttachIDs[uMarker]);
        }
    }
    m_bBartmanPFXActive = true;
}

void Simp_ClientEntity_Bart::RemoveBartmanPFXAttachments()
{
    Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
    if (!pxOwnerAnim || !m_pxCapeAnimation)
        return;
    for (unsigned int uAnim = 0; uAnim < 2; ++uAnim) {
        Asura_Animation *pxAnim = uAnim ? m_pxCapeAnimation : pxOwnerAnim;
        for (unsigned int uMarker = 0; uMarker < 2; ++uMarker) {
            Asura_AnimationAttachment *pxAttachment = pxAnim->GetAttachmentByID(auContrailAttachIDs[uMarker]);
            if (pxAttachment)
                pxAttachment->UnlinkAttachment();
        }
    }
    m_bBartmanPFXActive = false;
}

// Turns the contrails against his direction of travel.
void Simp_ClientEntity_Bart::UpdateBartmanCapePFX()
{
    if (!m_bBartmanPFXActive)
        return;
    Asura_Vector_3 xLinVelocity = Asura_Maths::ZeroVector3;
    if (m_pxDynamicObject) {
        xLinVelocity = m_pxDynamicObject->GetLinImpulse() * -1.0f;
        xLinVelocity.Normalise();
    }
    Asura_Matrix_3x3 xContrailOrientation = Asura_Maths::IdentityMatrix3x3;
    Asura_Maths::OrientationFromDirection(xContrailOrientation, xLinVelocity);
    Asura_Quat xQuaternion;
    xQuaternion.FromMatrix(xContrailOrientation);
    Asura_Animation *pxOwnerAnim = m_xShapeInstance.GetAnimation();
    if (!pxOwnerAnim || !m_pxCapeAnimation)
        return;
    for (unsigned int uAnim = 0; uAnim < 2; ++uAnim) {
        Asura_Animation *pxAnim = uAnim ? m_pxCapeAnimation : pxOwnerAnim;
        for (unsigned int uMarker = 0; uMarker < 2; ++uMarker) {
            Asura_AnimationAttachment *pxAttachment = pxAnim->GetAttachmentByID(auContrailAttachIDs[uMarker]);
            if (pxAttachment)
                pxAttachment->SetWorldRelativeOrientation(xQuaternion);
        }
    }
}

void Simp_ClientEntity_Bart::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Player.Bart.AmmoType", &s_iAmmoType, 0, NUM_SIMP_PROJECTILES - 1,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.Bart.SlingshotDamage", &s_fSlingshotDamage, 0.0f, 999.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.Bart.SlingshotDamageL2", &s_fWristRocketDamage, 0.0f, 999.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.Bart.SpecialAmmoDamage", &s_fSlingshotSpecialDamage, 0.0f, 999.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.Bart.SpecialAmmoDamageL2", &s_fWristRocketSpecialDamage, 0.0f, 999.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
}

// Starts the grapple beam from his grapple marker (or retargets the beam he already has).
void Simp_ClientEntity_Bart::CreateGrappleBeam(const Asura_Vector_3 &xGrappleTarget)
{
    if (m_uGrappleBeamID) {
        m_xGrappleTarget = xGrappleTarget;
        m_fGrappleLifetime = 0.0f;
    } else {
        Asura_Vector_3 xPosition;
        if (m_xShapeInstance.GetMarkerLocationFromHash(0x10b5d14f, &xPosition, 0, true, -1)) {    // "grapple"
            Asura_Beam *pxNewBeam = Asura_Beam_System::CreateBeam(xPosition, xGrappleTarget, g_xGrappleBeamTemplate);
            if (pxNewBeam) {
                pxNewBeam->m_eTranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
                m_uGrappleBeamID = pxNewBeam->m_uID;
                m_xGrappleTarget = xGrappleTarget;
                m_fGrappleLifetime = 0.0f;
            }
        }
    }
}

void Simp_ClientEntity_Bart::DestroyGrappleBeam()
{
    if (m_uGrappleBeamID) {
        Asura_Beam_System::DeallocateBeam(m_uGrappleBeamID);
        m_uGrappleBeamID = 0;
    }
}

// Radial attack particle effect at his belt marker.
void Simp_ClientEntity_Bart::FireRadialPFX()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
    if (pxAnimation) {
        Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(0x6d33bd7b, (unsigned short)128);    // "Bartattack_radial_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 0x2e150b, true))
            pxAttachment->SetID(50059);
    }
}

// Hiding him ends Bartman and puts the slingshot away.
void Simp_ClientEntity_Bart::OnVisibilityChanged()
{
    if (IsInvisible()) {
        if (IsBartman(this))
            DismissBartman();
        DetachSlingshot(true);
    }
    Simp_ClientEntity_Player::OnVisibilityChanged();
}

bool Simp_ClientEntity_Bart::CanGlide()
{
    return m_bCanGlide;
}

void Simp_ClientEntity_Bart::SetCanGlide(bool bCanGlide)
{
    m_bCanGlide = bCanGlide;
}

unsigned int Simp_ClientEntity_Bart::GetImmunityPFX()
{
    return 0x4a7f5643;    // "Gen_InvincibilityS_E"
}
