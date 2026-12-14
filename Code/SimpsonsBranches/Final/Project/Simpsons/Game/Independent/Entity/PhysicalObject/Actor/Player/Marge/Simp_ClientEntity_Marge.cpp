// Client Marge. Maggie on a linked anim (put down, fetched back, fidgets while carried). Bullhorn: draw, idle, fire
// with a particle effect, put away after a minute idle. Hair and necklace particle effects. Sends mob recruit and mob
// order requests to the server. Debug option draws the mob recruit range in front of her.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Marge_PFXData.h"
#include "Simp_Platform_HUD_IDs.h"
#include "Simp_SpecialFX.h"

// Outline and darken colours of the special effects.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Simp_ClientEntity_Marge.h"
#include "Simp_Marge_Message.h"
#include "Simp_Player.h"
#include "Simp_Moves.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_HUD_System.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Simp_PFX_ParticleObject.h"
#include "Simp_PFX_Effect.h"
#include "Simp_AnimationAttachment.h"
#include "Simp_OnModelAnimation_System.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimTable.h"
#include "Asura_Hierarchy.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_Render.h"
#include "Asura_CommandConsole.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "MSL_math.h"
#include "Asura_Maths.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Marge list uses a specialised ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_Marge>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Marge> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Marge>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The shape instance's animation.
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() { return m_pxAnimation; }

static inline Asura_AnimationController_Animation *FindController(Asura_Animation *pxAnimation, const unsigned int &uHash)
{
    return pxAnimation->GetControllerAnimationFromHash(uHash);
}

// Every client Marge.
Asura_Hashed_List<Simp_ClientEntity_Marge> Simp_ClientEntity_Marge::s_xList;
float Simp_ClientEntity_Marge::s_fMobRecruitAngleInDegrees = 135.0f;
float Simp_ClientEntity_Marge::s_fMobRecruitRadius = 10.0f;
unsigned int Simp_ClientEntity_Marge::s_uMobRecruitNumberOfSegments = 10;
float Simp_ClientEntity_Marge::s_fMobRecruitRangeHeight = 1.0f;
bool Simp_ClientEntity_Marge::s_bMobRecruitShowRange;

Simp_ClientEntity_Marge::Simp_ClientEntity_Marge()
    : m_uMargeFlags(0), m_uMobCount(0), m_eMaggieState(SIMP_MARGE_MAGGIE_CARRIED), m_eHornState(HS_BULLHORN_AWAY),
      m_pxHornAnimation(0), m_xHornPlayerAnimHash(0), m_fHornIdleTimer(0.0f), m_uHornPFXID(0), m_fHornPFXTimer(0.0f),
      m_pxMaggieAnimation(0), m_uMaggieAnimHash(0), m_fMaggieFidgetTimer(0.0f), m_iMargeHair1PFXID(-1),
      m_iMargeHair2PFXID(-1), m_iMargeHair3PFXID(-1), m_iMargeNecklacePFXID(-1)
{
    Classification = SIMP_ENTITYCLASS_MARGE;

    m_pxMovementSystem = new Simp_Movement_System(this);

    SetupDefaultMoves();

    // The jump and flinch moves get Marge's sound events.
    Simp_Move_StartJump *pxStartJumpMove = (Simp_Move_StartJump *)m_pxMovementSystem->GetMove(0x1b5b7f1a);
    Simp_Move_InAirJump *pxInAirJumpMove = (Simp_Move_InAirJump *)m_pxMovementSystem->GetMove(0xd1f04f3d);
    Simp_Move_LightFlinch *pxLightFlinch = (Simp_Move_LightFlinch *)m_pxMovementSystem->GetMove(0xc6b8b83e);    // "Simp_Move_LightFlinch"
    Simp_Move_MediumFlinch *pxMediumFlinch = (Simp_Move_MediumFlinch *)m_pxMovementSystem->GetMove(0x4bfd272d);    // "Simp_Move_MediumFlinch"
    Simp_Move_HeavyFlinch *pxHeavyFlinch = (Simp_Move_HeavyFlinch *)m_pxMovementSystem->GetMove(0xdf352b2f);    // "Simp_Move_HeavyFlinch"

    pxStartJumpMove->m_pxSoundEvent =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9208d163, false);    // "code_marge_jump"
    pxInAirJumpMove->m_pxSoundEvent =
        Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x9c3b5d08, false);    // "code_marge_in_air_jump"
    pxLightFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x920b400b, false);    // "code_marge_pain"
    pxMediumFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x920b400b, false);    // "code_marge_pain"
    pxHeavyFlinch->m_pxSoundEvent =
        (Asura_Sound_Event *)Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x920b400b, false);    // "code_marge_pain"

    s_xList.AddToList(this);

    s_fMobRecruitRadius = Simp_PlayerUpgrades::m_uMargeMobLevel == 1 ? 10.0f : 16.0f;

    m_pxHUD = Simp_HUD_System::RegisterHUD(this);
}

Simp_ClientEntity_Marge::~Simp_ClientEntity_Marge()
{
    s_xList.RemoveFromList(this);

    delete m_pxHornAnimation;

    Simp_HUD_System::UnregisterHUD(m_pxHUD);
}

void Simp_ClientEntity_Marge::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Marge.MobRecruitArc.Show", &s_bMobRecruitShowRange, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Marge.MobRecruitArc.Height", &s_fMobRecruitRangeHeight, 0.0f, 2.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

// Draws the mob recruit range if asked (an arc of segments around her facing, at her feet and at the range height),
// and keeps the bullhorn's particle effect at the horn's marker.
void Simp_ClientEntity_Marge::Render()
{
    Simp_ClientEntity_Player::Render();

    if (s_bMobRecruitShowRange == true) {
        Asura_Vector_3 xPosition = *GetCurrentPosition();
        Asura_Vector_3 xHeightOffset(0.0f, s_fMobRecruitRangeHeight, 0.0f);
        xPosition -= xHeightOffset;
        Asura_Vector_3 xRadius(0.0f, 0.0f, 1.0f);
        xRadius = xRadius * *GetCurrentOrientation() * s_fMobRecruitRadius;
        Asura_Euler_3 xEulerAngle(0.0f, Asura_Maths::DegToRad(-s_fMobRecruitAngleInDegrees / 2.0f), 0.0f);
        Asura_Matrix_3x3 xRotation;
        xEulerAngle.ToMatrix(xRotation);
        xRadius = xRadius * xRotation;
        xEulerAngle.y = Asura_Maths::DegToRad(s_fMobRecruitAngleInDegrees / (float)s_uMobRecruitNumberOfSegments);
        xEulerAngle.ToMatrix(xRotation);
        Asura_Vector_3 xSource = xPosition;
        Asura_Vector_3 xTarget = xPosition + xRadius;
        for (unsigned int uSegmentIndex = 0; uSegmentIndex < s_uMobRecruitNumberOfSegments + 1; uSegmentIndex++) {
            Asura_Render::RenderLine(xSource, xTarget, 0xffff0000);
            Asura_Render::RenderLine(xSource + xHeightOffset, xTarget + xHeightOffset, 0xffff0000);
            Asura_Render::RenderLine(xTarget, xTarget + xHeightOffset, 0xffff0000);
            xSource = xTarget;
            xRadius = xRadius * xRotation;
            xTarget = xPosition + xRadius;
        }
        Asura_Render::RenderLine(xSource, xPosition, 0xffff0000);
        Asura_Render::RenderLine(xSource + xHeightOffset, xPosition + xHeightOffset, 0xffff0000);
    }

    if (m_uHornPFXID) {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uHornPFXID);
        if (pxEffect) {
            Asura_Vector_3 xBullhornEndPos;
            xBullhornEndPos.Zero();
            Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
            if (pxAnimation && pxAnimation->GetMarkerLocationFromHash(108498, &xBullhornEndPos, 0, true, -1) == true) {
                pxEffect->SetPosition(xBullhornEndPos, true);
                pxEffect->SetOrientation(*GetCurrentOrientation(), 0);
            }
        } else {
            m_uHornPFXID = 0;
        }
    }
}

void Simp_ClientEntity_Marge::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Marge)->InitialiseFromUpdateMsg(pxMsg);
}

// With Maggie put down the camera stays where it is.
void Simp_ClientEntity_Marge::UpdateCamera()
{
    if (m_eMaggieState != SIMP_MARGE_MAGGIE_DEPLOYED)
        Simp_ClientEntity_Player::UpdateCamera();
}

// The server's mob messages draw or fire the bullhorn. The client update places her physics body on the first update
// and creates her hair and necklace effects. Maggie is put down (her launch animation) or fetched back.
bool Simp_ClientEntity_Marge::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_Marge_ClientUpdate *pxUpdate = (const Simp_Message_Marge_ClientUpdate *)pxMessage->m_pData;
        if (pxUpdate) {
            pxUpdate->Extract_Marge(this, pxMessage->GetSentTime());
            ProcessClientUpdate(pxUpdate, pxMessage->GetSentTime(), !m_bDoneInitialUpdate);
            if (!m_bDoneInitialUpdate) {
                m_pxDynamicObject->SetPosition(*GetCurrentPosition());
                m_pxDynamicObject->SetOrientation(*GetCurrentOrientation());

                unsigned int uMargeHairLineID = (Simp_SpecialFX::GetLineID(m_xShapeInstance.GetAnimation()) << 8) | 0x5d;
                m_iMargeHair1PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR1_PFX_POSITIONS, 2, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
                m_iMargeHair2PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR2_PFX_POSITIONS, 3, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
                m_iMargeHair3PFXID = Simp_PFX_ParticleObject::Create(axMARGE_HAIR3_PFX_POSITIONS, 1, 0x69f8ce38, 15);    // "MargeHairBlobby_E"
                ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair1PFXID))->m_uOutlineID = uMargeHairLineID;
                ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair2PFXID))->m_uOutlineID = uMargeHairLineID;
                ((Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair3PFXID))->m_uOutlineID = uMargeHairLineID;
                Simp_AnimationAttachment_PFX *pxHair1 = new Simp_AnimationAttachment_PFX(m_iMargeHair1PFXID, true);
                Simp_AnimationAttachment_PFX *pxHair2 = new Simp_AnimationAttachment_PFX(m_iMargeHair2PFXID, true);
                Simp_AnimationAttachment_PFX *pxHair3 = new Simp_AnimationAttachment_PFX(m_iMargeHair3PFXID, true);
                bool bHair1 = pxHair1->LinkAttachment(m_xShapeInstance.GetAnimation(), 99040399, true);
                bool bHair2 = pxHair2->LinkAttachment(m_xShapeInstance.GetAnimation(), 99040400, true);
                bool bHair3 = pxHair3->LinkAttachment(m_xShapeInstance.GetAnimation(), 99040401, true);
                if (!bHair1 || !bHair2 || !bHair3) {
                    m_iMargeHair1PFXID = -1;
                    m_iMargeHair2PFXID = -1;
                    m_iMargeHair3PFXID = -1;
                } else {
                    pxHair1->SetID(50018);
                    pxHair2->SetID(50018);
                    pxHair3->SetID(50018);
                }

                unsigned int uNecklaceMarker;
                Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
                if (pxAnimation && pxAnimation->GetSkin() && pxAnimation->GetSkin()->m_uNameHashID == 0x0e7fd626) {    // "marge_nq"
                    m_iMargeNecklacePFXID =
                        Simp_PFX_ParticleObject::Create(axMARGE_HAIRBAND_PFX_POSITIONS, 13, 0xeee0a84f, 15);    // "MargePearls2_E"
                    uNecklaceMarker = 99040399;
                } else {
                    m_iMargeNecklacePFXID =
                        Simp_PFX_ParticleObject::Create(axMARGE_NECKLACE_PFX_POSITIONS, 12, 0xeee0a84f, 15);    // "MargePearls2_E"
                    uNecklaceMarker = 0x309cd176;    // "necklace"
                }
                Simp_AnimationAttachment_PFX *pxNecklace = new Simp_AnimationAttachment_PFX(m_iMargeNecklacePFXID, true);
                if (!pxNecklace->LinkAttachment(m_xShapeInstance.GetAnimation(), uNecklaceMarker, true))
                    m_iMargeNecklacePFXID = -1;
                else
                    pxNecklace->SetID(50019);

                m_bDoneInitialUpdate = true;
                OnVisibilityChanged();
            }
        }
        return true;
    }
    case SIMP_MSGID_MOB_RECRUIT:
    case SIMP_MSGID_MOB_ORDER:
        if (!m_pxHornAnimation)
            AttachHorn(false);
        else
            m_eHornState = HS_BULLHORN_FIRE;
        return true;
    case SIMP_MSGID_DEPLOY_MAGGIE: {
        m_eMaggieState = SIMP_MARGE_MAGGIE_DEPLOYING;
        if (m_pxHornAnimation)
            DetachHorn(true);
        Asura_AnimationController_Animation *pxAnim =
            PlayAnim(139, 0, 0.2f, false, 16, true, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        if (pxAnim)
            m_uFidgetHash = pxAnim->m_uControllerHash;
        Asura_AnimationController_Animation *pxMaggieAnim = m_pxMaggieAnimation->GetControllerAnimationFromHash(m_uMaggieAnimHash);
        if (pxMaggieAnim)
            pxMaggieAnim->ChangeState(Asura_AnimationController_Animation::State(2));
        Asura_AnimationBlend_AnimatedTween *pxBlend = new Asura_AnimationBlend_AnimatedTween(0.2f, false);
        Asura_AnimationController_Animation *pxLaunch =
            m_pxMaggieAnimation->CreateControllerAnimation(0x2c30be19, 9, 16, 0x2c30be19, pxBlend, 0);    // "maggie_marge_deploy"
        if (pxLaunch && pxLaunch->ChangeState(Asura_AnimationController_Animation::State(1)))
            m_uMaggieAnimHash = 0x2c30be19;    // "maggie_marge_deploy"
        return true;
    }
    case SIMP_MSGID_FETCH_MAGGIE:
        FetchMaggie();
        return true;
    }
    return Simp_ClientEntity_Player::HandleMessage(pxMessage);
}

void Simp_ClientEntity_Marge::MakeCommandMessageForServer()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_COMMAND, sizeof(Simp_ClientEntity_Marge_CommandMessage), 0, 0);
    if (pxMessage) {
        Simp_ClientEntity_Marge_CommandMessage *pxData = (Simp_ClientEntity_Marge_CommandMessage *)pxMessage->m_pData;
        if (pxData) {
            pxData->FillIn_MargeCommand(this);
            Send(pxMessage, Guid);
        }
    }
}

bool Simp_ClientEntity_Marge::CanCurrentlyUseMoves() const
{
    if (m_eMaggieState != SIMP_MARGE_MAGGIE_CARRIED)
        return false;
    return Simp_ClientEntity_Player::CanCurrentlyUseMoves();
}

unsigned int Simp_ClientEntity_Marge::GetTargettingDamageTypes() const
{
    unsigned int uDamageTypes = 5;
    if (Simp_PlayerUpgrades::m_uMargeMobLevel == 2)
        uDamageTypes = 517;
    return uDamageTypes;
}

// True if a move plays its own animation (not a secondary one).
// True if Maggie is playing her jump or fall animation.
static inline bool IsMaggieJumping(const Simp_ClientEntity_Marge *pxMarge)
{
    return pxMarge->m_uMaggieAnimHash == 0xff74b9c1 || pxMarge->m_uMaggieAnimHash == 0x63afe5e0;    // "maggie_marge_airstate_fall", "maggie_marge_jump"
}

static inline bool IsPrimaryAnimMove(const Simp_Move *pxMove)
{
    return pxMove->m_uAnimID && !pxMove->m_bSecondaryAnim;
}

// Bullhorn idle + standing still -> horn idle anim. Maggie's anim follows her state: put-down / fetch anims finish
// the deploy / retrieve; while carried she bounces with Marge's speed, falls with her, fidgets now and then. Bullhorn
// goes away when a move needs her hands or Maggie isn't carried. After draw or fire -> idle with the blast effect,
// away after a minute idle.
void Simp_ClientEntity_Marge::UpdateMotionAnims()
{
    if (m_pxHornAnimation && m_eHornState == HS_BULLHORN_IDLE) {
        unsigned int uIdleHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 141, 0);
        Asura_AnimationController_Animation *pxIdle = m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(uIdleHash);
        if (m_fControlSpeed > 0.0f || m_pxMovementSystem->m_pxCurrentMove)
            Simp_ClientEntity_Player::UpdateMotionAnims();
        else if ((!pxIdle || pxIdle->IsFinished()) && uIdleHash && uIdleHash != 3507)
            PlayAnim(141, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else {
        Simp_ClientEntity_Player::UpdateMotionAnims();
    }

    if (m_pxMaggieAnimation) {
        bool bWasJumping = IsMaggieJumping(this);
        Asura_AnimationController_Animation *pxMaggieAnim =
            m_pxMaggieAnimation->GetControllerAnimationFromHash(m_uMaggieAnimHash);
        if (!pxMaggieAnim || pxMaggieAnim->IsFinished()) {
            if (m_uMaggieAnimHash == 0x2c30be19) {    // "maggie_marge_deploy"
                m_eMaggieState = SIMP_MARGE_MAGGIE_DEPLOYED;
                if (m_pxMaggieAnimation) {
                    m_xShapeInstance.GetAnimation()->UnlinkAnimation(m_pxMaggieAnimation);
                    delete m_pxMaggieAnimation;
                    m_pxMaggieAnimation = 0;
                }
                m_uPlayerFlags &= ~0x8000;
            }
            if (m_uMaggieAnimHash == 0x44168a62) {    // "maggie_marge_return"
                m_eMaggieState = SIMP_MARGE_MAGGIE_CARRIED;
                if (!m_pxMaggieAnimation) {
                    m_pxMaggieAnimation = Simp_OnModelAnimation_System::MargeAttachMaggie(m_xShapeInstance.GetAnimation());
                    m_uPlayerFlags |= 0x8000;
                }
            }
            m_uMaggieAnimHash = 0;
        }
        if (m_pxMaggieAnimation && m_eMaggieState == SIMP_MARGE_MAGGIE_CARRIED) {
            unsigned int uMaggieAnim = 0x63af3186;    // "maggie_marge_idle"
            bool bLoop = true;
            if (m_fControlSpeed > 0.9f) {
                uMaggieAnim = 0x63af3186;    // "maggie_marge_idle"
            } else if (m_fControlSpeed > 0.0f) {
                uMaggieAnim = 0x63b5837b;    // "maggie_marge_walk"
            }
            if (m_pxDynamicObject->GetType() != 1 || m_pxDynamicObject->IsInContactWithFloor() ||
                !m_pxDynamicObject->FeelsGravity()) {
                if (m_uMaggieAnimHash == 0xff74b9c1) {    // "maggie_marge_airstate_fall"
                    bLoop = false;
                    uMaggieAnim = 0xdb2210ea;    // "maggie_marge_jump_land"
                }
            } else {
                Asura_Vector_3 xJumpVelocity;
                m_pxDynamicObject->GetActorJumpVelocity(xJumpVelocity);
                if (xJumpVelocity.y < 0.0f && !bWasJumping) {
                    bLoop = false;
                    uMaggieAnim = 0x63afe5e0;    // "maggie_marge_jump"
                } else {
                    uMaggieAnim = 0xff74b9c1;    // "maggie_marge_airstate_fall"
                }
            }
            if (uMaggieAnim == 0x63af3186) {    // "maggie_marge_idle"
                m_fMaggieFidgetTimer += Asura_Timers::GetGameTimeSlice();
                if (m_fMaggieFidgetTimer > 10.0f) {
                    if (Asura_Random::GetFloat(0.0f, 1.0f) > 10.0f / m_fMaggieFidgetTimer) {
                        bLoop = false;
                        uMaggieAnim = Asura_Random::GetInt(0, 1) ? 0x6075835a : 0x6075835b;    // "maggie_marge_idle_01", "maggie_marge_idle_02"
                        m_fMaggieFidgetTimer = 0.0f;
                    }
                }
            } else {
                m_fMaggieFidgetTimer = 0.0f;
            }
            if (m_uMaggieAnimHash != uMaggieAnim &&
                (!m_uMaggieAnimHash || !bLoop || (pxMaggieAnim && (pxMaggieAnim->m_uFlags & 0x10000)))) {
                if (m_uMaggieAnimHash && pxMaggieAnim)
                    pxMaggieAnim->ChangeState(Asura_AnimationController_Animation::State(2));
                if (m_pxMaggieAnimation->GetControllerAnimationFromHash(uMaggieAnim))
                    m_pxMaggieAnimation->DestroyController(uMaggieAnim);
                Asura_AnimationBlend_AnimatedTween *pxBlend = new Asura_AnimationBlend_AnimatedTween(0.2f, false);
                Asura_AnimationController_Animation *pxNew = m_pxMaggieAnimation->CreateControllerAnimation(
                    uMaggieAnim, (bLoop ? 0x10000 : 0) | 9, 16, uMaggieAnim, pxBlend, 0);
                if (pxNew && pxNew->ChangeState(Asura_AnimationController_Animation::State(1)))
                    m_uMaggieAnimHash = uMaggieAnim;
            }
        }
    } else if (m_eMaggieState == SIMP_MARGE_MAGGIE_CARRIED) {
        m_eMaggieState = SIMP_MARGE_MAGGIE_CARRIED;
        if (!m_pxMaggieAnimation) {
            m_pxMaggieAnimation = Simp_OnModelAnimation_System::MargeAttachMaggie(m_xShapeInstance.GetAnimation());
            m_uPlayerFlags |= 0x8000;
        }
    }

    if (m_pxHornAnimation) {
        Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
        if ((pxMove && IsPrimaryAnimMove(pxMove) && pxMove->m_bPreventWeapon == true) || m_eMaggieState != SIMP_MARGE_MAGGIE_CARRIED)
            DetachHorn(true);
    }

    if (m_pxHornAnimation) {
        Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
        if (pxAnimation) {
            Asura_AnimationController_Animation *pxAnim = pxAnimation->GetControllerAnimationFromHash(m_xHornPlayerAnimHash);
            if (!pxAnim || pxAnim->IsFinished()) {
                switch (m_eHornState) {
                case HS_BULLHORN_DRAW:
                case HS_BULLHORN_FIRE: {
                    unsigned int uIdleHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 145, 0);
                    if (!m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(uIdleHash))
                        PlayAnim(145, 0x410000, 0.0f, false, 1, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                    PlayAnim(144, 0x400000, 0.2f, false, 1, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                    Asura_Vector_3 xBullhornEndPos;
                    xBullhornEndPos.Zero();
                    if (m_xShapeInstance.GetAnimation()->GetMarkerLocationFromHash(108498, &xBullhornEndPos, 0, true, -1) == true) {
                        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uHornPFXID);
                        if (pxEffect)
                            pxEffect->Stop(true);
                        m_uHornPFXID = Asura_PFX_Entity_Effect::Create(xBullhornEndPos, *GetCurrentOrientation(), 0xef8ec332, 0, 15);    // "Marge_Bullhorn_E1"
                    }
                    m_fHornPFXTimer = 0.0f;
                    m_fHornIdleTimer = 0.0f;
                    m_eHornState = HS_BULLHORN_IDLE;
                    break;
                }
                case HS_BULLHORN_CONCEAL:
                    DetachHorn(true);
                    break;
                }
            }
            if (m_eHornState == HS_BULLHORN_IDLE) {
                m_fHornIdleTimer += Asura_Timers::GetGameTimeSlice();
                if (m_fHornIdleTimer > 60.0f)
                    DetachHorn(false);
            }
            if (m_fHornPFXTimer <= 2.0f) {
                m_fHornPFXTimer += Asura_Timers::GetGameTimeSlice();
                if (m_fHornPFXTimer > 2.0f) {
                    Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uHornPFXID);
                    if (pxEffect) {
                        pxEffect->Stop(false);
                        m_uHornPFXID = 0;
                    }
                }
            }
        }
    }
}

// Owner's mob buttons. The recruit request goes to the server when she has no target, the mob order when she does.
void Simp_ClientEntity_Marge::UpdateCommandData()
{
    if (m_eMaggieState != SIMP_MARGE_MAGGIE_CARRIED) {
        m_fControlSpeed = 0.0f;
        return;
    }
    Simp_Player *pxPlayer = Simp_Player::FindEntity(m_uOwnerGUID);
    if (pxPlayer) {
        const Simp_Player_ControlData *pxControlData = pxPlayer->GetControlData();
        if (pxControlData) {
            UpdatePlayerCommandData(false);
            if (pxControlData->m_bMob || pxControlData->m_bMobOrder) {
                if (m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress()) {
                    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
                    if (pxMove && pxMove->m_uHash == 0x6bf41327)    // "Simp_Move_Melee_Idle"
                        m_pxMovementSystem->AbortCurrentMove(true);
                }
            }
            if (!m_pxMovementSystem || !m_pxMovementSystem->m_pxCurrentMove) {
                if (pxControlData->m_bMob && m_uLockedGuid == ASURA_GUID_UNREGISTERED) {
                    s_fMobRecruitRadius = Simp_PlayerUpgrades::m_uMargeMobLevel == 1 ? 10.0f : 16.0f;
                    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOB_RECRUIT, 0, 0, 0);
                    if (pxMessage)
                        Send(pxMessage, Guid);
                }
                if (pxControlData->m_bMobOrder && m_uLockedGuid != ASURA_GUID_UNREGISTERED)
                    IssueMobOrder();
            }
            if (m_eMaggieState != SIMP_MARGE_MAGGIE_CARRIED)
                m_fControlOrientY = m_fOrientY;
        }
    }
}

// Where her hand holds a ledge, in her orientation.
void Simp_ClientEntity_Marge::GetLedgeHandOffset(Asura_Vector_3 &xOffset, bool bLeftHand) const
{
    Asura_Vector_3 xHandOffset(bLeftHand ? -0.15f : 0.15f, -0.633f, 0.292f);
    xHandOffset = xHandOffset * *GetCurrentOrientation();
    xOffset = xHandOffset;
}

// Sends the mob order at her target and plays the order line for the target's kind.
void Simp_ClientEntity_Marge::IssueMobOrder()
{
    Asura_Message *pxMobOrderMsg = Asura_Network::CreateMessage(SIMP_MSGID_MOB_ORDER, 4, 0, 0);
    if (pxMobOrderMsg) {
        unsigned int *puData = (unsigned int *)pxMobOrderMsg->m_pData;
        if (puData)
            *puData = m_uTargetGuid;
        Send(pxMobOrderMsg, Guid);
        Simp_ClientEntity_DestructibleObject *pxTarget =
            FindAttractorParent(Simp_ClientEntity_DestructibleObject::s_xList, m_uTargetGuid);
        if (pxTarget) {
            switch (pxTarget->m_uMobTargetType) {
            case 0: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x83d9d9f5, false);
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case 3:
            case 1: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xcf4e4329, false);
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case 2: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xf62e0148, false);
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            }
        }
    }
}

// Picks Maggie back up: attaches her animation again and plays the fetch animations.
void Simp_ClientEntity_Marge::FetchMaggie()
{
    m_eMaggieState = SIMP_MARGE_MAGGIE_RETRIEVING;
    if (!m_pxMaggieAnimation) {
        m_pxMaggieAnimation = Simp_OnModelAnimation_System::MargeAttachMaggie(m_xShapeInstance.GetAnimation());
        Asura_AnimationController_Animation *pxAnim =
            PlayAnim(140, 0, 0.2f, false, 16, true, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        if (pxAnim)
            m_uFidgetHash = pxAnim->m_uControllerHash;
        Asura_AnimationController_Animation *pxMaggieAnim = m_pxMaggieAnimation->GetControllerAnimationFromHash(m_uMaggieAnimHash);
        if (pxMaggieAnim)
            pxMaggieAnim->ChangeState(Asura_AnimationController_Animation::State(2));
        Asura_AnimationBlend_AnimatedTween *pxBlend = new Asura_AnimationBlend_AnimatedTween(0.2f, false);
        Asura_AnimationController_Animation *pxFetch =
            m_pxMaggieAnimation->CreateControllerAnimation(0x44168a62, 9, 16, 0x44168a62, pxBlend, 0);    // "maggie_marge_return"
        if (pxFetch && pxFetch->ChangeState(Asura_AnimationController_Animation::State(1)))
            m_uMaggieAnimHash = 0x44168a62;    // "maggie_marge_return"
        m_uPlayerFlags |= 0x8000;
    }
}

// Links the bullhorn animation to her model and, unless it's attached straight to the idle, plays the draw
// animation while she stands still.
#pragma push
#pragma inline_max_auto_size(100)
void Simp_ClientEntity_Marge::AttachHorn(bool bAttachmentOnly)
{
    if (m_eHornState == HS_BULLHORN_AWAY) {
        m_eHornState = bAttachmentOnly ? HS_BULLHORN_IDLE : HS_BULLHORN_DRAW;
        m_fHornIdleTimer = 0.0f;
        m_pxHornAnimation = new Asura_Animation(0xafda8516);    // "bullhorn"
        if (m_pxHornAnimation)
            m_xShapeInstance.GetAnimation()->LinkAnimation(m_pxHornAnimation, 0x48ea81d6, false, 50020);    // "weaponR"
        if (!bAttachmentOnly && m_fControlSpeed <= 0.9f && m_xShapeInstance.GetAnimation()) {
            unsigned int uDrawHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 143, 0);
            m_uFidgetHash = uDrawHash;
            m_xHornPlayerAnimHash = uDrawHash;
            if (uDrawHash && uDrawHash != 3507)
                PlayAnim(143, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        }
    }
}
#pragma pop

// Stops the blast effect, removes the horn idle and fire animations, and then either unlinks the horn at once or
// plays the put-away animation.
void Simp_ClientEntity_Marge::DetachHorn(bool bInstant)
{
    if (m_eHornState) {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uHornPFXID);
        if (pxEffect) {
            pxEffect->Stop(false);
            m_uHornPFXID = 0;
        }
        if (m_eHornState != HS_BULLHORN_CONCEAL) {
            Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
            if (pxAnimation) {
                unsigned int uIdleHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 145, 0);
                if (pxAnimation->GetControllerAnimationFromHash(uIdleHash))
                    m_xShapeInstance.GetAnimation()->DestroyController(uIdleHash);
                unsigned int uFireHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 144, 0);
                if (m_xShapeInstance.GetAnimation()->GetControllerAnimationFromHash(uFireHash))
                    m_xShapeInstance.GetAnimation()->DestroyController(uFireHash);
            }
        }
        if (bInstant == true) {
            m_eHornState = HS_BULLHORN_AWAY;
            if (m_pxHornAnimation) {
                m_xShapeInstance.GetAnimation()->UnlinkAnimation(m_pxHornAnimation);
                delete m_pxHornAnimation;
                m_pxHornAnimation = 0;
            }
        } else {
            m_eHornState = HS_BULLHORN_CONCEAL;
            if (m_fControlSpeed <= 0.9f && m_xShapeInstance.GetAnimation()) {
                unsigned int uConcealHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 142, 0);
                m_uFidgetHash = uConcealHash;
                m_xHornPlayerAnimHash = uConcealHash;
                if (uConcealHash && uConcealHash != 3507)
                    PlayAnim(142, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
        }
    }
}

void Simp_ClientEntity_Marge::InitOnModelAnim()
{
    Simp_ClientEntity_Actor::InitOnModelAnim();
    Simp_OnModelAnimation_System::AttachEyelashes(m_xShapeInstance.GetAnimation(), 0xc0df1866, 50008);    // "marge_eyelashes"
}

void Simp_ClientEntity_Marge::UpdateOnModelAnim()
{
    Simp_ClientEntity_Actor::UpdateOnModelAnim();
    Asura_Animation *pxEyelashes = 0;
    if (m_pxAnimForOtherCamera) {
        Asura_AnimationAttachment *pxAttachment = m_pxAnimForOtherCamera->GetAttachmentByID(50021);
        if (pxAttachment)
            pxEyelashes = pxAttachment->GetAttachedAnimation();
    }
    Simp_OnModelAnimation_System::UpdateOnModelAnim(m_pxMaggieAnimation, 0, pxEyelashes, 50022, 0);
}

// Radial attack's bullhorn blast at the horn marker.
void Simp_ClientEntity_Marge::FireRadialPFX()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.GetAnimation();
    if (pxAnimation) {
        Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(0x455c9274, (unsigned short)128);    // "Marge_Bullhorn_ATTACK_E"
        if (pxAttachment->LinkAttachment(pxAnimation, 108498, true))
            pxAttachment->SetID(50061);
    }
}

// Hair and necklace effects are active while Marge is visible. Hiding her puts the bullhorn away.
void Simp_ClientEntity_Marge::OnVisibilityChanged()
{
    bool bInvisible = IsInvisible();
    if (m_iMargeHair1PFXID != -1) {
        Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair1PFXID);
        if (pxEffect)
            pxEffect->m_bActive = !bInvisible;
        pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair2PFXID);
        if (pxEffect)
            pxEffect->m_bActive = !bInvisible;
        pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeHair3PFXID);
        if (pxEffect)
            pxEffect->m_bActive = !bInvisible;
    }
    if (m_iMargeNecklacePFXID != -1) {
        Simp_PFX_Effect *pxEffect = (Simp_PFX_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iMargeNecklacePFXID);
        if (pxEffect)
            pxEffect->m_bActive = !bInvisible;
    }
    if (bInvisible && m_pxHornAnimation)
        DetachHorn(true);

    Simp_ClientEntity_Player::OnVisibilityChanged();
}

bool Simp_ClientEntity_Marge::CanSwitch() const
{
    if (m_eMaggieState == SIMP_MARGE_MAGGIE_DEPLOYED)
        return false;
    return Simp_ClientEntity_Player::CanSwitch();
}

unsigned int Simp_ClientEntity_Marge::GetImmunityPFX()
{
    return 0x236f73fc;    // "Gen_Invincibility_E"
}
