// Client Homer. On foot, or rolling as the Homerball (plain, or on fire after a boost). Rolling: stick builds speed
// against his calories, a charge launches him forward and damages what he hits, a slam from the air drives him into
// the floor. Also the Helium Homer form and Gummi Homer (hops, shoots, blasts). Heartburn: ball follows a cutscene
// track, with boost and fire trail effects. Sends the server ball state changes, slams and charges; Homerball roll
// sound loops, volume by speed.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_SpecialFX.h"

// Outline and darken colours for the special effects.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Simp_ClientEntity_Homer.h"
#include "Simp_Homer_Message.h"
#include "Simp_Homer_Homerball.h"
#include "Simp_ServerEntity_Homer.h"
#include "Asura_TextureManagement.h"
#include "Simp_Player.h"
#include "Simp_Player_ControlData.h"
#include "Simp_Moves.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_HUD_System.h"
#include "Simp_Generic_HUD.h"
#include "Simp_ThoughtBubble.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Settings.h"
#include "Simp_Rumble_System.h"
#include "Simp_Dynamic_Extents.h"
#include "Asura_Dynamic_Extents.h"
#include "Simp_Physics.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_RigidBody.h"
#include "Simp_PhysicalObject_Message.h"
#include "Asura_Physics.h"
#include "Asura_LOS.h"
#include "Simp_LOS.h"
#include "Simp_Damage_System.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Vector_2.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_GameCamera.h"
#include "Simp_PFX_Effect.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_Animation_System.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_AnimTable_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Collision_Object.h"
#include "Asura_Cutscene_Track.h"
#include "Asura_Camera.h"
#include "Asura_Timers.h"
#include "Asura_Render.h"
#include "Asura_CommandConsole.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "MSL_math.h"
#include "Asura_Maths.h"
#include "Asura_Hash.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Cutscene.h"
#include "Simp_Game_Core.h"
#include "Simp_ServerEntity_Updraft.h"
#include "Asura_Physics.h"
#include "Asura_Vector_2.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_AVector3.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_Projectile_Enums.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// A quarter turn, the bound on Gummi Homer's turn input.
namespace Asura_Maths {
    const float Deg90 = 1.57079632679f;
}

// Homer list uses a specialised ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_Homer>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Homer> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Homer>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

// Sets the orientation from Euler angles.
inline void Asura_Physics_Object::SetOrientationFromEuler(const Asura_Euler_3 &xEuler)
{
    Asura_Matrix_3x3 xOrientation;
    xEuler.ToMatrix(xOrientation);
    SetOrientation(xOrientation);
}

// Skin's name hash, or 0 w/o a skin.
inline unsigned int Asura_Animation::GetSkinHashID() const
{
    return Skin ? Skin->m_uNameHashID : 0;
}

// Animation with the given hash; searches the parent trees too.
inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

// Aligned matrix from a plain one.
inline Asura_AMatrix3x3::Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix)
{
    m_xCol1 = Asura_AVector3(xMatrix.e11, xMatrix.e21, xMatrix.e31);
    m_xCol2 = Asura_AVector3(xMatrix.e12, xMatrix.e22, xMatrix.e32);
    m_xCol3 = Asura_AVector3(xMatrix.e13, xMatrix.e23, xMatrix.e33);
}

// The magnitude of an integer.
static inline int abs(int iValue) { return iValue < 0 ? -iValue : iValue; }

// Destroys an effect by its handle and forgets the handle.
static inline void StopEffect(unsigned int &uEffect)
{
    if (uEffect) {
        Asura_PFX_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEffect(uEffect);
        if (pxEffect) {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
            uEffect = 0;
        }
    }
}

// Gummi Homer's speed, acceleration, braking and turn speed, plus the pitch and angle of his shots and their calorie
// costs.
static float dbg_fSimp_Gummi_Speed = 8.0f;
static float dbg_fSimp_Gummi_Acceleration = 8.0f;
static float dbg_fSimp_Gummi_Braking = 20.0f;
static float dbg_fSimp_Gummi_TurnSpeed = 10.0f;
static float dbg_fSimp_Homer_GummiPitch = 0.17f;
static float dbg_fSimp_Homer_GummiAngle = 0.35f;
static float dbg_fSimp_Homer_GummiShotCost = 50.0f;
static float dbg_fSimp_Homer_GummiBlastCost = 100.0f;

// Slam damage radius and downward speed.
static float dbg_fSlamDamageRadius = 2.4f;
static float dbg_fSlamVelocity = 50.0f;

// Homerball top speed and acceleration per speed setting (index 0 unused).
struct HomerballSpeedSettings {
    HomerballSpeedSettings(float fMaxSpeed, float fFullAccelerationSpeed, float fMinAccelerationSpeed)
    {
        m_fHomerballMaxSpeed = fMaxSpeed;
        m_fHomerballMaxSpeedSquared = fMaxSpeed * fMaxSpeed;
        m_fHomerballMaxSpeedForFullAccelerationSquared = fFullAccelerationSpeed * fFullAccelerationSpeed;
        m_fHomerballMinSpeedForMinAccelerationSquared = fMinAccelerationSpeed * fMinAccelerationSpeed;
    }
    float m_fHomerballMaxSpeed;
    float m_fHomerballMaxSpeedSquared;
    float m_fHomerballMaxSpeedForFullAccelerationSquared;
    float m_fHomerballMinSpeedForMinAccelerationSquared;
};
static HomerballSpeedSettings s_axSpeedSettings[4] = {
    HomerballSpeedSettings(0.0f, 0.0f, 0.0f),
    HomerballSpeedSettings(4.0f, 2.0f, 3.0f),
    HomerballSpeedSettings(8.0f, 4.0f, 7.0f),
    HomerballSpeedSettings(40.0f, 11.0f, 30.0f),
};

// Charge damage radius.
static float dbg_fChargeDamageRadius = 1.0f;

// True if the Homerball steers by the remote's tilt.
static bool dbg_bUseTilt;

// Heartburn settings: the ball's top speed factor, gravity scale, acceleration, the slowest speed it gets steered at,
// and whether its own dynamics are used.
static float dbg_fMaxSpeedFactor_HomerBowling = 1.8f;
static float dbg_fBallGravityScale_HomerBowling = 3.5f;
static float dbg_fHomerballMaxAcceleration_HomerBowling = 70.0f;
static float dbg_fMinControlSpeed_HomerBowling = 0.1f;
static bool dbg_bEnableHomerBowlingDynamics = true;

// Heartburn's boost, fire trail and fire boost effects.
static unsigned int uHOMER_BOOST_PFX_TEMPLATE = Asura_GetHashID("HeartBurn_Boost_Effect_01_E");
static unsigned int uHOMER_FIRETRAIL_PFX_TEMPLATE = Asura_GetHashID("Wii_Fire_Trail_01_E");
static unsigned int uHOMER_FIREBOOST_PFX_TEMPLATE = Asura_GetHashID("Wii_Fire_Boost_01_E");

// True if Homer is in a ball form: the Homerball (plain or fire) or Helium Homer.
inline bool Simp_ClientEntity_Homer::IsBallForm() const
{
    SIMP_HOMER_STATE eState = m_eBallState;
    bool bBall = false;
    if (eState == SIMP_HOMER_FAT_BALL || eState == SIMP_HOMER_FIRE_BALL || m_eBallState == SIMP_HOMER_HELIUM_BALL)
        bBall = true;
    return bBall;
}

// Whether a charge (or slam) is requested.
static inline bool IsChargeRequested(const Simp_ClientEntity_Homer *pxHomer) { return pxHomer->m_bChargeRequested; }

// Every client Homer.
Asura_Hashed_List<Simp_ClientEntity_Homer> Simp_ClientEntity_Homer::s_xList;

// The Homerball's looping roll sound.
const Asura_Sound_Event *Simp_ClientEntity_Homer::m_pxHomerballRollSoundLoop;

// Forgets what the Homerball has hit, so a new charge or slam can hit everything again.
inline void Simp_ClientEntity_Homer::ResetHomerballHits()
{
    for (unsigned int u = 0; u < 8; u++) {
        m_auHomerballHitGuids[u] = 999;
        m_afHomerballHitTimes[u] = 0.0f;
    }
}

Simp_ClientEntity_Homer::Simp_ClientEntity_Homer()
    : m_uHomerFlags(0), m_fChargeLaunchGraceTimer(0.0f), m_eBallState(SIMP_HOMER_ON_FOOT),
      m_eLastBallState(SIMP_HOMER_ON_FOOT), m_pxDeferredMovementMessage(0), m_uHomerballRollSoundLoopHandle(-1),
      m_fHomerballRollSoundLoopUpdateTimer(0.0f), m_fHomerballRollSoundLoopVolume(0.0f),
      m_fHomerballPreviousSpeedSquared(0.0f), m_fSlamSquishCoefficient(0.0f), m_fHomerCalories(0.0f), m_fHelium(0.0f),
      m_fGummi(0.0f), m_fGummiSpeed(0.0f), m_fHeliumBumpSoundTimer(0.0f), m_fGummiAimPitch(0.0f),
      m_fGummiAimYaw(0.0f), m_iHomerballToggleControl(1), m_iHomerballSpeedControl(2),
      m_iHomerballCalorieControl(1), m_pxHomerBall(0), m_xPrevPosition(Asura_Maths::ZeroVector3),
      m_xPendingImpulse(Asura_Maths::ZeroVector3), m_fChargeEulerY(0.0f), m_fChargeTimer(-0.2f),
      m_fSlamSquishTimer(-0.12f), m_fAirborneTimer(0.0f), m_pxHeliumBall(0), m_pxHeliumAnimTable(0),
      m_pxGummiAnimTable(0), m_uHeliumOneShotAnim(0), m_fTimeOffFloor(0.0f), m_fBowlingTrackTime(0.0f),
      m_pxBowlingTrack(0), m_bInitialisedTrack(false), m_uBoostEffectID(0), m_uFireTrailEffectID(0),
      m_uFireBoostEffectID(0)
{
    Classification = SIMP_ENTITYCLASS_HOMER;

    m_pxMovementSystem = new Simp_Movement_System(this);

    SetupDefaultMoves();

    // The jump and flinch moves get Homer's sound events.
    Simp_Move_StartJump *pxStartJumpMove = (Simp_Move_StartJump *)m_pxMovementSystem->GetMove(0x1b5b7f1a);
    Simp_Move_InAirJump *pxInAirJumpMove = (Simp_Move_InAirJump *)m_pxMovementSystem->GetMove(0xd1f04f3d);
    Simp_Move_LightFlinch *pxLightFlinch = (Simp_Move_LightFlinch *)m_pxMovementSystem->GetMove(0xc6b8b83e);    // "Simp_Move_LightFlinch"
    Simp_Move_MediumFlinch *pxMediumFlinch = (Simp_Move_MediumFlinch *)m_pxMovementSystem->GetMove(0x4bfd272d);    // "Simp_Move_MediumFlinch"
    Simp_Move_HeavyFlinch *pxHeavyFlinch = (Simp_Move_HeavyFlinch *)m_pxMovementSystem->GetMove(0xdf352b2f);    // "Simp_Move_HeavyFlinch"

    pxStartJumpMove->m_pxSoundEvent =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d54570c, false);    // "code_homer_jump"
    pxInAirJumpMove->m_pxSoundEvent =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf686d73f, false);    // "code_homer_in_air_jump"
    pxLightFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d56c5b4, false);    // "code_homer_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d56c5b4, false);    // "code_homer_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x8d56c5b4, false);    // "code_homer_pain"

    m_pxHomerballRollSoundLoop = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe9feb7c7, false);    // "code_homerball_roll_loop"
    m_uHomerballRollSoundLoopHandle = -1;

    m_pxHeliumAnimTable = Asura_AnimTable_System::s_xHandler.m_xLoadedTables.GetDataByHash(0xcc89959e, true);    // "homer_Helium"
    m_pxGummiAnimTable = Asura_AnimTable_System::s_xHandler.m_xLoadedTables.GetDataByHash(0xbc3fb34f, true);    // "homer_gummi"

    for (unsigned int u = 0; u < 6; u++)
        m_apxHeliumBallAttaches[u] = 0;

    ResetHomerballHits();

    s_xList.AddToList(this);

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD)
        m_pxHUD = 0;
    else
        m_pxHUD = Simp_HUD_System::RegisterHUD(this);

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING)
        m_uFireTrailEffectID = Asura_PFX_Entity_Effect::Create(GetPlayerPosition(), GetPlayerOrientation(),
                                                                  uHOMER_FIRETRAIL_PFX_TEMPLATE, 0, 15);
}

// Out of a ball (or Gummi Homer) he uses the player's physics. As the Homerball he's a rolling ball (Helium Homer's
// is held to the vertical); as Gummi Homer, a sliding body on the gummi box.
void Simp_ClientEntity_Homer::UseExternalControlObject(bool bUse)
{
    if (!bUse && IsInBall()) {
        SetPhysicsObjectType(2, false);
        if (IsHeliumBall()) {
            SetPhysicsObjectAxisConstraint(1);
            SetCollisionObject(8);
        } else {
            SetPhysicsObjectAxisConstraint(0);
            SetCollisionObject(1);
        }
        m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERE);
        m_pxDynamicObject->SetFriction(0.5f);
        m_pxDynamicObject->SetGravityScale(2.0f);
    } else if (!bUse && IsGummi()) {
        SetPhysicsObjectType(1, false);
        SetPhysicsObjectAxisConstraint(1);
        SetCollisionObject(10);
        m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERESTACK);
        m_pxDynamicObject->SetFriction(0.0f);
    } else {
        Simp_ClientEntity_Player::UseExternalControlObject(bUse);
    }
    m_pxDynamicObject->SetInvMass(0.3f);
}

Simp_ClientEntity_Homer::~Simp_ClientEntity_Homer()
{
    s_xList.RemoveFromList(this);

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING) {
        StopEffect(m_uBoostEffectID);
        StopEffect(m_uFireTrailEffectID);
        StopEffect(m_uFireBoostEffectID);
    }

    Asura_Sound_Event_System::Stop(m_uHomerballRollSoundLoopHandle);

    if (m_pxHeliumBall) {
        m_pxHeliumBall->UnlinkAllAnimations(false);
        for (unsigned int u = 0; u < 6; u++)
            delete m_apxHeliumBallAttaches[u];
        delete m_pxHeliumBall;
    }

    delete m_pxHomerBall;

    if (m_pxDeferredMovementMessage) {
        Asura_Network::DestroyMessage(m_pxDeferredMovementMessage);
        m_pxDeferredMovementMessage = 0;
    }

    Simp_HUD_System::UnregisterHUD(m_pxHUD);
}

void Simp_ClientEntity_Homer::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Homer)->InitialiseFromUpdateMsg(pxMsg);
}

// The ball state comes with the creation message.
void Simp_ClientEntity_Homer::InitialiseFromUpdateMsg(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_Player::InitialiseFromUpdateMsg(pxMsg);
    m_eBallState = ((const Simp_Message_Homer_ClientUpdate *)pxMsg->m_pData)->m_eBallState;
    ChangeBallState(m_eBallState, true);
}

// The Homerball does Homerball damage, Gummi Homer gummi damage, and Homer on foot the player's.
unsigned int Simp_ClientEntity_Homer::GetTargettingDamageTypes() const
{
    if (IsFatBall())
        return 2;
    if (IsGummi())
        return 2048;
    return 1;
}

// In a ball (not Gummi Homer) only the physics object moves, its centre raised by its offset.
void Simp_ClientEntity_Homer::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    if (!IsInBall() || IsGummi()) {
        Simp_ClientEntity_Player::TeleportTo(xPosition, xOrientation);
    } else {
        m_pxDynamicObject->SetOrientation(xOrientation);
        Asura_Vector_3 xAlteredPosition = xPosition;
        xAlteredPosition.y -= m_pxDynamicObject->GetCollisionObject()->m_fBoundingRadius;
        m_pxDynamicObject->TeleportTo(xAlteredPosition);
    }
}

// Largest side of a collision box.
static inline float GetMaxExtent(const Asura_Collision_Object *pxBB)
{
    Asura_Vector_3 xExtents(pxBB->m_xBoundingBox.MaxX - pxBB->m_xBoundingBox.MinX,
                            pxBB->m_xBoundingBox.MaxY - pxBB->m_xBoundingBox.MinY,
                            pxBB->m_xBoundingBox.MaxZ - pxBB->m_xBoundingBox.MinZ);
    return Asura_Maths::Max(Asura_Maths::Max(xExtents.x, xExtents.y), xExtents.z);
}

// In a ball Homer's feet are half the ball's size above the player's.
Asura_Vector_3 Simp_ClientEntity_Homer::GetFeetPos() const
{
    Asura_Vector_3 xPosition = Simp_ClientEntity_Player::GetFeetPos();
    if (IsInBall()) {
        int iBBIndex = IsFatBall() ? 1 : 8;
        const Asura_Collision_Object *pxBB = Simp_Dynamic_Extents::GetCollisionObject_ExtentsHandler(iBBIndex, 0, GetGuid());
        Asura_Vector_3 xExtents(pxBB->m_xBoundingBox.MaxX - pxBB->m_xBoundingBox.MinX,
                                pxBB->m_xBoundingBox.MaxY - pxBB->m_xBoundingBox.MinY,
                                pxBB->m_xBoundingBox.MaxZ - pxBB->m_xBoundingBox.MinZ);
        float fMaxExtent = Asura_Maths::Max(xExtents.x, xExtents.y);
        fMaxExtent = Asura_Maths::Max(fMaxExtent, xExtents.z);
        fMaxExtent *= 0.5f;
        xPosition.y += fMaxExtent;
    }
    return xPosition;
}

// Homerball camera looks from a fixed height; Helium Homer's from the ball's size.
float Simp_ClientEntity_Homer::GetHeightForCamera() const
{
    if (IsFatBall())
        return 1.6f;
    if (IsHeliumBall()) {
        Asura_Vector_3 xPosition = *m_pxDynamicObject->GetPosition();
        const Asura_Collision_Object *pxBB = Simp_Dynamic_Extents::GetCollisionObject_ExtentsHandler(8, 0, GetGuid());
        Asura_Vector_3 xExtents(pxBB->m_xBoundingBox.MaxX - pxBB->m_xBoundingBox.MinX,
                                pxBB->m_xBoundingBox.MaxY - pxBB->m_xBoundingBox.MinY,
                                pxBB->m_xBoundingBox.MaxZ - pxBB->m_xBoundingBox.MinZ);
        float fMaxExtent = Asura_Maths::Max(xExtents.x, xExtents.y);
        fMaxExtent = Asura_Maths::Max(fMaxExtent, xExtents.z);
        return fMaxExtent;
    }
    return Simp_ClientEntity_Player::GetHeightForCamera();
}

// Homer's frame. Commands and moves, then the dynamics for his ball state (or Heartburn's), the player's metrics,
// radial attack, effects and thought bubble, posing when not in a ball, and the command message to the server.
void Simp_ClientEntity_Homer::Update()
{
    if (m_bIsInDDRMode) {
        UpdateDDRCommandData();
        return;
    }

    UpdateCommandData();
    Asura_Vector_3 xCurrentPos = *m_pxDynamicObject->GetPosition();
    bool bInBall = IsInBall();
    if (m_pxMovementSystem)
        m_pxMovementSystem->Update();
    if (!bInBall) {
        UpdateMotionAnims();
        UpdateAnimFlagEvents();
    }
    m_bRequestGummiBlast = false;

    if (dbg_bEnableHomerBowlingDynamics && Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING)
        UpdateHomerBowlingDynamics();
    else if (IsFatBall())
        UpdateHomerballDynamics();
    else if (IsHeliumBall())
        UpdateHeliumballDynamics();
    else if (IsGummi())
        UpdateGummiDynamics();
    else
        UpdateDynamics();

    m_xPrevPosition = *m_pxDynamicObject->GetPosition();
    UpdateMetrics();
    UpdateRadialAttack();
    UpdateImmunityPFX();
    UpdateChargingPFX();
    UpdateThoughtBubble();
    if (!bInBall)
        UpdatePosing();
    if (m_bHasEyelids)
        UpdateEyelids();
    if (m_uDialogueAnimHash)
        UpdateDialogue();
    UpdateLedgeGrabPrevention();
    UpdateJumpPrevention();
    MakeCommandMessageForServer();
    if (m_pxHUD)
        m_pxHUD->Update();
}

// Tells the server the ball state (with the value 100).
// Message telling the server how much of a form's energy to drain (Homer's calories for the Homerball).
struct Simp_Msg_HomerDrain {
    float m_fAmount;
    SIMP_HOMER_STATE m_eBallState;
};

// Asks the server to drain an amount of a form's energy.
inline void Simp_ClientEntity_Homer::SendDrainMessage(float fAmount, const SIMP_HOMER_STATE &eBallState) const
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_HOMER_DRAIN, sizeof(Simp_Msg_HomerDrain), 0, 0);
    if (pxMessage) {
        Simp_Msg_HomerDrain *pxDrain = (Simp_Msg_HomerDrain *)pxMessage->m_pData;
        if (pxDrain) {
            pxDrain->m_fAmount = fAmount;
            pxDrain->m_eBallState = eBallState;
            Send(pxMessage, GetGuid());
        }
    }
}

// A slam requested in the air drives the Homerball straight down. On landing it damages what's around, plays the
// slam sound, effect and rumble, and squashes the ball for a moment.
void Simp_ClientEntity_Homer::UpdateHomerballSlam()
{
    bool bIsInContactWithFloor = m_fTimeOffFloor < 0.1f;
    if (IsChargeRequested(this) && !m_bSlamming && !m_bCharging && !bIsInContactWithFloor && m_fHomerCalories > 0.0f) {
        Asura_Vector_3 xSlamVelocity(0.0f, dbg_fSlamVelocity, 0.0f);
        Asura_Vector_3 xAngularSlamVelocity;
        xAngularSlamVelocity.Zero();
        m_pxDynamicObject->SetVelocities(xSlamVelocity, xAngularSlamVelocity);
        m_bSlamming = true;
        SendDrainMessage(100.0f, m_eBallState);
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_HOMER_FATBALLSLAM);
        ResetHomerballHits();
    }

    if (bIsInContactWithFloor && m_bSlamming) {
        Asura_Vector_3 xSlamVelocity(0.0f, 0.0f, 0.0f);
        Asura_Vector_3 xAngularSlamVelocity(0.0f, 0.0f, 0.0f);
        m_pxDynamicObject->SetVelocities(xSlamVelocity, xAngularSlamVelocity);
        DealHomerballDamage(dbg_fSlamDamageRadius);
        m_fSlamSquishTimer = 0.35000002f;
        m_bSlamming = false;
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x026fb846, false);    // "code_homerball_slam_land"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        Asura_Vector_3 xOrientDir(1.0f, 0.0f, 0.0f);
        Asura_PFX_Entity_Effect::Create(m_pxHomerBall->GetFloorPosition(), xOrientDir, 0xa6ac43d8, 0, 15);    // "Homerball_Slam_E"
        Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY_LONG, m_pxHomerBall->GetFloorPosition());
    }

    if (m_fSlamSquishTimer > -0.12f) {
        m_fSlamSquishTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fSlamSquishTimer > 0.3f)
            m_fSlamSquishCoefficient = 0.0f;
        else if (m_fSlamSquishTimer > 0.0f)
            m_fSlamSquishCoefficient = 1.0f;
        else
            m_fSlamSquishCoefficient = 1.0f - Asura_Maths::ClampToRange(-m_fSlamSquishTimer / 0.12f, 0.0f, 1.0f);
    }
}

// Moves a Heartburn effect to Homer.
static inline void PlaceEffectOnHomer(Simp_ClientEntity_Homer *pxHomer, unsigned int uEffectID)
{
    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(uEffectID);
    if (pxEffect)
        pxEffect->SetPosition(pxHomer->GetPlayerPosition(), pxHomer->GetPlayerOrientation(), 0);
}

static inline float GetControlOrientY(const Simp_ClientEntity_Homer *pxHomer) { return pxHomer->m_fControlOrientY; }

// Places Heartburn's boost effect in front of the camera, facing it.
static inline void PlaceBoostEffect(Simp_ClientEntity_Homer *pxHomer, Asura_PFX_Entity_Effect *pxEffect)
{
    Asura_Vector_3 xCameraDirection(Asura_Camera::GetOrientation().e13, 0.0f, Asura_Camera::GetOrientation().e33);
    xCameraDirection.Normalise();
    Asura_Matrix_3x3 xOrientation;
    Asura_Maths::OrientationFromDirection(xOrientation, -xCameraDirection);
    Asura_Vector_3 xPosition = pxHomer->m_pxGameCamera->m_xFinalPosition;
    xPosition = xPosition + xCameraDirection * 80.0f;
    pxEffect->SetPosition(xPosition, xOrientation, 0);
}

// Charge. Floor only (anywhere in Heartburn). Launches the Homerball at the target, or along camera/stick w/o one;
// charge sound, trail on the ball, Heartburn boost effects. While it lasts the ball holds its speed along the stick
// (turning at the player's turn speed) until it leaves the floor slower or gets pushed back. Anything it hits takes
// damage.
void Simp_ClientEntity_Homer::UpdateHomerballCharge()
{
    bool bIsInContactWithFloor =
        m_fTimeOffFloor < 0.1f || Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING;

    if (m_fChargeTimer > -0.2f)
        m_fChargeTimer -= Asura_Timers::GetGameTimeSlice();
    m_bCharging = m_fChargeTimer > 0.0f;

    float fBurstSpeedFactor = Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING
                                  ? dbg_fMaxSpeedFactor_HomerBowling
                                  : 1.0f;

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING && m_uFireTrailEffectID)
        PlaceEffectOnHomer(this, m_uFireTrailEffectID);

    if (m_bCharging) {
        bool bStop;
        if (m_pxGameCamera && m_pxGameCamera->IsDefaultCameraActive())
            bStop = m_xControlDirection.y < -0.95f;
        else
            bStop = Asura_Maths::Abs(Asura_Maths::RadiansToZeroCentredRange(m_fChargeEulerY - GetControlOrientY(this))) > 3.0f;
        if (bStop) {
            m_bCharging = false;
            m_fChargeTimer = 0.0f;
        }
    }

    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING) {
        Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uBoostEffectID);
        if (pxEffect) {
            if (m_fChargeTimer > 0.0f) {
                Asura_Vector_3 xCameraDirection;
                xCameraDirection.x = Asura_Camera::GetOrientation().e13;
                xCameraDirection.y = 0.0f;
                xCameraDirection.z = Asura_Camera::GetOrientation().e33;
                xCameraDirection.Normalise();
                Asura_Matrix_3x3 xOrientation;
                Asura_Maths::OrientationFromDirection(xOrientation, -xCameraDirection);
                Asura_Vector_3 xCameraPosition = m_pxGameCamera->m_xFinalPosition;
                Asura_Vector_3 xPosition = xCameraPosition;
                xPosition = xPosition + xCameraDirection * 80.0f;
                pxEffect->SetPosition(xPosition, xOrientation, 0);
            } else {
                pxEffect->Stop(false);
                m_uBoostEffectID = 0;
            }
        }
        Asura_PFX_Entity_Effect *pxFireBoost = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uFireBoostEffectID);
        if (pxFireBoost) {
            if (m_fChargeTimer > 0.0f) {
                pxFireBoost->SetPosition(GetPlayerPosition(), GetPlayerOrientation(), 0);
            } else {
                m_uFireTrailEffectID = Asura_PFX_Entity_Effect::Create(GetPlayerPosition(), GetPlayerOrientation(),
                                                                          uHOMER_FIRETRAIL_PFX_TEMPLATE, 0, 15);
                if (m_uFireTrailEffectID) {
                    Asura_PFX_Entity_Effect *pxTrail =
                        (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uFireTrailEffectID);
                    if (pxTrail) {
                        pxTrail->SetPosition(GetPlayerPosition(), GetPlayerOrientation(), 0);
                        pxTrail->Start();
                    }
                }
                pxFireBoost->Stop(false);
                m_uFireBoostEffectID = 0;
            }
        }
    }

    if (m_bCharging) {
        Asura_Vector_3 xCurrLinVelocity;
        Asura_Vector_3 xCurrAngVelocity;
        m_pxDynamicObject->GetVelocities(xCurrLinVelocity, xCurrAngVelocity);
        m_pxDynamicObject->SetAngularDrag(0.0f);
        Asura_Vector_3 xHorizontalVelocity(xCurrLinVelocity.x, 0.0f, xCurrLinVelocity.z);
        float fGroundYOffset = 1.0e30f;
        if (m_pxHomerBall && m_pxHomerBall->m_pxHomerballAnimation)
            m_pxHomerBall->m_pxHomerballAnimation->GetGroundYPosition(&fGroundYOffset, 0.0f);
        bool bIsOnFloor = fGroundYOffset < 0.5f;
        bool bIsRoughlyOnFloor = m_fTimeOffFloor < 0.1f;
        if (!bIsOnFloor && !bIsRoughlyOnFloor && xHorizontalVelocity.MagnitudeSquared() < 400.0f) {
            m_fChargeTimer = 0.0f;
        } else {
            if (bIsRoughlyOnFloor || bIsOnFloor) {
                if (m_fControlSpeed > 0.0f) {
                    float fOrientDiff = Asura_Maths::RadiansToZeroCentredRange(m_fControlOrientY - m_fChargeEulerY);
                    float fMaxOrientDiff =
                        0.06f * Asura_Maths::DegToRad(m_xMetrics.m_fPlayerTurnSpeed) * Asura_Timers::GetGameTimeSlice();
                    if (Asura_Maths::Abs(fOrientDiff) > fMaxOrientDiff)
                        m_fChargeEulerY += fMaxOrientDiff * Asura_Maths::Sign(fOrientDiff);
                    else
                        m_fChargeEulerY = m_fControlOrientY;
                }
                Asura_Euler_3 xEuler(0.0f, m_fChargeEulerY, 0.0f);
                Asura_Matrix_3x3 xChargeDirectionMatrix;
                xEuler.ToMatrix(xChargeDirectionMatrix);
                Asura_Vector_3 xChargeVelocity(0.0f, 0.0f, 35.0f * fBurstSpeedFactor);
                xChargeVelocity = xChargeVelocity * xChargeDirectionMatrix;
                if (xChargeVelocity * xHorizontalVelocity < 0.0f) {
                    m_fChargeTimer = 0.0f;
                } else {
                    if (m_pxDynamicObject->IsInContactWithFloor())
                        xChargeVelocity.y = Asura_Maths::Min(xCurrLinVelocity.y, -1.0f);
                    else
                        xChargeVelocity.y = xCurrLinVelocity.y;
                    m_pxDynamicObject->SetLinVelocity(xChargeVelocity);
                }
            } else {
                Asura_Vector_3 xChargeVelocity = xCurrLinVelocity;
                float fSpeed = xChargeVelocity.Normalise();
                xChargeVelocity *= fSpeed - 30.0f * Asura_Timers::GetGameTimeSlice();
                m_pxDynamicObject->SetLinVelocity(xChargeVelocity);
            }
        }
        m_fChargeLaunchGraceTimer = 1.0f;
    } else if (m_fChargeLaunchGraceTimer > 0.0f) {
        m_fChargeLaunchGraceTimer -= Asura_Timers::GetGameTimeSlice();
        m_fChargeLaunchGraceTimer = Asura_Maths::Max(m_fChargeLaunchGraceTimer, 0.0f);
    }

    if (IsChargeRequested(this) && !m_bCharging && !m_bSlamming && bIsInContactWithFloor && m_fHomerCalories > 0.0f) {
        float fChargeSpeed = 35.0f * fBurstSpeedFactor;
        float fBoundingRadius = m_pxDynamicObject->GetCollisionObject()->m_fBoundingRadius;
        float fBoundingDiameter = fBoundingRadius + fBoundingRadius;
        Asura_Vector_3 xAngularChargeVelocity(-fChargeSpeed / fBoundingDiameter, 0.0f, 0.0f);
        Simp_ClientEntity_PhysicalObject *pxTarget = Simp_ClientEntity_PhysicalObject::FindEntity(m_uLockedGuid);
        if (pxTarget) {
            Asura_Vector_3 xTargetPos = *pxTarget->GetCurrentPosition();
            Asura_Vector_3 xDirection = xTargetPos - *GetCurrentPosition();
            xDirection.Normalise();
            xDirection.y = 0.0f;
            Asura_Vector_3 xChargeVelocity = xDirection * fChargeSpeed;
            Asura_Matrix_3x3 xChargeDirectionMatrix;
            xChargeDirectionMatrix.Identity();
            xChargeDirectionMatrix.e13 = xDirection.x;
            xChargeDirectionMatrix.e23 = xDirection.y;
            xChargeDirectionMatrix.e33 = xDirection.z;
            Asura_Euler_3 xChargeEuler;
            xChargeEuler.FromMatrix(xChargeDirectionMatrix);
            m_fChargeEulerY = xChargeEuler.y;
            xAngularChargeVelocity = xAngularChargeVelocity * xChargeDirectionMatrix;
            m_pxDynamicObject->SetVelocities(xChargeVelocity, xAngularChargeVelocity);
        } else {
            bool bUseCamera = false;
            Asura_Vector_3 xChargeVelocity(0.0f, -1.0f, fChargeSpeed);
            if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING)
                if (m_fControlSpeed < 0.3f)
                    bUseCamera = true;
            if (m_pxGameCamera && (m_pxGameCamera->IsDefaultCameraActive() || bUseCamera)) {
                Asura_Euler_3 xCameraOrient = m_pxGameCamera->GetCameraLookOrient();
                m_fChargeEulerY = xCameraOrient.y;
            } else {
                m_fChargeEulerY = m_fControlOrientY;
            }
            Asura_Euler_3 xChargeEuler(0.0f, m_fChargeEulerY, 0.0f);
            Asura_Matrix_3x3 xChargeDirectionMatrix;
            xChargeEuler.ToMatrix(xChargeDirectionMatrix);
            xChargeVelocity = xChargeVelocity * xChargeDirectionMatrix;
            xAngularChargeVelocity = xAngularChargeVelocity * xChargeDirectionMatrix;
            m_pxDynamicObject->SetVelocities(xChargeVelocity, xAngularChargeVelocity);
        }

        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc54f1c51, false);    // "code_homerball_dash"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, m_pxDynamicObject->GetPosition(), 1.0f);

        if (m_pxHomerBall && m_pxHomerBall->m_pxHomerballAnimation) {
            Asura_AnimationAttachment_BoneRelativePFX *pxAttachment =
                new Asura_AnimationAttachment_BoneRelativePFX(0x8c80abe5, (unsigned short)128);    // "Homerball_Dash_E"
            if (pxAttachment->LinkAttachment_BoneRelative(m_pxHomerBall->m_pxHomerballAnimation, Asura_Maths::ZeroVector3, Asura_Maths::IdentityQuat,
                                     0, true)) {
                pxAttachment->SetID(50072);
                pxAttachment->Update(-1.0f, false);
            }
        }

        SendDrainMessage(100.0f, m_eBallState);
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_HOMER_FATBALLCHARGE);

        if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING) {
            m_uBoostEffectID = Asura_PFX_Entity_Effect::Create(Asura_Vector_3(m_pxGameCamera->m_xFinalPosition),
                                                                m_pxGameCamera->GetFinalCameraOri(),
                                                                uHOMER_BOOST_PFX_TEMPLATE, 0, 15);
            if (m_uBoostEffectID) {
                Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uBoostEffectID);
                if (pxEffect) {
                    Asura_Vector_3 xCameraDirection;
                    xCameraDirection.x = Asura_Camera::GetOrientation().e13;
                    xCameraDirection.y = 0.0f;
                    xCameraDirection.z = Asura_Camera::GetOrientation().e33;
                    xCameraDirection.Normalise();
                    Asura_Matrix_3x3 xOrientation;
                    Asura_Maths::OrientationFromDirection(xOrientation, -xCameraDirection);
                    Asura_Vector_3 xCameraPosition = m_pxGameCamera->m_xFinalPosition;
                    Asura_Vector_3 xPosition = xCameraPosition;
                    xPosition = xPosition + xCameraDirection * 80.0f;
                    pxEffect->SetPosition(xPosition, xOrientation, 0);
                    pxEffect->Start();
                }
            }
            m_uFireBoostEffectID = Asura_PFX_Entity_Effect::Create(GetPlayerPosition(), GetPlayerOrientation(),
                                                                uHOMER_FIREBOOST_PFX_TEMPLATE, 0, 15);
            if (m_uFireBoostEffectID) {
                Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uFireBoostEffectID);
                if (pxEffect) {
                    pxEffect->SetPosition(GetPlayerPosition(), GetPlayerOrientation(), 0);
                    pxEffect->Start();
                    Asura_PFX_Entity_Effect *pxTrail =
                        (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uFireTrailEffectID);
                    if (pxTrail) {
                        pxTrail->Stop(false);
                        m_uFireTrailEffectID = 0;
                    }
                }
            }
        }

        m_fChargeTimer = 1.0f;
        ResetHomerballHits();
    }

    Asura_Vector_3 xLinVelocity;
    Asura_Vector_3 xAngVelocity;
    m_pxDynamicObject->GetVelocities(xLinVelocity, xAngVelocity);
    if ((m_bCharging || m_fChargeLaunchGraceTimer > 0.0f) && xLinVelocity.MagnitudeSquared() > 100.0f)
        DealHomerballDamage(dbg_fChargeDamageRadius);
}


// Rolling Homerball. Stick heading pushes the ball (less in the air); stick pointing back against its motion turns it
// round; stick released -> brake; jump off the floor on request. Charges and slams take over while they last. Then
// speed limits, rolling shape, sounds.
void Simp_ClientEntity_Homer::UpdateHomerballDynamics()
{
    if (!m_pxDynamicObject->IsInContactWithFloor())
        m_fTimeOffFloor += Asura_Timers::GetGameTimeSlice();
    else
        m_fTimeOffFloor = 0.0f;
    bool bIsInContactWithFloor = m_fTimeOffFloor < 0.1f;

    float fGravityScale = Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING
                              ? dbg_fBallGravityScale_HomerBowling
                              : 2.0f;
    m_pxDynamicObject->SetGravityScale(fGravityScale);
    m_pxDynamicObject->SetFriction(0.5f);

    UpdateHomerballCharge();
    UpdateHomerballSlam();
    m_bCharging = m_fChargeTimer > 0.0f;

    if (!m_bCharging && !m_bSlamming) {
        Asura_Vector_3 xVelocity(Asura_Maths::ZeroVector3);
        Asura_Matrix_3x3 xOrient;
        xOrient.Identity();
        Asura_Euler_3 xInputEuler(0.0f, m_fControlOrientY, 0.0f);
        Asura_Matrix_3x3 xInputMat;
        xInputEuler.ToMatrix(xInputMat);

        float fAcceleration;
        if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING)
            fAcceleration = dbg_fHomerballMaxAcceleration_HomerBowling;
        else
            fAcceleration = 20.0f;
        if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING && bIsInContactWithFloor &&
            !Asura_Render::s_bCutsceneHasCameraControl && m_fControlSpeed < dbg_fMinControlSpeed_HomerBowling)
            m_fControlSpeed = dbg_fMinControlSpeed_HomerBowling;
        xVelocity.z = fAcceleration * (m_fControlSpeed * Asura_Timers::GetGameTimeSlice());
        if (!bIsInContactWithFloor)
            xVelocity *= 0.75f;

        Asura_Vector_3 xReorientDir = xVelocity;
        xReorientDir.Normalise();
        Asura_Matrix_3x3 xReorientOri;
        Asura_Maths::OrientationFromDirection(xReorientOri, xReorientDir);
        xVelocity = xReorientOri.ApplyTranspose(xVelocity);

        Asura_Vector_3 xLinV;
        Asura_Vector_3 xAngV;
        m_pxDynamicObject->GetVelocities(xLinV, xAngV);
        float fYVelocity = xLinV.y;
        xLinV.y = 0.0f;
        bool bIsStationary = xLinV.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-6f);
        if (!bIsStationary) {
            Asura_Vector_3 xForward(xInputMat.e13, xInputMat.e23, xInputMat.e33);
            Asura_Vector_3 xDirection = xLinV;
            float fSpeed = xDirection.Normalise();
            if (xForward * xDirection < -0.5f) {
                Asura_Maths::OrientationFromDirection(xInputMat, -xDirection);
                xLinV = xDirection * Asura_Maths::Max(fSpeed - 60.0f * Asura_Timers::GetGameTimeSlice(), 0.0f);
                xLinV.y = fYVelocity;
                m_pxDynamicObject->SetLinVelocity(xLinV);
                xLinV.y = 0.0f;
            }
        }

        xVelocity = xVelocity * xInputMat;
        if (bIsInContactWithFloor && !bIsStationary) {
            if (m_fControlSpeed < 0.5f) {
                float fSpeed = xLinV.Normalise();
                if (xLinV.MagnitudeSquared() < 36.0f)
                    fSpeed -= 4.0f * Asura_Timers::GetGameTimeSlice();
                else
                    fSpeed -= 0.5f * Asura_Timers::GetGameTimeSlice();
                if (fSpeed <= 0.0f)
                    xLinV.Zero();
                else
                    xLinV *= fSpeed;
                xLinV.y = fYVelocity;
                m_pxDynamicObject->SetLinVelocity(xLinV);
                xLinV.y = 0.0f;
            } else if (!xVelocity.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-6f)) {
                Asura_Vector_3 xLinDirection = xLinV;
                Asura_Vector_3 xVelocityDirection = xVelocity;
                xLinDirection.Normalise();
                xVelocityDirection.Normalise();
                m_pxDynamicObject->ApplyImpulse(xVelocity * (2.0f - xLinDirection * xVelocityDirection), true);
            }
        } else {
            m_pxDynamicObject->ApplyImpulse(xVelocity, true);
        }

        m_pxDynamicObject->SetAngularDrag(0.1f);
        if (m_bJumpRequested && bIsInContactWithFloor) {
            m_pxDynamicObject->ApplyImpulse(Asura_Vector_3(0.0f, -10.5f, 0.0f), true);
            Asura_Vector_3 xJumpLinV;
            Asura_Vector_3 xJumpAngV;
            m_pxDynamicObject->GetVelocities(xJumpLinV, xJumpAngV);
            xJumpLinV.y = Asura_Maths::Max(xJumpLinV.y, -10.5f);
            m_pxDynamicObject->SetLinVelocity(xJumpLinV);
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc55220ed, false);    // "code_homerball_jump"
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
    }

    if (m_xPendingImpulse.MagnitudeSquared() > 0.01f) {
        m_pxDynamicObject->ApplyImpulse(m_xPendingImpulse, true);
        m_xPendingImpulse.Zero();
    }
    ClampHomerballVelocity();
    UpdateHomerballRotation();
    UpdateHomerballSounds();
}

// Rolls the ball shape by the physics object's angular velocity (scaled up for the smaller rendered ball while
// charging), keeps its orientation orthonormal, and places it at the physics object.
void Simp_ClientEntity_Homer::UpdateHomerballRotation()
{
    Asura_Vector_3 xPosition = *m_pxDynamicObject->GetPosition();
    Asura_Vector_3 xLinV;
    Asura_Vector_3 xAngV;
    m_pxDynamicObject->GetVelocities(xLinV, xAngV);
    float fRenderRadius = m_bCharging ? 0.3f : 0.45f;
    xAngV *= 0.4f / fRenderRadius * Asura_Timers::GetGameTimeSlice();

    Asura_AMatrix3x3 xInstanceOrientation(m_xCurrentOrientation);
    Asura_AVector3 xAngularVelocity(xAngV);
    Asura_AMatrix3x3 xDelta;
    xDelta.Tilde(xAngularVelocity);
    xDelta = xInstanceOrientation * xDelta;
    xInstanceOrientation.Add(xDelta);
    xInstanceOrientation.Orthogonalise();

    Asura_Matrix_3x3 xOri;
    xInstanceOrientation.ToMat3(xOri);
    Asura_Quat xQuat;
    xQuat.FromMatrix(xOri);
    ProcessNewPositionAndOrientationData(xPosition, xQuat, Asura_Timers::GetServerAbsoluteTime());
    GetShapeInstance()->SetNewPosAndOri(xPosition, xOri);
}

// Caps the Homerball's horizontal speed at the speed setting's top speed (higher during a charge, easing back down
// after it; higher again in Heartburn) and its falling speed at 20.
void Simp_ClientEntity_Homer::ClampHomerballVelocity()
{
    Asura_Vector_3 xCurrLinVelocity;
    Asura_Vector_3 xCurrAngVelocity;
    m_pxDynamicObject->GetVelocities(xCurrLinVelocity, xCurrAngVelocity);
    float fYVelocity = xCurrLinVelocity.y;
    xCurrLinVelocity.y = 0.0f;

    float fMaxSpeed;
    if (m_fChargeTimer > 0.0f) {
        fMaxSpeed = 35.0f;
    } else if (m_fChargeTimer <= -0.2f) {
        fMaxSpeed = s_axSpeedSettings[m_iHomerballSpeedControl].m_fHomerballMaxSpeed;
    } else {
        float fDelta = 35.0f - s_axSpeedSettings[m_iHomerballSpeedControl].m_fHomerballMaxSpeed;
        float fProportion = m_fChargeTimer / 0.2f;
        fMaxSpeed = 35.0f + fDelta * fProportion;
    }
    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING)
        fMaxSpeed *= dbg_fMaxSpeedFactor_HomerBowling;

    bool bChanged = false;
    float fMaxSpeedSquared = fMaxSpeed * fMaxSpeed;
    if (xCurrLinVelocity.MagnitudeSquared() > fMaxSpeedSquared) {
        xCurrLinVelocity.Normalise();
        xCurrLinVelocity *= fMaxSpeed;
        bChanged = true;
    }
    if (fYVelocity < -20.0f) {
        fYVelocity = -20.0f;
        bChanged = true;
    }
    if (bChanged) {
        xCurrLinVelocity.y = fYVelocity;
        m_pxDynamicObject->SetVelocities(xCurrLinVelocity, xCurrAngVelocity);
    }
}

// Homerball sounds: thud on landing after a while airborne, start-rolling sound when it speeds up from standstill,
// roll loop volume follows speed while on the floor.
void Simp_ClientEntity_Homer::UpdateHomerballSounds()
{
    const Asura_Vector_3 &xLinImpulse = m_pxDynamicObject->GetLinImpulse();
    bool bIsInContactWithFloor = m_fTimeOffFloor < 0.1f;
    if (!bIsInContactWithFloor) {
        m_fAirborneTimer += Asura_Timers::GetGameTimeSlice();
    } else {
        if (m_fAirborneTimer > 0.3f) {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc552beaa, false);    // "code_homerball_land"
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
        m_fAirborneTimer = 0.0f;
    }

    if (m_bHomerballStationary && xLinImpulse.MagnitudeSquared() >= 10.0f &&
        m_fHomerballPreviousSpeedSquared < xLinImpulse.MagnitudeSquared() && bIsInContactWithFloor) {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x563cf79f, false);    // "code_homerball_roll_start"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        m_bHomerballStationary = false;
    }
    if (!m_bHomerballStationary && m_fHomerballPreviousSpeedSquared < 1.0f && xLinImpulse.MagnitudeSquared() < 1.0f &&
        m_fHomerballPreviousSpeedSquared < xLinImpulse.MagnitudeSquared() && bIsInContactWithFloor)
        m_bHomerballStationary = true;
    m_fHomerballPreviousSpeedSquared = xLinImpulse.MagnitudeSquared();

    if (m_pxHomerballRollSoundLoop && Asura_Sound_Event_System::IsPlaying(m_uHomerballRollSoundLoopHandle)) {
        m_fHomerballRollSoundLoopUpdateTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fHomerballRollSoundLoopUpdateTimer > 0.2f) {
            if (bIsInContactWithFloor) {
                float fVolume = 0.02f * xLinImpulse.MagnitudeSquared();
                if (fVolume < m_fHomerballRollSoundLoopVolume)
                    m_fHomerballRollSoundLoopVolume -= 0.1f;
                else if (fVolume > m_fHomerballRollSoundLoopVolume)
                    m_fHomerballRollSoundLoopVolume += 0.1f;
                m_fHomerballRollSoundLoopVolume = Asura_Maths::ClampToRange(m_fHomerballRollSoundLoopVolume, 0.0f, 1.0f);
                Asura_Sound_Event_System::UpdatePosition(m_uHomerballRollSoundLoopHandle, *GetCurrentPosition());
                Asura_Sound_Event_System::SetVolumeScale(m_uHomerballRollSoundLoopHandle, m_fHomerballRollSoundLoopVolume);
            } else {
                Asura_Sound_Event_System::SetVolumeScale(m_uHomerballRollSoundLoopHandle, 0.0f);
            }
            m_fHomerballRollSoundLoopUpdateTimer = 0.0f;
        }
    }
}

// No radial attack as Gummi Homer or in a ball.
void Simp_ClientEntity_Homer::UpdateRadialAttack()
{
    if (IsGummi() || IsBallForm())
        return;
    Simp_ClientEntity_Player::UpdateRadialAttack();
}

// The Heartburn cutscene.
static const unsigned int uHomerBowlingCutsceneHash = Asura_GetHashID("track");

// Finds (once) the track the Homerball follows in Heartburn: the "track" track of the Heartburn cutscene's first camera.
void Simp_ClientEntity_Homer::InitialiseHomerBowling()
{
    if (m_pxBowlingTrack || m_bInitialisedTrack) return;
    {
        Asura_Cutscene *pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(uHomerBowlingCutsceneHash);
        if (pxCutscene) {
            Asura_Cutscene_Actor *pxCutActor = pxCutscene->GetActorByName("Camera 0");
            if (pxCutActor) {
                int iNumberOfTracks = pxCutActor->NumberOfTracks;
                if (iNumberOfTracks > 0 && pxCutActor->Tracks) {
                    for (int i = 0; i < iNumberOfTracks; i++) {
                        if (pxCutActor->Tracks[i] && pxCutActor->Tracks[i]->TrackName.Compare("track", true) == 0) {
                            m_pxBowlingTrack = pxCutActor->Tracks[i];
                            break;
                        }
                    }
                }
            }
        }
        m_bInitialisedTrack = true;
    }
}

// How fast the Homerball moves along the Heartburn track. Faster while charging; scaled up when the stick points
// along the track, down when it points back.
static float dbg_fHomerBowlingChargeTrackScale_Charge = 1.5f;
static float dbg_fHomerBowlingChargeTrackScaleFactor_Forward = 0.25f;
static float dbg_fHomerBowlingChargeTrackScaleFactor_Backward = 1.2f;

// Homerball in Heartburn. Stick moves its place along the track (while near the track and Homer is in control); the
// ball is pulled towards that place and pushed along the stick's heading. No track -> rolls like the normal
// Homerball.
void Simp_ClientEntity_Homer::UpdateHomerBowlingDynamics()
{
    if (!m_bInitialisedTrack)
        InitialiseHomerBowling();
    if (!m_pxBowlingTrack) {
        UpdateHomerballDynamics();
        return;
    }

    bool bCanControl = true;
    if (Asura_Render::s_bCutsceneHasCameraControl && !Simp_Game_Core::IsForcingEnableControls())
        bCanControl = false;
    m_pxDynamicObject->SetFriction(0.5f);
    m_pxDynamicObject->SetGravityScale(dbg_fBallGravityScale_HomerBowling);
    UpdateHomerballCharge();
    m_bCharging = m_fChargeTimer > 0.0f;
    bool bIsInContactWithFloor = m_fTimeOffFloor < 0.1f;

    Asura_Vector_3 xSplinePosition;
    m_pxBowlingTrack->GetPositionFromTime(m_fBowlingTrackTime, &xSplinePosition, 0);
    Asura_Vector_3 xSplineDirection;
    m_pxBowlingTrack->GetDirectionFromTime(m_fBowlingTrackTime, &xSplineDirection, 0);
    Asura_Vector_3 xBallPosition = *m_pxDynamicObject->GetPosition();
    Asura_Vector_3 xDelta = xSplinePosition - xBallPosition;

    Asura_Euler_3 xInputEuler(0.0f, m_fControlOrientY, 0.0f);
    Asura_Matrix_3x3 xInputMat;
    xInputEuler.ToMatrix(xInputMat);
    Asura_Vector_3 xVelocity(Asura_Maths::ZeroVector3);
    xVelocity.z = m_fControlSpeed;
    Asura_Vector_3 xReorientDir = xVelocity;
    xReorientDir.Normalise();
    Asura_Matrix_3x3 xReorientOri;
    Asura_Maths::OrientationFromDirection(xReorientOri, xReorientDir);
    xVelocity = xReorientOri.ApplyTranspose(xVelocity);
    xVelocity = xVelocity * xInputMat;

    float fDot = Asura_Maths::ClampToRange(xVelocity * xSplineDirection, -1.0f, 1.0f);
    xVelocity *= dbg_fHomerballMaxAcceleration_HomerBowling;
    if (!bIsInContactWithFloor)
        xVelocity *= 0.75f;

    if (bCanControl && xDelta.Magnitude() < 15.0f) {
        float fTrackScale = m_bCharging ? dbg_fHomerBowlingChargeTrackScale_Charge : 1.0f;
        if (fDot < 0.0f)
            fTrackScale *= 1.0f + fDot * dbg_fHomerBowlingChargeTrackScaleFactor_Backward;
        else
            fTrackScale *= 1.0f + fDot * dbg_fHomerBowlingChargeTrackScaleFactor_Forward;
        m_fBowlingTrackTime += fTrackScale * Asura_Timers::GetGameTimeSlice();
    }

    if (!m_bCharging) {
        Asura_Vector_3 xProjectionOnDir = xSplineDirection * (xSplineDirection * xDelta);
        Asura_Vector_3 xSplinePlanePos = xBallPosition + xProjectionOnDir;
        Asura_Vector_3 xDeltaVel = xSplinePlanePos - xBallPosition;
        Asura_Vector_3 xDeltaVelInPlane = xSplinePosition - xSplinePlanePos;
        xDeltaVelInPlane *= 0.1f * dbg_fHomerballMaxAcceleration_HomerBowling;
        xDeltaVel *= 0.1f * dbg_fHomerballMaxAcceleration_HomerBowling;
        Asura_Vector_3 xDeltaV = xDeltaVel + xDeltaVelInPlane;
        xDeltaV.y = 0.0f;
        xVelocity += xDeltaV;
        Asura_Vector_3 xLinV;
        Asura_Vector_3 xAngV;
        m_pxDynamicObject->GetVelocities(xLinV, xAngV);
        xVelocity += -(xLinV * 0.5f);
        xVelocity *= Asura_Timers::GetGameTimeSlice();
        m_pxDynamicObject->ApplyImpulse(xVelocity, true);
        m_pxDynamicObject->SetAngularDrag(0.1f);
        if (m_bJumpRequested && bIsInContactWithFloor) {
            m_pxDynamicObject->ApplyImpulse(Asura_Vector_3(0.0f, -10.5f, 0.0f), true);
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc55220ed, false);    // "code_homerball_jump"
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
    }
    ClampHomerballVelocity();
    UpdateHomerballRotation();
    UpdateHomerballSounds();
}

// Helium Homer and Gummi Homer play their own ball animation.
Asura_Animation *Simp_ClientEntity_Homer::GetCurrentAnim()
{
    if (m_eBallState == SIMP_HOMER_GUMMI || m_eBallState == SIMP_HOMER_HELIUM_BALL)
        return m_pxHeliumBall;
    return Simp_ClientEntity_Player::GetCurrentAnim();
}

// Helium Homer movement. Stick = small push at low speed, steering at high speed. Jump lifts him (costs helium),
// charge pushes him forward, updrafts carry him up. Body turns to the heading; the rendered balloon pitches/banks
// with the motion. Squeak on bumps, anim picked from how he's moving.
static inline bool HasHeliumOneShotAnim(const Simp_ClientEntity_Homer *pxHomer) { return pxHomer->m_uHeliumOneShotAnim != 0; }

void Simp_ClientEntity_Homer::UpdateHeliumballDynamics()
{
    unsigned int uAnim = 0;
    bool bAnimLooped = true;
    Asura_Euler_3 xCurrentOri;
    xCurrentOri.FromMatrix(*m_pxDynamicObject->GetOrientation());
    float fHeading = xCurrentOri.y;
    Asura_Vector_3 xLinearV;
    Asura_Vector_3 xRotationalV;
    m_pxDynamicObject->GetVelocities(xLinearV, xRotationalV);
    xRotationalV.Zero();

    if (m_bJumpRequested && m_fHelium > 0.01f) {
        SIMP_HOMER_STATE eDrainState = SIMP_HOMER_HELIUM_BALL;
        SendDrainMessage(0.01f, eDrainState);
        xLinearV.y -= 5.0f;
    }

    float fSpeed = 5.0f * m_pxDynamicObject->GetDrag() / Asura_Physics_System::GetTimeSlice();
    if (xLinearV.x != 0.0f || xLinearV.z != 0.0f)
        fHeading = Asura_Maths::ArcTangent(xLinearV.x, xLinearV.z);
    bool bCharging = false;
    if (xLinearV.x * xLinearV.x + xLinearV.z * xLinearV.z > 25.0f) {
        bCharging = true;
        float fVertV = Asura_Maths::Min(xLinearV.y, 0.0f);
        xLinearV.y = 0.0f;
        float fControlHeading = fHeading;
        if (m_xWorldspaceControlDir.x != 0.0f || m_xWorldspaceControlDir.z != 0.0f)
            fControlHeading = Asura_Maths::ArcTangent(m_xWorldspaceControlDir.x, m_xWorldspaceControlDir.z);
        fHeading += 5.0f * (Asura_Maths::RadiansToZeroCentredRange(fControlHeading - fHeading) *
                            Asura_Timers::GetGameTimeSlice());
        float fHorizontalSpeed = xLinearV.Magnitude();
        xLinearV.x = sin(fHeading);
        xLinearV.z = cos(fHeading);
        xLinearV *= fHorizontalSpeed;
        xLinearV.y = fVertV;
    } else {
        xLinearV.x += fSpeed * (m_xWorldspaceControlDir.x * m_fControlSpeed) * Asura_Timers::GetGameTimeSlice();
        float fVerticalSpeed = 0.0f;
        xLinearV.y += fVerticalSpeed;
        xLinearV.z += fSpeed * (m_xWorldspaceControlDir.z * m_fControlSpeed) * Asura_Timers::GetGameTimeSlice();
    }

    if (m_bChargeRequested && !bCharging && m_fHelium > 0.01f) {
        if (m_fControlSpeed) {
            xLinearV.x += 30.0f * m_xWorldspaceControlDir.x;
            xLinearV.z += 30.0f * m_xWorldspaceControlDir.z;
        } else {
            Asura_Vector_2 xDirection;
            xDirection.x = sin(fHeading);
            xDirection.y = cos(fHeading);
            xLinearV.x += 30.0f * xDirection.x;
            xLinearV.z += 30.0f * xDirection.y;
        }
        uAnim = 6;
        bAnimLooped = false;
        bCharging = true;
        if (m_pxHeliumBall) {
            Asura_AnimationAttachment_BoneRelativePFX *pxAttachment =
                new Asura_AnimationAttachment_BoneRelativePFX(0x40788996, (unsigned short)128);    // "Heliumhomer_Dash_E"
            if (pxAttachment->LinkAttachment_BoneRelative(m_pxHeliumBall, Asura_Maths::ZeroVector3, Asura_Maths::IdentityQuat, 0, true))
                pxAttachment->SetID(50073);
        }
        SIMP_HOMER_STATE eDrainState = SIMP_HOMER_HELIUM_BALL;
        SendDrainMessage(0.01f, eDrainState);
    }

    xCurrentOri.y += Asura_Maths::ClampToRange(Asura_Maths::RadiansToZeroCentredRange(fHeading - xCurrentOri.y),
                                        -3.5f * Asura_Timers::GetGameTimeSlice(),
                                        3.5f * Asura_Timers::GetGameTimeSlice());
    Asura_Physics_Object *pxDynamicObject = m_pxDynamicObject;
    Asura_Matrix_3x3 xOrientation;
    xCurrentOri.ToMatrix(xOrientation);
    pxDynamicObject->SetOrientation(xOrientation);
    xLinearV.y -= 0.5f * (Simp_ServerEntity_Updraft::GetTotalInfluence(*m_pxDynamicObject->GetPosition()) *
                          Asura_Timers::GetGameTimeSlice());
    m_pxDynamicObject->SetVelocities(xLinearV, xRotationalV);

    Asura_Euler_3 xRenderOri;
    xRenderOri.FromMatrix(GetShapeInstance()->GetOrientation());
    float fYaw = xCurrentOri.y;
    xRenderOri.y = fYaw;
    Asura_Vector_2 xHeading;
    xHeading.x = sin(fYaw);
    float fCos = cos(fYaw);
    xHeading.y = fCos;
    Asura_Vector_2 xVelocityHeading(xLinearV.x, xLinearV.z);
    float fCurrentSpeed = xVelocityHeading.Normalise();
    fCurrentSpeed = Asura_Maths::Min(fCurrentSpeed, 5.0f);
    float fForward = xVelocityHeading * xHeading;
    float fPitch = 0.0f;
    if (!bCharging)
        fPitch = -0.262f * (fForward * fCurrentSpeed / 5.0f);
    xRenderOri.x += 5.0f * ((fPitch - xRenderOri.x) * Asura_Timers::GetGameTimeSlice());
    float fSideAngle = 1.5707964f + xCurrentOri.y;
    xHeading.x = sin(fSideAngle);
    xHeading.y = cos(fSideAngle);
    float fTurn = xVelocityHeading * xHeading;
    float fBank = 0.0f;
    xRenderOri.z += 5.0f * ((fBank - xRenderOri.z) * Asura_Timers::GetGameTimeSlice());

    if (!uAnim) {
        if (fForward > 0.2f && fCurrentSpeed > 1.0f) {
            if (fTurn > 0.2f)
                uAnim = 9;
            else if (fTurn < -0.2f)
                uAnim = 8;
            else if (xLinearV.y > 1.0f)
                uAnim = 7;
            else if (xLinearV.y < -1.0f)
                uAnim = 10;
            else
                uAnim = 5;
        } else {
            if (fTurn > 0.2f)
                uAnim = 4;
            else if (fTurn < -0.2f)
                uAnim = 3;
            else if (xLinearV.y > 1.0f)
                uAnim = 2;
            else if (xLinearV.y < -1.0f)
                uAnim = 1;
        }
    }

    Asura_Quat xQuat(xRenderOri);
    ProcessNewPositionAndOrientationData(*m_pxDynamicObject->GetPosition(), xQuat,
                                         Asura_Timers::GetServerAbsoluteTime());
    GetShapeInstance()->SetNewPosAndOri(m_xCurrentPosition, m_xCurrentOrientation);

    m_fHeliumBumpSoundTimer -= Asura_Timers::GetGameTimeSlice();
    if (m_pxDynamicObject->HasHitSomething() && m_fHeliumBumpSoundTimer <= 0.0f &&
        (!m_bHeliumBumped || (m_pxDynamicObject->IsInContactWithFloor() && xLinearV.Magnitude() > 5.0f))) {
        float fVolume = xLinearV.Magnitude();
        Asura_Maths::ClampToRange(fVolume, 0.1f, 1.0f);
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x609899aa, false);
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), fVolume);
        m_fHeliumBumpSoundTimer = 0.2f;
        m_bHeliumBumped = true;
    }
    if (m_bHeliumBumped && !m_pxDynamicObject->HasHitSomething() && !m_pxDynamicObject->IsInContactWithFloor())
        m_bHeliumBumped = false;

    if (HasHeliumOneShotAnim(this)) {
        if (bAnimLooped && m_pxHeliumBall) {
            Asura_AnimationController_Animation *pxCurrent =
                m_pxHeliumBall->GetControllerAnimationFromHash(m_uHeliumOneShotAnim);
            if (pxCurrent && !pxCurrent->IsFinished())
                return;
        }
        m_uHeliumOneShotAnim = 0;
    }
    Asura_AnimationController_Animation *pxNewAnim =
        PlayHeliumAnim(uAnim, (bAnimLooped ? 0x10000 : 0) | 0x400000, 0.2f, !bAnimLooped, 0, 0xf9d200af);
    if (!bAnimLooped && pxNewAnim)
        m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;
}

// Gummi Homer movement. Aim attachment turns towards the target; stick turns him and sets forward speed (accelerates
// towards stick speed, brakes harder on reverse). Land / fall / ground blast / gummi shot each cost gummi, and the
// ball plays the matching anim.
void Simp_ClientEntity_Homer::UpdateGummiDynamics()
{
    Asura_AnimationAttachment_BoneRelative *pxAimAttachment =
        static_cast<Asura_AnimationAttachment_BoneRelative *>(m_pxHeliumBall->GetAttachmentByID(50032));
    if (pxAimAttachment) {
        Asura_Matrix_3x3 xBoneOri;
        Asura_Matrix_3x3 xMarkerOri;
        Asura_Vector_3 xBonePos;
        Asura_Vector_3 xMarkerPos;
        Asura_Quat xAimQuat;
        Asura_Euler_3 xAimOri;
        m_pxHeliumBall->GetMarkerLocationFromHash(0x8652f484, &xMarkerPos, &xMarkerOri, false, -1);    // "gummi_head"
        m_pxHeliumBall->GetBoneLocation(0, &xBonePos, &xBoneOri, false);
        xBoneOri.Transpose();
        xMarkerOri = xBoneOri * xMarkerOri;
        xMarkerPos -= xBonePos;
        xAimOri.FromMatrix(xMarkerOri);

        float fPitchDelta = Asura_Maths::RadiansToZeroCentredRange(m_fTargetPitch - m_fGummiAimPitch);
        m_fGummiAimPitch = Asura_Maths::RadiansToZeroCentredRange(
            m_fGummiAimPitch + fPitchDelta * Asura_Maths::Min(1.0f, 10.0f * Asura_Timers::GetGameTimeSlice()));
        xAimOri.x += m_fGummiAimPitch;
        float fYawDelta = Asura_Maths::RadiansToZeroCentredRange(m_fTargetAngle - m_fOrientY - m_fGummiAimYaw);
        m_fGummiAimYaw = Asura_Maths::RadiansToZeroCentredRange(
            m_fGummiAimYaw + fYawDelta * Asura_Maths::Min(1.0f, 10.0f * Asura_Timers::GetGameTimeSlice()));
        xAimOri.y += m_fGummiAimYaw;
        xAimQuat.FromEuler(xAimOri);

        pxAimAttachment->SetBoneRelativePosition(xMarkerPos);
        pxAimAttachment->SetBoneRelativeOrientation(xAimQuat);
    }

    unsigned int uAnim = 0;
    bool bAnimLooped = true;
    bool bAnimMovement = false;
    Asura_Euler_3 xOri;
    xOri.FromMatrix(GetShapeInstance()->m_xOri);

    float fDesiredOrient = xOri.y;
    if (m_xWorldspaceControlDir.x != 0.0f || m_xWorldspaceControlDir.z != 0.0f)
        fDesiredOrient = Asura_Maths::ArcTangent(m_xWorldspaceControlDir.x, m_xWorldspaceControlDir.z);
    float fTurnAngle = Asura_Maths::RadiansToZeroCentredRange(fDesiredOrient - xOri.y);
    Asura_Vector_2 xInputScale;
    xInputScale.x = sin(Asura_Maths::ClampToRange(fTurnAngle, -Asura_Maths::Deg90, Asura_Maths::Deg90));
    xInputScale.y = cos(fTurnAngle);
    if (xInputScale.y < 0.0f && m_fGummiSpeed <= 0.0f)
        xInputScale.y = 0.0f;
    xInputScale *= m_fControlSpeed;
    for (unsigned int u = 0; u < 2; u++) {
        if (Asura_Maths::Abs(xInputScale.Element[u]) < 0.2f)
            xInputScale.Element[u] = 0.0f;
    }

    Asura_Vector_3 xLinV;
    Asura_Vector_3 xRotV;
    m_pxDynamicObject->GetVelocities(xLinV, xRotV);

    float fDesiredSpeed = dbg_fSimp_Gummi_Speed * xInputScale.y;
    float fVDiff = fDesiredSpeed - m_fGummiSpeed;
    float fDeltaV = Asura_Maths::Sign(fVDiff);
    if (m_fGummiSpeed == 0.0f || Asura_Maths::Sign(fDesiredSpeed) == Asura_Maths::Sign(m_fGummiSpeed))
        fDeltaV *= dbg_fSimp_Gummi_Acceleration;
    else
        fDeltaV *= dbg_fSimp_Gummi_Braking;
    if (Asura_Maths::Abs(fDeltaV) > Asura_Maths::Abs(fVDiff) && Asura_Maths::Sign(fDeltaV) == Asura_Maths::Sign(fVDiff))
        fDeltaV = fVDiff;

    bool bOnFloor = false;
    if (m_pxDynamicObject->IsInContactWithFloor() || m_pxDynamicObject->IsSupported())
        bOnFloor = true;
    if (!bOnFloor) {
        float fHeightAboveGround;
        GetShadowYPosition(&fHeightAboveGround, 0.0f);
        bOnFloor = fHeightAboveGround < 1.5f;
    }
    if (!bOnFloor) {
        uAnim = 7;
        m_fGummiSpeed = 0.0f;
    } else if (!m_bGummiWasOnFloor && !m_uHeliumOneShotAnim) {
        uAnim = 6;
        bAnimLooped = false;
    }
    m_bGummiWasOnFloor = bOnFloor;

    m_fGummiSpeed = Asura_Maths::ClampToRange(m_fGummiSpeed + fDeltaV * Asura_Timers::GetGameTimeSlice(),
                                       -dbg_fSimp_Gummi_Speed, dbg_fSimp_Gummi_Speed);
    float fTurn = dbg_fSimp_Gummi_TurnSpeed * xInputScale.x * Asura_Timers::GetGameTimeSlice();
    xOri.y += fTurn;
    m_fOrientY = xOri.y;

    Asura_Quat xQuat(xOri);
    ProcessNewPositionAndOrientationData(*m_pxDynamicObject->GetPosition(), xQuat,
                                         Asura_Timers::GetServerAbsoluteTime());
    GetShapeInstance()->SetNewPosAndOri(m_xCurrentPosition, m_xCurrentOrientation);

    xLinV.Zero();
    xLinV.z = m_fGummiSpeed;
    xLinV = xLinV * GetShapeInstance()->m_xOri;
    m_pxDynamicObject->SetLinVelocity(xLinV);

    if (!m_uHeliumOneShotAnim || m_bGummiFlinching) {
        if (m_bGummiBlast && m_fGummi >= dbg_fSimp_Homer_GummiBlastCost) {
            uAnim = 10;
            if (m_fGummiSpeed > 0.1f)
                uAnim = 11;
            bAnimLooped = false;
            bAnimMovement = true;
            Asura_PFX_Entity_Effect::Create(*GetCurrentPosition() + Asura_Vector_3(0.0f, -1.0f, 0.0f),
                                            Asura_Vector_3(0.0f, -1.0f, 0.0f), 0xfc832184, 0, 15);    // "Gen_Gummy_explode_E"
            m_bRequestGummiBlast = true;
        } else if (m_bGummiShoot && m_fGummi >= dbg_fSimp_Homer_GummiShotCost) {
            uAnim = 12;
            if (m_fGummiSpeed > 0.1f)
                uAnim = 13;
            bAnimLooped = false;
            Simp_Msg_FireProjectile *pxData;
            Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
            if (pxMessage) {
                pxData = (Simp_Msg_FireProjectile *)pxMessage->m_pData;
                if (pxData) {
                    pxData->m_xDirection.Zero();
                    float fTargetAngle = m_fTargetAngle;
                    pxData->m_xDirection.x = sin(fTargetAngle);
                    pxData->m_xDirection.z = cos(fTargetAngle);
                    pxData->m_xPosition = m_apxHeliumBallAttaches[0]->GetPosition();
                    pxData->m_xPosition.y -= 0.25f;
                    pxData->m_fSpeed = 1.0f;
                    pxData->m_fPower = 1.0f;
                    pxData->m_eType = SIMP_PROJECTILE_GUMMI;
                    pxData->m_uTarget = m_uTargetGuid;
                    Asura_PFX_Entity_Effect::Create(pxData->m_xPosition, pxData->m_xDirection, 0x8a1d5cf1, 0, 15);    // "Gen_Gummy_Muzz_E"
                }
                Send(pxMessage, Guid);
            }
            Asura_Message *pxDrainMessage = Asura_Network::CreateMessage(SIMP_MSGID_HOMER_DRAIN, sizeof(Simp_Msg_HomerDrain), 0, 0);
            if (pxDrainMessage) {
                Simp_Msg_HomerDrain *pxDrain = (Simp_Msg_HomerDrain *)pxDrainMessage->m_pData;
                if (pxDrain) {
                    pxDrain->m_fAmount = dbg_fSimp_Homer_GummiShotCost;
                    pxDrain->m_eBallState = SIMP_HOMER_GUMMI;
                    Send(pxDrainMessage, GetGuid());
                }
            }
        }
    }

    if (!uAnim) {
        if (Asura_Maths::Abs(m_fGummiSpeed) > 3.0f)
            uAnim = 4;
        else if (Asura_Maths::Abs(m_fGummiSpeed) > 0.5f)
            uAnim = 3;
        else if (fTurn > 0.0f)
            uAnim = 2;
        else if (fTurn < 0.0f)
            uAnim = 1;
    }

    bool bStartAnim = true;
    if (HasHeliumOneShotAnim(this)) {
        if (bAnimLooped && m_pxHeliumBall) {
            Asura_AnimationController_Animation *pxCurrent =
                m_pxHeliumBall->GetControllerAnimationFromHash(m_uHeliumOneShotAnim);
            if (pxCurrent && !pxCurrent->IsFinished())
                bStartAnim = false;
        }
        if (bStartAnim)
            m_uHeliumOneShotAnim = 0;
    }
    if (bStartAnim)
        m_bGummiFlinching = false;
    if (bStartAnim) {
        Asura_AnimationController_Animation *pxNewAnim =
            PlayHeliumAnim(uAnim, (bAnimMovement ? 0x1000000 : 0) | (bAnimLooped ? 0x10000 : 0), 0.2f, !bAnimLooped,
                           0, 0xf9d200af);
        if (pxNewAnim) {
            if (uAnim == 3 || uAnim == 4)
                pxNewAnim->SetReversed(m_fGummiSpeed < 0.0f);
            if (!bAnimLooped)
                m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;
        }
    }
}

// Server's report of a gummi shot hit: the heading it came from and the damage it did.
struct Simp_Msg_HomerGummiHit {
    float m_fHeading;
    float m_fDamage;
};

// Homerball impulses are gathered and applied in the next dynamics update. Client update positions him (first one
// also places the physics object). Hit on Gummi Homer -> flinch for the side it came from (big flinch for heavy
// hits). A deferred-movement message in a ball form is held until he's out of it.
bool Simp_ClientEntity_Homer::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_IMPULSE: {
        const Simp_Msg_Impulse *pxImpulse = (const Simp_Msg_Impulse *)pxMessage->m_pData;
        if (!pxImpulse)
            return false;
        if (IsFatBall()) {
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
                m_xPendingImpulse += xImpulse;
            }
            return true;
        }
        return Simp_ClientEntity_Player::HandleMessage(pxMessage);
    }
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_Homer_ClientUpdate *pxUpdate = (const Simp_Message_Homer_ClientUpdate *)pxMessage->m_pData;
        if (pxUpdate) {
            pxUpdate->Extract_Homer(this, pxMessage->GetSentTime());
            ProcessClientUpdate(pxUpdate, pxMessage->GetSentTime(), !m_bDoneInitialUpdate);
            if (!m_bDoneInitialUpdate) {
                m_pxDynamicObject->SetPosition(*GetCurrentPosition());
                m_pxDynamicObject->SetOrientation(*GetCurrentOrientation());
                m_bDoneInitialUpdate = true;
            }
        }
        return true;
    }
    case SIMP_MSGID_HOMER_GUMMI_HIT:
        if (IsGummi()) {
            const Simp_Msg_HomerGummiHit *pxHit = (const Simp_Msg_HomerGummiHit *)pxMessage->m_pData;
            if (pxHit) {
                float fRelativeOri = Asura_Maths::RadiansToZeroCentredRange(pxHit->m_fHeading - m_fOrientY);
                bool bHeavy = pxHit->m_fDamage >= 200.0f;
                Asura_AnimationController_Animation *pxNewAnim;
                if (abs(fRelativeOri <= 0.78539819f))
                    pxNewAnim = PlayHeliumAnim(bHeavy ? 14 : 18, 0, 0.2f, false, 0, 0xf9d200af);
                else if (abs(fRelativeOri >= 2.3561945f))
                    pxNewAnim = PlayHeliumAnim(bHeavy ? 15 : 19, 0, 0.2f, false, 0, 0xf9d200af);
                else if (fRelativeOri > 0.0f)
                    pxNewAnim = PlayHeliumAnim(bHeavy ? 16 : 20, 0, 0.2f, false, 0, 0xf9d200af);
                else
                    pxNewAnim = PlayHeliumAnim(bHeavy ? 17 : 21, 0, 0.2f, false, 0, 0xf9d200af);
                if (pxNewAnim) {
                    m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;
                    m_bGummiFlinching = true;
                }
            }
        }
        return true;
    case SIMP_MSGID_MOVE_START:
        if (IsInBall() || IsGummi()) {
            const unsigned int *puData = (const unsigned int *)pxMessage->m_pData;
            if (puData && puData[1] == 0x540f6026) {    // "Simp_Move_DeathVolume"
                if (!m_pxDeferredMovementMessage)
                    m_pxDeferredMovementMessage = Asura_Network::DuplicateMessage(pxMessage, false);
                return true;
            }
        }
        break;
    }
    return Simp_ClientEntity_Player::HandleMessage(pxMessage);
}

// The ball forms and Gummi Homer play their own animations.
void Simp_ClientEntity_Homer::UpdateMotionAnims()
{
    if (!IsInBall() && !IsGummi())
        Simp_ClientEntity_Player::UpdateMotionAnims();
}

// Owner's controls. If the current move allows, the ball / helium / gummi buttons request whichever forms are
// unlocked (else the requests are dropped). Gummi shot, blast and charge buttons copied. Ball form with tilt control,
// or Heartburn: player commands use the tilt. No punches in ball forms or as Gummi Homer; Gummi Homer doesn't jump.
void Simp_ClientEntity_Homer::UpdateCommandData()
{
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    if (pxPlayer) {
        const Simp_Player_ControlData *pxControlData = pxPlayer->GetControlData();
        if (pxControlData) {
            if (!Simp_Game_Core::IsPaused()) {
                if (!m_pxMovementSystem || !m_pxMovementSystem->IsMoveInProgress() ||
                    m_pxMovementSystem->m_pxCurrentMove->m_uHash == 0x6bf41327) {    // "Simp_Move_Melee_Idle"
                    m_bHomerballRequested =
                        pxControlData->m_bHomerball && Simp_PlayerUpgrades::m_xFlags.m_bHomerballPermitted;
                    m_bHeliumRequested =
                        pxControlData->m_bHelium && Simp_PlayerUpgrades::m_xFlags.m_bHeliumHomerPermitted;
                    m_bGummiRequested =
                        pxControlData->m_bGummi && Simp_PlayerUpgrades::m_xFlags.m_bGummiHomerPermitted;
                } else {
                    m_bHomerballRequested = false;
                    m_bHeliumRequested = false;
                    m_bGummiRequested = false;
                }
            }
            m_bGummiShoot = pxControlData->m_bGummiShoot;
            m_bGummiBlast = pxControlData->m_bGummiBlast;
            if (pxControlData->m_bCharge)
                m_bChargeRequested = true;
            else
                m_bChargeRequested = false;

            UpdatePlayerCommandData((dbg_bUseTilt && IsInBall()) ||
                                    Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING);

            if (IsInBall() || IsGummi())
                RequestPunch(false);
            if (m_eBallState == SIMP_HOMER_GUMMI)
                m_bJumpRequested = false;
        }
    }
}

// Shadow effect is only drawn for the ball forms and Gummi Homer. The Homerball's shadow grows as it squashes.
float Simp_ClientEntity_Homer::GetShadowPFXScale()
{
    if (!IsInBall() && !IsGummi())
        return -1.0f;
    if (IsInBall())
        return 5.0f * (1.0f + 0.5f * m_fSlamSquishCoefficient);
    return 5.0f;
}

// Ball sweeps a box from its pos along its velocity (slamming or w/o a physics object: a box at the ground below it).
// Every physical object in it that isn't friendly to Homer is tested against each swept position, latest first. First
// position within reach of the object's box hits it, at most once every 2s per object (8 most recent hits remembered,
// oldest replaced), if the line to it is clear.
static inline void ScaleBox(Asura_Bounding_Box &xBox, const Asura_Vector_3 &xScale)
{
    xBox.MinX *= xScale.x;
    xBox.MinY *= xScale.y;
    xBox.MinZ *= xScale.z;
    xBox.MaxX *= xScale.x;
    xBox.MaxY *= xScale.y;
    xBox.MaxZ *= xScale.z;
}

void Simp_ClientEntity_Homer::DealHomerballDamage(float fRadius)
{
    unsigned int uNumPositions = 1;
    Asura_Vector_3 axPositions[5];
    axPositions[0] = *GetCurrentPosition();
    Asura_Bounding_Box xBB;
    if (m_bSlamming || !m_pxDynamicObject) {
        axPositions[0].y = GetShadowYPosition(0, 0.0f);
        xBB.SetToPoint(axPositions[0]);
    } else {
        Asura_Vector_3 xLinV;
        Asura_Vector_3 xRotV;
        m_pxDynamicObject->GetVelocities(xLinV, xRotV);
        float fTimeStep = 0.3f * Asura_Timers::GetGameTimeSlice();
        for (int i = 1; i < 5; i++)
            axPositions[i] = axPositions[i - 1] + xLinV * fTimeStep;
        uNumPositions = 5;
        xBB.SetToPoint(axPositions[0]);
        xBB.Set(axPositions[4]);
    }
    xBB.Grow(fRadius);

    Asura_Physics_Broadphase_Query xQuery;
    xQuery.MakeQuery(xBB, true, true, true, true);
    Simp_ServerEntity_Actor *pxHomerActor = Simp_ServerEntity_Actor::FindEntity(Guid);
    const Asura_Physics_Broadphase_Entry *pxEntry = xQuery.GetFirstEntry();
    while (pxEntry) {
        if (pxEntry->GetInstance()) {
            Simp_ClientEntity_PhysicalObject *pxObject =
                Simp_ClientEntity_PhysicalObject::FindEntity(pxEntry->GetInstance()->GetAssociatedEntityGuid());
            if (pxObject && pxObject->Guid != Guid) {
                Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(pxObject->Guid);
                if (!pxHomerActor || !pxTargetActor ||
                    (pxHomerActor->m_aeAllegianceReaction[pxTargetActor->m_eAllegiance] !=
                         SIMP_ALLEGIANCE_REACTION_PEACEFUL &&
                     pxTargetActor->m_bIsActive)) {
                    Asura_Bounding_Box xTargetBB;
                    xTargetBB.Zero();
                    xTargetBB.Grow(1.0f);
                    ScaleBox(xTargetBB, pxEntry->GetInstance()->GetHalfExtents());
                    for (int i = uNumPositions - 1; i >= 0; i--) {
                        Asura_Vector_3 xTargetToHomerball = axPositions[i] - pxEntry->GetInstance()->GetCentreOfMass();
                        xTargetToHomerball = pxObject->GetCurrentOrientation()->ApplyTranspose(xTargetToHomerball);
                        Asura_Vector_3 xHomerballToTarget;
                        xTargetBB.CalcMinVectorIntoBox(xTargetToHomerball, xHomerballToTarget);
                        if (xHomerballToTarget.MagnitudeSquared() < fRadius * fRadius) {
                            bool bDealDamage = false;
                            unsigned int uSlot = 8;
                            for (unsigned int u = 0; u < 8; u++) {
                                if (m_auHomerballHitGuids[u] == pxEntry->GetInstance()->GetAssociatedEntityGuid()) {
                                    uSlot = u;
                                    break;
                                }
                            }
                            if (uSlot == 8 ||
                                m_afHomerballHitTimes[uSlot] + 2.0f < Asura_Timers::GetLocalScaledTime()) {
                                bDealDamage = true;
                                if (uSlot == 8) {
                                    float fOldest = 1e30f;
                                    for (unsigned int u = 0; u < 8; u++) {
                                        if (m_afHomerballHitTimes[u] < fOldest) {
                                            fOldest = m_afHomerballHitTimes[u];
                                            uSlot = u;
                                        }
                                    }
                                }
                            }
                            if (uSlot != 8) {
                                m_auHomerballHitGuids[uSlot] = pxEntry->GetInstance()->GetAssociatedEntityGuid();
                                m_afHomerballHitTimes[uSlot] = Asura_Timers::GetLocalScaledTime();
                            }
                            if (bDealDamage) {
                                xHomerballToTarget = xHomerballToTarget * *pxObject->GetCurrentOrientation();
                                float fDistance = xHomerballToTarget.Normalise();
                                Asura_LOS_InputData xLOS;
                                xLOS.Initialise(axPositions[0], xHomerballToTarget, pxObject->Guid, fDistance, false,
                                                Simp_Physics::GetDefaultFlagsOfPolysToIgnore());
                                if (Simp_LOS::TestAgainstEnvironmentAndStatics(&xLOS)->m_fDistanceToIntersection >=
                                    fDistance)
                                    Simp_Damage_System::DealDamage(Guid, pxObject->Guid, xHomerballToTarget,
                                                                   Simp_Damage_System::s_fBallDamage,
                                                                   SIMP_DT_HOMERBALL, 0, 0,
                                                                   Asura_Maths::ZeroVector3, 1);
                            }
                            break;
                        }
                    }
                }
            }
        }
        pxEntry = pxEntry->GetNextEntry();
    }
}

const Asura_Vector_3 *Simp_ClientEntity_Homer::GetRenderPosition() const
{
    if (IsInBall())
        return Asura_Entity_Renderable::GetCurrentPosition();
    return Simp_ClientEntity_Actor::GetCurrentPosition();
}

const Asura_Matrix_3x3 *Simp_ClientEntity_Homer::GetRenderOrientation() const
{
    if (IsInBall())
        return Asura_Entity_Renderable::GetCurrentOrientation();
    return Simp_ClientEntity_Actor::GetCurrentOrientation();
}

// True if Homer's model wears the given skin (his costumes change the ball and attachment models).
static inline bool IsWearingSkin(Simp_ClientEntity_Homer *pxHomer, unsigned int uSkinHash)
{
    if (pxHomer->GetShapeInstance()->GetAnimation() &&
        pxHomer->GetShapeInstance()->GetAnimation()->GetSkinHashID() == uSkinHash)
        return true;
    return false;
}

// Homer's costumes: GI Homer, Anime Homer and NeverQuest Homer.
#define SIMP_HOMER_SKIN_GI 0xe312b12e
#define SIMP_HOMER_SKIN_JAPAN 0xbc60ec3a
#define SIMP_HOMER_SKIN_LINK 0x692d7146

// Changes Homer's form. Bounding box must fit at his position first (leaving the Homerball uses the server's ball
// position instead). Leaving Gummi/Helium Homer w/o force: waits for the current one-shot anim, plays the leaving
// anim once and returns; the change happens on a later call.
// Then the old form is undone (Homerball stops its sound and levels the physics object; Helium/Gummi drop their
// anims) and the new one set up. Back on foot, a dazed Homer leaving Gummi/Helium is knocked over. Homerball, Helium
// and Gummi create (or reskin) their models and attachments for the costume, start their anim, and set the physics
// object's elasticity, drag and gravity. Last, the entity takes the physics object's pos and orientation, and a
// movement message held back in a ball form is passed on.
void Simp_ClientEntity_Homer::ChangeBallState(SIMP_HOMER_STATE eBallState, bool bForce)
{
    if (!m_xShapeInstance.GetAnimation())
        return;

    SIMP_BB_TYPE eOldBBType = m_eBoundingBoxType;
    bool bUseServerPosition = false;
    SIMP_BB_TYPE eNewBBType = eOldBBType;
    switch (eBallState) {
    case SIMP_HOMER_ON_FOOT:
        eNewBBType = SIMP_BB_TYPE_FAT_ADULT;
        bUseServerPosition = m_eBallState == SIMP_HOMER_FAT_BALL;
        break;
    case SIMP_HOMER_FAT_BALL:
        eNewBBType = SIMP_BB_TYPE_HOMERBALL;
        break;
    case SIMP_HOMER_GUMMI:
        eNewBBType = SIMP_BB_TYPE_GUMMI_HOMER;
        bUseServerPosition = true;
        break;
    case SIMP_HOMER_HELIUM_BALL:
        eNewBBType = SIMP_BB_TYPE_HELIUM_HOMER;
        break;
    case SIMP_HOMER_FIRE_BALL:
        eNewBBType = SIMP_BB_TYPE_HOMERBALL;
        break;
    }

    Asura_Vector_3 xCurrentPos = *GetCurrentPosition();
    if (bUseServerPosition && eBallState == SIMP_HOMER_ON_FOOT) {
        Simp_ServerEntity_Homer *pxServerHomer = Simp_ServerEntity_Homer::FindEntity(Guid);
        if (pxServerHomer)
            xCurrentPos = pxServerHomer->m_xBallPosition;
    } else if (!TestBBChange(eOldBBType, eNewBBType, xCurrentPos, bUseServerPosition)) {
        m_bLeavingBallState = true;
        return;
    }

    if (!bForce && (IsGummi() || IsHeliumBall())) {
        m_bBallStateChangePending = true;
        if (HasHeliumOneShotAnim(this)) {
            Asura_AnimationController_Animation *pxCurrent =
                m_pxHeliumBall ? m_pxHeliumBall->GetControllerAnimationFromHash(m_uHeliumOneShotAnim) : 0;
            if (pxCurrent) {
                switch (m_eBallState) {
                default:
                    return;
                case SIMP_HOMER_GUMMI:
                    if (pxCurrent->m_uAnimationHash != m_pxGummiAnimTable->GetAnimID(0, 31, 0))
                        return;
                    break;
                case SIMP_HOMER_HELIUM_BALL:
                    if (pxCurrent->m_uAnimationHash != m_pxGummiAnimTable->GetAnimID(0, 12, 0))
                        return;
                    break;
                }
            }
        }
        if (!m_bLeavingBallState) {
            Asura_AnimationController_Animation *pxNewAnim;
            if (m_eBallState == SIMP_HOMER_HELIUM_BALL) {
                pxNewAnim = PlayHeliumAnim(11, 0, 0.2f, false, 0, 0xf9d200af);
                if (pxNewAnim)
                    m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;
            } else {
                Asura_PFX_Entity_Effect::Create(*GetCurrentPosition() + Asura_Vector_3(0.0f, -1.0f, 0.0f),
                                                Asura_Vector_3(0.0f, -1.0f, 0.0f), 0x00949b6a, 0, 15);   // "Gummi_Trans_E"
                pxNewAnim = PlayHeliumAnim(28, 0, 0.2f, false, 0, 0xf9d200af);
                if (pxNewAnim)
                    m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;
            }
            m_bLeavingBallState = true;
            return;
        }
    } else if (bForce && m_eBallState == SIMP_HOMER_GUMMI) {
        Asura_PFX_Entity_Effect::Create(*GetCurrentPosition() + Asura_Vector_3(0.0f, -1.0f, 0.0f),
                                        Asura_Vector_3(0.0f, -1.0f, 0.0f), 0x00949b6a, 0, 15);   // "Gummi_Trans_E"
    }

    m_bBallStateChangePending = false;
    m_bLeavingBallState = false;
    m_bGummiFlinching = false;
    m_fTimeOffFloor = 0.0f;

    if (m_eBallState != eBallState) {
        switch (m_eBallState) {
        case SIMP_HOMER_ON_FOOT:
            RemoveAllAnimations();
            break;
        case SIMP_HOMER_FAT_BALL: {
            if (eBallState != m_eBallState) {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa9493aee, false);    // "code_homer_change_from_homerball"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                Asura_Sound_Event_System::Stop(m_uHomerballRollSoundLoopHandle);
                Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_HOMER_FATBALLLEAVE);
            }
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(*m_pxDynamicObject->GetOrientation());
            xEuler.x = xEuler.z = 0.0f;
            m_pxDynamicObject->SetOrientationFromEuler(xEuler);
            break;
        }
        case SIMP_HOMER_GUMMI:
            if (m_pxHeliumBall) {
                m_pxHeliumBall->m_xRootControllerGroup.DestroyAllChildControllers();
                for (unsigned int u = 0; u < 3; u++) {
                    if (m_apxHeliumBallAttaches[u])
                        m_apxHeliumBallAttaches[u]->m_xRootControllerGroup.DestroyAllChildControllers();
                }
            }
            break;
        case SIMP_HOMER_HELIUM_BALL: {
            if (m_pxHeliumBall) {
                m_pxHeliumBall->m_xRootControllerGroup.DestroyAllChildControllers();
                for (unsigned int u = 0; u < 3; u++) {
                    if (m_apxHeliumBallAttaches[u])
                        m_apxHeliumBallAttaches[u]->m_xRootControllerGroup.DestroyAllChildControllers();
                }
            }
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(*m_pxDynamicObject->GetOrientation());
            xEuler.x = xEuler.z = 0.0f;
            m_pxDynamicObject->SetOrientationFromEuler(xEuler);
            break;
        }
        }
        if (!xCurrentPos.ApproximatelyEquals(*GetCurrentPosition(), 1e-6f))
            m_pxDynamicObject->TeleportTo(xCurrentPos);
        PreventJump();
    }

    SIMP_HOMER_STATE eOldState = m_eBallState;
    m_eBallState = eBallState;
    switch (eBallState) {
    case SIMP_HOMER_ON_FOOT:
        ResetAnimations(true);
        if (m_bIsDazed && (eOldState == SIMP_HOMER_GUMMI || eOldState == SIMP_HOMER_HELIUM_BALL)) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
            if (pxMessage) {
                Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMessage->GetData();
                if (pxStart) {
                    const float *pfForward = GetCurrentOrientation()->Element[2];
                    Asura_Vector_3 xDirection;
                    xDirection.x = -pfForward[0];
                    xDirection.y = -pfForward[1];
                    xDirection.z = -pfForward[2];
                    pxStart->m_bFromPlayerSystem = false;
                    pxStart->m_uID = 0xdf352b2f;    // "Simp_Move_HeavyFlinch"
                    pxStart->m_uMsgFlags = 0;
                    pxStart->m_uStartFlags = 0;
                    pxStart->m_bForceAbort = true;
                    pxStart->m_xDirection = xDirection;
                }
            }
            m_pxMovementSystem->HandleMessage(pxMessage);
            Asura_Network::DestroyMessage(pxMessage);
        }
        m_fChargeTimer = m_fSlamSquishTimer = 0.0f;
        m_bSlamming = m_bCharging = false;
        UseExternalControlObject(false);
        m_pxDynamicObject->SetElasticity(0.5f);
        m_pxDynamicObject->SetAngularDrag(0.01f);
        m_pxDynamicObject->SetDrag(0.001f);
        break;

    case SIMP_HOMER_FIRE_BALL:
    case SIMP_HOMER_FAT_BALL: {
        if (!m_pxHomerBall) {
            m_pxHomerBall = new Simp_Homer_Homerball(IsWearingSkin(this, SIMP_HOMER_SKIN_GI)      ? 0x5facd84f    // "homerball_GI"
                                                     : IsWearingSkin(this, SIMP_HOMER_SKIN_JAPAN) ? 0xd3506579    // "Homerball_Japan"
                                                     : IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)  ? 0x27da5427    // "Homerball_Link"; "homerball_Link"
                                                                                                  : 0x7f44bbf2);    // "HomerBall"; "homerball"
            Asura_Animation *pxBallAnimation = m_pxHomerBall->m_pxHomerballAnimation;
            if (pxBallAnimation && IsWearingSkin(this, SIMP_HOMER_SKIN_GI)) {
                Asura_Animation *pxNewAnimation = new Asura_Animation(0x2ba37403);    // "homerball_GI_Flask"
                if (pxNewAnimation)
                    pxBallAnimation->LinkAnimation(pxNewAnimation, 0x655004c6, true, 50024);    // "helium_flask"
                pxNewAnimation = new Asura_Animation(0x5a0ea481);    // "homerball_GI_pouchL"
                if (pxNewAnimation)
                    pxBallAnimation->LinkAnimation(pxNewAnimation, 0x55f42c1e, true, 50025);    // "helium_pouchL"
                pxNewAnimation = new Asura_Animation(0x5a0ea487);    // "homerball_GI_pouchR"
                if (pxNewAnimation)
                    pxBallAnimation->LinkAnimation(pxNewAnimation, 0x55f42c24, true, 50026);    // "helium_pouchR"
                int iTexID = Asura_Texture_Management::GetIndexFromHashID(0x849ef039);    // "/characters/homer_gi/homer_gi"; "/characters/homer_gi/homer_gi.tga"
                if (iTexID != -1)
                    pxBallAnimation->SetAnimTexID(iTexID);
            }
            if (pxBallAnimation && IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)) {
                Asura_Animation *pxNewAnimation = new Asura_Animation(0x343749cc);    // "Homerball_Link_buckle"; "homerball_link_buckle"
                if (pxNewAnimation)
                    pxBallAnimation->LinkAnimation(pxNewAnimation, 0x343749cc, true, 50027);    // "Homerball_Link_buckle"; "homerball_link_buckle"
                pxNewAnimation = new Asura_Animation(0x4f764731);    // "Homerball_link_pack"; "homerball_link_pack"
                if (pxNewAnimation)
                    pxBallAnimation->LinkAnimation(pxNewAnimation, 0x4f764731, true, 50028);    // "Homerball_link_pack"; "homerball_link_pack"
            }
        } else {
            m_pxHomerBall->Reset();
        }
        m_fAirborneTimer = 0.0f;
        m_fChargeLaunchGraceTimer = 0.0f;
        UseExternalControlObject(false);
        if (eOldState != SIMP_HOMER_FAT_BALL && eOldState != SIMP_HOMER_HELIUM_BALL) {
            m_pxDynamicObject->SetOrientationFromEuler(Asura_Euler_3(0.0f, m_fOrientY, 0.0f));
        }
        m_pxDynamicObject->SetElasticity(0.05f);
        m_pxDynamicObject->SetAngularDrag(0.1f);
        m_pxDynamicObject->SetGravityScale(2.0f);
        m_pxDynamicObject->SetDrag(0.001f);
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x97d3c0bf, false);    // "code_homer_change_to_homerball"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        if (m_pxHomerballRollSoundLoop) {
            m_fHomerballRollSoundLoopVolume = 0.0f;
            Asura_Sound_Event_System::PlayEvent(m_pxHomerballRollSoundLoop, &m_uHomerballRollSoundLoopHandle,
                                                GetCurrentPosition(), m_fHomerballRollSoundLoopVolume);
            m_fHomerballRollSoundLoopUpdateTimer = 0.0f;
        }
        m_bHomerballStationary = false;
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_HOMER_FATBALL);
        break;
    }

    case SIMP_HOMER_HELIUM_BALL: {
        bool bLinkAttachments = false;
        if (m_pxHeliumBall) {
            if (m_eLastBallState != SIMP_HOMER_HELIUM_BALL) {
                m_pxHeliumBall->DestroyAllControllers();
                m_pxHeliumBall->UnlinkAllAnimations(false);
                if (IsWearingSkin(this, SIMP_HOMER_SKIN_GI)) {
                    m_apxHeliumBallAttaches[0]->SetSkin(0x18ca0d1c, false);    // "homer_GI_helium_head"
                    m_apxHeliumBallAttaches[1]->SetSkin(0x18c710cc, false);    // "homer_GI_helium_armL"
                    m_apxHeliumBallAttaches[2]->SetSkin(0x18c710d2, false);    // "homer_GI_helium_armR"
                } else if (IsWearingSkin(this, SIMP_HOMER_SKIN_JAPAN)) {
                    m_apxHeliumBallAttaches[0]->SetSkin(0x2cd147ba, false);    // "homer_helium_Japan_head"
                    m_apxHeliumBallAttaches[1]->SetSkin(0x2cce4b6a, false);    // "homer_helium_Japan_armL"
                    m_apxHeliumBallAttaches[2]->SetSkin(0x2cce4b70, false);    // "homer_helium_Japan_armR"
                } else if (IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)) {
                    m_apxHeliumBallAttaches[0]->SetSkin(0xbce465a4, false);    // "homer_helium_Link_head"
                    m_apxHeliumBallAttaches[1]->SetSkin(0xbce16954, false);    // "homer_helium_link_armL"; "homer_helium_Link_arml"
                    m_apxHeliumBallAttaches[2]->SetSkin(0xbce1695a, false);    // "homer_helium_link_armR"
                } else {
                    m_apxHeliumBallAttaches[0]->SetSkin(0xf634c3e1, false);    // "homer_helium_head"
                    m_apxHeliumBallAttaches[1]->SetSkin(0xf631c791, false);    // "homer_helium_ArmL"
                    m_apxHeliumBallAttaches[2]->SetSkin(0xf631c797, false);    // "homer_helium_armR"; "homer_helium_ArmR"
                }
                bLinkAttachments = true;
            }
        } else {
            m_pxHeliumBall = new Asura_Animation(IsWearingSkin(this, SIMP_HOMER_SKIN_GI)      ? 0x5facd84f    // "homerball_GI"
                                                 : IsWearingSkin(this, SIMP_HOMER_SKIN_JAPAN) ? 0xd3506579    // "Homerball_Japan"
                                                 : IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)  ? 0x27da5427    // "Homerball_Link"; "homerball_Link"
                                                                                              : 0x7f44bbf2);    // "HomerBall"; "homerball"
            if (IsWearingSkin(this, SIMP_HOMER_SKIN_GI)) {
                m_apxHeliumBallAttaches[0] = new Asura_Animation(0x18ca0d1c);    // "homer_GI_helium_head"
                m_apxHeliumBallAttaches[1] = new Asura_Animation(0x18c710cc);    // "homer_GI_helium_armL"
                m_apxHeliumBallAttaches[2] = new Asura_Animation(0x18c710d2);    // "homer_GI_helium_armR"
            } else if (IsWearingSkin(this, SIMP_HOMER_SKIN_JAPAN)) {
                m_apxHeliumBallAttaches[0] = new Asura_Animation(0x2cd147ba);    // "homer_helium_Japan_head"
                m_apxHeliumBallAttaches[1] = new Asura_Animation(0x2cce4b6a);    // "homer_helium_Japan_armL"
                m_apxHeliumBallAttaches[2] = new Asura_Animation(0x2cce4b70);    // "homer_helium_Japan_armR"
            } else if (IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)) {
                m_apxHeliumBallAttaches[0] = new Asura_Animation(0xbce465a4);    // "homer_helium_Link_head"
                m_apxHeliumBallAttaches[1] = new Asura_Animation(0xbce16954);    // "homer_helium_link_armL"; "homer_helium_Link_arml"
                m_apxHeliumBallAttaches[2] = new Asura_Animation(0xbce1695a);    // "homer_helium_link_armR"
            } else {
                m_apxHeliumBallAttaches[0] = new Asura_Animation(0xf634c3e1);    // "homer_helium_head"
                m_apxHeliumBallAttaches[1] = new Asura_Animation(0xf631c791);    // "homer_helium_ArmL"
                m_apxHeliumBallAttaches[2] = new Asura_Animation(0xf631c797);    // "homer_helium_armR"; "homer_helium_ArmR"
            }
            bLinkAttachments = true;
        }
        m_eLastBallState = SIMP_HOMER_HELIUM_BALL;

        if (bLinkAttachments) {
            if (m_apxHeliumBallAttaches[0]) {
                Simp_SpecialFX::CopyLineID(m_apxHeliumBallAttaches[0], m_pxHeliumBall);
                m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[0], 0x0030cde0, true, 50029);   // "head"
            }
            if (m_apxHeliumBallAttaches[1]) {
                Simp_SpecialFX::CopyLineID(m_apxHeliumBallAttaches[1], m_pxHeliumBall);
                m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[1], 0xf2be565d, true, 50030);    // "helium_armL"
            }
            if (m_apxHeliumBallAttaches[2]) {
                Simp_SpecialFX::CopyLineID(m_apxHeliumBallAttaches[2], m_pxHeliumBall);
                m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[2], 0xf2be5663, true, 50031);    // "helium_armR"
            }
            if (IsWearingSkin(this, SIMP_HOMER_SKIN_GI)) {
                if (!m_apxHeliumBallAttaches[3])
                    m_apxHeliumBallAttaches[3] = new Asura_Animation(0x2ba37403);    // "homerball_GI_Flask"
                if (m_apxHeliumBallAttaches[3])
                    m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[3], 0x655004c6, true, 50024);    // "helium_flask"
                if (!m_apxHeliumBallAttaches[4])
                    m_apxHeliumBallAttaches[4] = new Asura_Animation(0x5a0ea481);    // "homerball_GI_pouchL"
                if (m_apxHeliumBallAttaches[4])
                    m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[4], 0x55f42c1e, true, 50025);    // "helium_pouchL"
                if (!m_apxHeliumBallAttaches[5])
                    m_apxHeliumBallAttaches[5] = new Asura_Animation(0x5a0ea487);    // "homerball_GI_pouchR"
                if (m_apxHeliumBallAttaches[5])
                    m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[5], 0x55f42c24, true, 50026);    // "helium_pouchR"
            }
            if (IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)) {
                if (!m_apxHeliumBallAttaches[3])
                    m_apxHeliumBallAttaches[3] = new Asura_Animation(0x343749cc);    // "Homerball_Link_buckle"; "homerball_link_buckle"
                if (m_apxHeliumBallAttaches[3])
                    m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[3], 0x343749cc, true, 50027);    // "Homerball_Link_buckle"; "homerball_link_buckle"
                if (!m_apxHeliumBallAttaches[4])
                    m_apxHeliumBallAttaches[4] = new Asura_Animation(0x4f764731);    // "Homerball_link_pack"; "homerball_link_pack"
                if (m_apxHeliumBallAttaches[4])
                    m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[4], 0x4f764731, true, 50028);    // "Homerball_link_pack"; "homerball_link_pack"
            }
        }

        m_pxHeliumBall->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        if (m_apxHeliumBallAttaches[0])
            m_apxHeliumBallAttaches[0]->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        if (m_apxHeliumBallAttaches[1])
            m_apxHeliumBallAttaches[1]->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        if (m_apxHeliumBallAttaches[2])
            m_apxHeliumBallAttaches[2]->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        m_pxHeliumBall->SetAlpha(1.0f, true);

        m_uHeliumOneShotAnim = 0;
        Asura_AnimationController_Animation *pxNewAnim = PlayHeliumAnim(12, 0, 0.2f, false, 0, 0xf9d200af);
        if (pxNewAnim)
            m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;

        if (IsWearingSkin(this, SIMP_HOMER_SKIN_GI)) {
            m_pxHeliumBall->SetAnimTexID(-1);
        } else if (IsWearingSkin(this, SIMP_HOMER_SKIN_JAPAN)) {
            int iTexID = Asura_Texture_Management::GetIndexFromHashID(0x7c3dc099);    // "/Characters/homer_Helium_japan/homer_Helium_japan"; "/Characters/homer_Helium_japan/homer_Helium_japan.tga"
            if (iTexID != -1)
                m_pxHeliumBall->SetAnimTexID(iTexID);
        } else if (IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)) {
            m_pxHeliumBall->SetAnimTexID(-1);
        } else {
            int iTexID = Asura_Texture_Management::GetIndexFromHashID(0xd7ccf3b9);   // "/characters/homer_helium/homer_helium.tga"
            if (iTexID != -1)
                m_pxHeliumBall->SetAnimTexID(iTexID);
        }

        UseExternalControlObject(false);
        if (eOldState == SIMP_HOMER_ON_FOOT || eOldState == SIMP_HOMER_GUMMI) {
            m_pxDynamicObject->SetOrientationFromEuler(Asura_Euler_3(0.0f, m_fOrientY, 0.0f));
        }
        m_pxDynamicObject->SetElasticity(0.5f);
        m_pxDynamicObject->SetGravityScale(0.5f);
        float fDrag = 0.5f * Asura_Physics_System::GetGravityScalar() * Asura_Physics_System::GetTimeSlice();
        fDrag *= 0.25f;
        m_pxDynamicObject->SetDrag(fDrag);
        m_pxDynamicObject->SetFriction(0.0f);
        m_pxDynamicObject->SetAngularDrag(0.0f);
        break;
    }

    case SIMP_HOMER_GUMMI: {
        bool bLinkAttachments = false;
        if (m_pxHeliumBall) {
            if (m_eLastBallState != SIMP_HOMER_GUMMI) {
                m_pxHeliumBall->DestroyAllControllers();
                m_pxHeliumBall->UnlinkAllAnimations(false);
                m_apxHeliumBallAttaches[0]->SetSkin(0x12d28cd0, false);    // "homer_gummi_head"
                m_apxHeliumBallAttaches[1]->SetSkin(0x12cf9080, false);    // "homer_gummi_armL"
                m_apxHeliumBallAttaches[2]->SetSkin(0x12cf9086, false);    // "homer_gummi_armR"
                bLinkAttachments = true;
            }
        } else {
            m_pxHeliumBall = new Asura_Animation(IsWearingSkin(this, SIMP_HOMER_SKIN_GI)      ? 0x5facd84f    // "homerball_GI"
                                                 : IsWearingSkin(this, SIMP_HOMER_SKIN_JAPAN) ? 0xd3506579    // "Homerball_Japan"
                                                 : IsWearingSkin(this, SIMP_HOMER_SKIN_LINK)  ? 0x27da5427    // "Homerball_Link"; "homerball_Link"
                                                                                              : 0x7f44bbf2);    // "HomerBall"; "homerball"
            m_apxHeliumBallAttaches[0] = new Asura_Animation(0x12d28cd0);    // "homer_gummi_head"
            m_apxHeliumBallAttaches[1] = new Asura_Animation(0x12cf9080);    // "homer_gummi_armL"
            m_apxHeliumBallAttaches[2] = new Asura_Animation(0x12cf9086);    // "homer_gummi_armR"
            bLinkAttachments = true;
        }
        m_eLastBallState = SIMP_HOMER_GUMMI;

        m_uHeliumOneShotAnim = 0;
        Asura_AnimationController_Animation *pxNewAnim = PlayHeliumAnim(31, 8, 0.2f, false, 0, 0xf9d200af);
        if (pxNewAnim) {
            m_uHeliumOneShotAnim = pxNewAnim->m_uControllerHash;
            m_pxHeliumBall->Update(*GetRenderPosition(), *GetRenderOrientation(), 0.0f, 0x2000000);
        }

        if (bLinkAttachments) {
            if (m_apxHeliumBallAttaches[0]) {
                Simp_SpecialFX::CopyLineID(m_apxHeliumBallAttaches[0], m_pxHeliumBall);
                Asura_Matrix_3x3 xBoneOri;
                Asura_Matrix_3x3 xMarkerOri;
                Asura_Vector_3 xBonePos;
                Asura_Vector_3 xMarkerPos;
                m_pxHeliumBall->GetMarkerLocationFromHash(0x8652f484, &xMarkerPos, &xMarkerOri, false, -1);    // "gummi_head"
                m_pxHeliumBall->GetBoneLocation(0, &xBonePos, &xBoneOri, false);
                xBoneOri.Transpose();
                xMarkerOri = xBoneOri * xMarkerOri;
                xMarkerPos -= xBonePos;
                Asura_Quat xMarkerQuat;
                xMarkerQuat.FromMatrix(xMarkerOri);
                m_pxHeliumBall->LinkAnimation_BoneRelativeObjectSpace(m_apxHeliumBallAttaches[0], xMarkerPos,
                                                                      xMarkerQuat, 0, true, 50032);
            }
            if (m_apxHeliumBallAttaches[1]) {
                Simp_SpecialFX::CopyLineID(m_apxHeliumBallAttaches[1], m_pxHeliumBall);
                m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[1], 0x864ff834, true, 50033);    // "gummi_armL"
            }
            if (m_apxHeliumBallAttaches[2]) {
                Simp_SpecialFX::CopyLineID(m_apxHeliumBallAttaches[2], m_pxHeliumBall);
                m_pxHeliumBall->LinkAnimation(m_apxHeliumBallAttaches[2], 0x864ff83a, true, 50034);    // "gummi_armR"
            }
        }

        m_pxHeliumBall->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        if (m_apxHeliumBallAttaches[0])
            m_apxHeliumBallAttaches[0]->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        if (m_apxHeliumBallAttaches[1])
            m_apxHeliumBallAttaches[1]->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        if (m_apxHeliumBallAttaches[2])
            m_apxHeliumBallAttaches[2]->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 0x8001, 0, 0);
        m_pxHeliumBall->SetAlpha(0.95f, true);
        int iGummiTexID = Asura_Texture_Management::GetIndexFromHashID(0xb2094059);   // "/Characters/homer_gummi/Homer_Gummi.tga"
        if (iGummiTexID != -1)
            m_pxHeliumBall->SetAnimTexID(iGummiTexID);

        m_fGummiSpeed = 0.0f;
        m_fGummiAimPitch = 0.0f;
        m_fGummiAimYaw = 0.0f;
        UseExternalControlObject(false);
        m_pxDynamicObject->SetOrientationFromEuler(Asura_Euler_3(0.0f, m_fOrientY, 0.0f));
        m_pxDynamicObject->SetActorJumpVelocity(Asura_Maths::ZeroVector3);
        Asura_PFX_Entity_Effect::Create(*GetCurrentPosition() + Asura_Vector_3(0.0f, -1.0f, 0.0f),
                                        Asura_Vector_3(0.0f, -1.0f, 0.0f), 0x00949b6a, 0, 15);   // "Gummi_Trans_E"
        break;
    }
    }

    Asura_Quat xQuat;
    xQuat.FromMatrix(*m_pxDynamicObject->GetOrientation());
    ProcessNewPositionAndOrientationData(*m_pxDynamicObject->GetPosition(), xQuat,
                                         Asura_Timers::GetServerAbsoluteTime());

    if (m_pxDeferredMovementMessage) {
        if (m_pxMovementSystem)
            m_pxMovementSystem->HandleMessage(m_pxDeferredMovementMessage);
        Asura_Network::DestroyMessage(m_pxDeferredMovementMessage);
        m_pxDeferredMovementMessage = 0;
    }
}

// Plays an anim from the gummi or helium table on the ball and its three attachments, each taking its column of the
// table row. Already playing -> kept unless forced to restart. Tween time -> animated tween, none -> plain blend.
// Stores controller hashes if asked; returns the ball's controller.
Asura_AnimationController_Animation *Simp_ClientEntity_Homer::PlayHeliumAnim(unsigned int uAnimID, unsigned int uFlags,
                                                                             float fTweenTime, bool bForceStart,
                                                                             unsigned int *puHashStore,
                                                                             unsigned int uGroupHash)
{
    if (!m_pxHeliumBall)
        return 0;
    Asura_AnimTable *pxAnimTable = 0;
    if (m_eBallState == SIMP_HOMER_GUMMI)
        pxAnimTable = m_pxGummiAnimTable;
    else if (m_eBallState == SIMP_HOMER_HELIUM_BALL)
        pxAnimTable = m_pxHeliumAnimTable;
    if (!pxAnimTable)
        return 0;

    Asura_AnimationController_Animation *pxAnim = 0;
    unsigned int uDerivedFlags;
    for (unsigned int u = 0; u < 4; u++) {
        Asura_Animation *pxBaseAnim = m_pxHeliumBall;
        if (u)
            pxBaseAnim = m_apxHeliumBallAttaches[u - 1];
        uDerivedFlags = uFlags;
        unsigned int uAnimHashID = pxAnimTable->GetAnimID(0, uAnimID, u);
        if (!uAnimHashID)
            return 0;
        if (uAnimHashID == 3507)
            return 0;
        if (!Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHashID))
            return 0;
        Asura_AnimationController_Animation *pxNewAnim = pxBaseAnim->GetControllerAnimationFromHash(uAnimHashID);
        if (pxNewAnim) {
            if (bForceStart) {
                pxBaseAnim->DestroyController(uAnimHashID);
            } else {
                if (!u)
                    pxAnim = pxNewAnim;
                continue;
            }
        }
        if (pxAnimTable->m_ppxAnimFlags) {
            const Asura_AnimTable_AnimFlags &xFlags = pxAnimTable->GetAnimFlags(0, uAnimID, u);
            if (xFlags.m_bMirrored)
                uDerivedFlags |= 0x40000;
            if (xFlags.m_bReversed)
                uDerivedFlags |= 0x20000;
        }
        Asura_AnimationBlend *pxBlend;
        if (fTweenTime == 0.0f) {
            pxBlend = new Asura_AnimationBlend(1.0f, false);
        } else {
            pxBlend = new Asura_AnimationBlend_AnimatedTween(fTweenTime, 0.0f, false);
            uDerivedFlags |= 8;
        }
        Asura_AnimationController_Group *pxParentGroup = 0;
        if (uGroupHash)
            pxParentGroup = pxBaseAnim->GetControllerGroupFromHash(uGroupHash);
        pxNewAnim = pxBaseAnim->CreateControllerAnimation(uAnimHashID, uDerivedFlags | 1, 16, uAnimHashID, pxBlend,
                                                          pxParentGroup);
        if (pxNewAnim) {
            pxNewAnim->ChangeState(Asura_AnimationController_Animation::PLAYING);
            if (puHashStore)
                puHashStore[u] = pxNewAnim->m_uControllerHash;
        }
        if (!u)
            pxAnim = pxNewAnim;
    }
    return pxAnim;
}

// Thought bubble first. The Homerball updates its attachments' animations from its velocities and draws itself a
// little low with its squash. Helium and Gummi Homer update their model. On foot, Homer draws as a player.
void Simp_ClientEntity_Homer::Render()
{
    if (m_pxThoughtBubble && m_bShowThoughtBubble) {
        UpdateThoughtBubble();
        if (CanShowThoughtBubble())
            m_pxThoughtBubble->Render(this);
    }
    if (IsFatBall()) {
        if (m_pxDynamicObject) {
            Asura_Vector_3 xLinV;
            Asura_Vector_3 xRotV;
            m_pxDynamicObject->GetVelocities(xLinV, xRotV);
            m_pxHomerBall->UpdateAttachmentAnimations(xLinV, xRotV);
        }
        Asura_Vector_3 xRenderPosition = *GetRenderPosition();
        xRenderPosition.y += -0.2f;
        m_pxHomerBall->Render(xRenderPosition, *GetRenderOrientation(), GetGuid(), m_fSlamSquishCoefficient);
        UpdateShadowPFX();
        if (s_bRenderFeetPos)
            RenderFeetPos();
    } else if (IsGummi() || IsHeliumBall()) {
        if (m_pxHeliumBall)
            m_pxHeliumBall->Update(*GetRenderPosition(), *GetRenderOrientation(), -1.0f, 0);
        UpdateShadowPFX();
        if (s_bRenderFeetPos)
            RenderFeetPos();
    } else {
        Simp_ClientEntity_Player::Render();
    }
}

// In a ball form the thought bubble starts half a unit above the camera height over his feet.
bool Simp_ClientEntity_Homer::GetThoughtBubbleSourceScreenPosition(Asura_Vector_2 &xOutPosition,
                                                                   float &fDistanceFromCamera)
{
    if (IsInBall()) {
        Asura_Vector_3 xPos = GetFeetPos() - Asura_Vector_3(0.0f, 0.5f + GetHeightForCamera(), 0.0f);
        if (Asura_Camera::IsSphereInFrustum(xPos, 0.01f) && Asura_Camera::ProjectWorldCoordsToScreenSpace(xPos, true)) {
            xOutPosition.x = xPos.x;
            xOutPosition.y = xPos.y;
            fDistanceFromCamera = (*GetCurrentPosition() - Asura_Camera::GetPosition()).Magnitude();
            return true;
        }
        return false;
    }
    return Simp_ClientEntity_Player::GetThoughtBubbleSourceScreenPosition(xOutPosition, fDistanceFromCamera);
}

void Simp_ClientEntity_Homer::MakeCommandMessageForServer()
{
    Asura_Message *pxMessage =
        Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_COMMAND, sizeof(Simp_ClientEntity_Homer_CommandMessage), 0, 0);
    if (pxMessage) {
        Simp_ClientEntity_Homer_CommandMessage *pxData = (Simp_ClientEntity_Homer_CommandMessage *)pxMessage->m_pData;
        if (pxData) {
            pxData->FillIn_HomerCommand(this);
            Send(pxMessage, Guid);
        }
    }
}

// In a ball form, jump slams (unless charging). The helium jump button also jumps, except in the Homerball.
void Simp_ClientEntity_Homer::UpdateJumpRequest(const Simp_Player_ControlData *pxControlData)
{
    if (IsInBall()) {
        if ((pxControlData->m_bJump && !IsChargeRequested(this) && !m_bCharging) ||
            (pxControlData->m_bHeliumJump && !IsFatBall()))
            m_bJumpRequested = true;
        else
            m_bJumpRequested = false;
    } else {
        Simp_ClientEntity_Player::UpdateJumpRequest(pxControlData);
    }
}

// Gaining calories in a ball form or as Gummi Homer plays the pick-up sound.
void Simp_ClientEntity_Homer::SetCalories(float fCalories)
{
    if ((IsInBall() || IsGummi()) && m_fHomerCalories < fCalories) {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xaca30062, false);
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, m_pxDynamicObject->GetPosition(), 1.0f);
    }
    m_fHomerCalories = fCalories;
}

float Simp_ClientEntity_Homer::GetCalories()
{
    return m_fHomerCalories;
}

// Gaining gummi in a ball form or as Gummi Homer plays the pick-up sound.
void Simp_ClientEntity_Homer::SetGummi(float fGummi)
{
    if ((IsInBall() || IsGummi()) && m_fGummi < fGummi) {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xaca30062, false);
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, m_pxDynamicObject->GetPosition(), 1.0f);
    }
    m_fGummi = fGummi;
}

void Simp_ClientEntity_Homer::SetHomerballToggleControl(int iControl)
{
    m_iHomerballToggleControl = iControl;
}

void Simp_ClientEntity_Homer::SetHomerballSpeedControl(int iControl)
{
    m_iHomerballSpeedControl = iControl;
}

void Simp_ClientEntity_Homer::SetHomerballCalorieControl(int iControl)
{
    m_iHomerballCalorieControl = iControl;
}

// The Homerball can only switch characters where Homer fits on foot.
bool Simp_ClientEntity_Homer::CanSwitch() const
{
    if (m_eBallState == SIMP_HOMER_FAT_BALL) {
        Asura_Vector_3 xPosition = *GetCurrentPosition();
        if (!TestBBChange(SIMP_BB_TYPE_HOMERBALL, SIMP_BB_TYPE_FAT_ADULT, xPosition, true))
            return false;
    }
    return Simp_ClientEntity_Player::CanSwitch();
}

// The ball forms and Gummi Homer use no moves.
bool Simp_ClientEntity_Homer::CanCurrentlyUseMoves() const
{
    if (!Simp_ClientEntity_Player::CanCurrentlyUseMoves())
        return false;
    return !IsInBall() && !IsGummi();
}

void Simp_ClientEntity_Homer::AddConsoleCommands()
{
    dbg_bUseTilt = false;
    Asura_CommandConsole::AddVar(L"WiiControls.Experimental.UseTilt", &dbg_bUseTilt, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.ChargeDamageRadius", &dbg_fChargeDamageRadius, 1.17549435e-38f,
                                 3.40282347e+38f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.SlamDamageRadius", &dbg_fSlamDamageRadius, 1.17549435e-38f,
                                 3.40282347e+38f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.SlamVelocity", &dbg_fSlamVelocity, 1.17549435e-38f, 3.40282347e+38f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.MaxSpeed", &s_axSpeedSettings[2].m_fHomerballMaxSpeed, 1.17549435e-38f,
                                 3.40282347e+38f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.Speed", &dbg_fSimp_Gummi_Speed, 0.0f, 20.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.Acceleration", &dbg_fSimp_Gummi_Acceleration, 0.0f, 40.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.Braking", &dbg_fSimp_Gummi_Braking, 0.0f, 40.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.RoT", &dbg_fSimp_Gummi_TurnSpeed, 0.0f, 10.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.MaxShotElevation", &dbg_fSimp_Homer_GummiPitch, 0.0f, 1.57f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.MaxShotAngle", &dbg_fSimp_Homer_GummiAngle, 0.0f, 3.14f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.ShotCost", &dbg_fSimp_Homer_GummiShotCost, 0.0f, 1000.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.BlastCost", &dbg_fSimp_Homer_GummiBlastCost, 0.0f, 1000.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.SpeedMultiplier", &dbg_fMaxSpeedFactor_HomerBowling, 1.0f,
                                 20.0f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.Gravity", &dbg_fBallGravityScale_HomerBowling, 1.0f, 50.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.MaxAcceleration", &dbg_fHomerballMaxAcceleration_HomerBowling,
                                 1.0f, 100.0f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.EnableNewDynamics", &dbg_bEnableHomerBowlingDynamics,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.TrackScale.Charge", &dbg_fHomerBowlingChargeTrackScale_Charge,
                                 0.0f, 10.0f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.TrackScale.Forward",
                                 &dbg_fHomerBowlingChargeTrackScaleFactor_Forward, 0.0f, 10.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.HomerBall.TrackScale.Backward",
                                 &dbg_fHomerBowlingChargeTrackScaleFactor_Backward, 0.0f, 10.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
}

// Ball forms and Gummi Homer place themselves.
void Simp_ClientEntity_Homer::UpdateRenderingPosition()
{
    if (!IsFatBall() && !IsHeliumBall() && !IsGummi())
        Simp_ClientEntity_Player::UpdateRenderingPosition();
}

void Simp_ClientEntity_Homer::FireRadialPFX()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
    if (pxAnimation) {
        Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(0x5e75e4eb, (unsigned short)128);    // "Homer_belch_attack_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 0x2e51d1, true))
            pxAttachment->SetID(50060);
    }
}

// Hiding him puts him back on his feet.
void Simp_ClientEntity_Homer::OnVisibilityChanged()
{
    if (IsInvisible() && m_eBallState)
        ChangeBallState(SIMP_HOMER_ON_FOOT, true);
    Simp_ClientEntity_Player::OnVisibilityChanged();
}

// The bounding box is left alone while a ball state change waits for its animation.
void Simp_ClientEntity_Homer::SetBBType(SIMP_BB_TYPE eType)
{
    if (!m_bBallStateChangePending)
        Simp_ClientEntity_Actor::SetBBType(eType);
}

// The Homerball slams once it has been off the floor for a tenth of a second.
bool Simp_ClientEntity_Homer::CanDoInAirSlam() const
{
    return IsFatBall() && m_fTimeOffFloor >= 0.1f;
}

bool Simp_ClientEntity_Homer::IsRadialAttackAvailable() const
{
    if (IsGummi() || IsBallForm())
        return false;
    return Simp_ClientEntity_Player::IsRadialAttackAvailable();
}

unsigned int Simp_ClientEntity_Homer::GetImmunityPFX()
{
    return 0x236f73fc;    // "Gen_Invincibility_E"
}

// In those forms, effects attach to the Homerball's or Helium Homer's balloon animation.
Asura_Animation *Simp_ClientEntity_Homer::GetAnimationForPFXAttachments()
{
    if (IsFatBall() && m_pxHomerBall)
        return m_pxHomerBall->m_pxHomerballAnimation;
    if (IsHeliumBall())
        return m_pxHeliumBall;
    return m_xShapeInstance.m_pxAnimation;
}

// Where Gummi Homer may be moved when he can't be placed where Homer is: his position and 8 points around it.
static Asura_Vector_2 dbg_axClientGummiTestOffsets[9] = {
    Asura_Vector_2(0.0f, 0.0f),     Asura_Vector_2(0.0f, 0.6f),      Asura_Vector_2(0.0f, -0.6f),
    Asura_Vector_2(0.6f, 0.0f),     Asura_Vector_2(-0.6f, 0.0f),     Asura_Vector_2(0.4242f, 0.4242f),
    Asura_Vector_2(-0.4242f, 0.4242f), Asura_Vector_2(0.4242f, -0.4242f), Asura_Vector_2(-0.4242f, -0.4242f)
};

// Can Homer's box change from one type to the other at a position? The position is moved so the boxes' tops line up.
// Gummi Homer may also be moved to one of the test offsets around it that's in clear sight of the position. Other
// boxes are lowered to line up their bottoms instead.
bool Simp_ClientEntity_Homer::TestBBChange(SIMP_BB_TYPE eFrom, SIMP_BB_TYPE eTo, Asura_Vector_3 &xPosition,
                                           bool bTest) const
{
    if (eFrom != eTo) {
        const Asura_Collision_Object *pxOldBox =
            Asura_Dynamic_Extents::GetCollisionObject(Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eFrom), 0, Guid);
        const Asura_Collision_Object *pxNewBox =
            Asura_Dynamic_Extents::GetCollisionObject(Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eTo), 0, Guid);
        if (pxOldBox && pxNewBox) {
            float fTopOffset = pxNewBox->m_xBoundingBox.MaxY - pxOldBox->m_xBoundingBox.MaxY;
            xPosition.y -= fTopOffset;
            const Asura_Matrix_3x3 *pxOrientation = GetCurrentOrientation();
            bool bGummi = eTo == 8;
            int iHandleToIgnore;
            if (m_pxDynamicObject)
                iHandleToIgnore = m_pxDynamicObject->GetHandle();
            else
                iHandleToIgnore = -1;
            bool bGummiTest = eTo == 8;
            if (bTest && !Asura_Physics_System::CanPlaceSphereStackAt(pxNewBox->m_xBoundingBox, xPosition,
                                                                      Simp_Physics::GetDefaultFlagsOfPolysToIgnore(),
                                                                      0.01f, iHandleToIgnore, bGummi, bGummi,
                                                                      bGummiTest ? pxOrientation : 0)) {
                bool bCanChange;
                if (bGummiTest) {
                    Asura_Vector_3 xTestPosition;
                    bCanChange = false;
                    for (int i = 0; !bCanChange && i < 9; i++) {
                        xTestPosition = xPosition + Asura_Vector_3(dbg_axClientGummiTestOffsets[i].x, -0.1f,
                                                                   dbg_axClientGummiTestOffsets[i].y) * *pxOrientation;
                        bCanChange = Asura_Physics_System::CanPlaceSphereStackAt(
                            pxNewBox->m_xBoundingBox, xTestPosition, Simp_Physics::GetDefaultFlagsOfPolysToIgnore(),
                            0.01f, iHandleToIgnore, true, true, pxOrientation);
                        if (bCanChange) {
                            Asura_Vector_3 xDirection = xTestPosition - xPosition;
                            float fDistance = xDirection.Normalise();
                            Asura_LOS_InputData xLOS;
                            xLOS.Initialise(xPosition, xDirection, Guid, fDistance, true,
                                            Simp_Physics::GetDefaultFlagsOfPolysToIgnore());
                            bCanChange = !Asura_LOS::TestAgainstEnvironment(&xLOS)->m_bHitEnvironment;
                        }
                    }
                    if (bCanChange)
                        xPosition = xTestPosition;
                } else {
                    xPosition.y -= pxNewBox->m_xBoundingBox.MinY - pxOldBox->m_xBoundingBox.MinY - fTopOffset;
                    bCanChange = Asura_Physics_System::CanPlaceSphereStackAt(
                        pxNewBox->m_xBoundingBox, xPosition, Simp_Physics::GetDefaultFlagsOfPolysToIgnore(), 0.01f, -1,
                        false, false, 0);
                }
                return bCanChange;
            }
            return true;
        }
    }
    return true;
}

inline int Simp_ClientEntity_Homer::GetHomerballToggleControl()
{
    return m_iHomerballToggleControl;
}

inline float Simp_ClientEntity_Homer::GetHeight() const
{
    return 1.5f;
}

// The camera targets Gummi Homer.
inline bool Simp_ClientEntity_Homer::TargetOnCamera() const
{
    return m_eBallState == SIMP_HOMER_GUMMI;
}
