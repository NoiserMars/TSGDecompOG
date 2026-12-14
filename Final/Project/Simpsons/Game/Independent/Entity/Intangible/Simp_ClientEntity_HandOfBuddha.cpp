// Client-side Hand of Buddha (the player's hand cursor over the world). Follows the stick; picks up, carries and
// drops physics objects; smash and lightning strike; sends its position to the server every frame.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_HandOfBuddha.h"
#include "Simp_ClientEntity_PhysicalObject.h"
#include "Simp_ClientEntity_PhysicsObject.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_CameraVolume.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_Player.h"
#include "Simp_HandOfBuddha_Message.h"
#include "Simp_SpecialFX.h"
#include "Simp_SortedRender.h"
#include "Simp_PFX_ParticleObject.h"
#include "Simp_Damage_System.h"
#include "Simp_Rumble_System.h"
#include "Simp_LOS.h"
#include "Simp_Material_System.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_Camera.h"
#include "Asura_Viewport.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Timers.h"
#include "Asura_LOS.h"
#include "Asura_Entity_System.h"
#include "Asura_Network.h"
#include "Asura_Maths.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"
#include "Simp_GameCamera.h"
#include "Simp_ActorEnums.h"
#include "Asura_Render.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_HashedList.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Message.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ClientEntity_HandOfBuddha>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_HandOfBuddha> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_HandOfBuddha>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

// Positions of the bracelet's ten particle sources around the hand.
static Asura_Vector_3 axHOB_BRACELET_PFX_POSITIONS[10] = {
    Asura_Vector_3(0.316683f, 1.45163f, 0.780795f),
    Asura_Vector_3(1.00517f, 1.52218f, 0.020185f),
    Asura_Vector_3(0.773424f, 1.49481f, 0.543384f),
    Asura_Vector_3(-0.578036f, 1.42012f, -0.518654f),
    Asura_Vector_3(-0.136815f, 1.42679f, -0.821365f),
    Asura_Vector_3(-0.784013f, 1.45227f, -0.0624222f),
    Asura_Vector_3(0.773424f, 1.49481f, -0.503016f),
    Asura_Vector_3(0.390108f, 1.45162f, -0.826371f),
    Asura_Vector_3(-0.650903f, 1.42013f, 0.479546f),
    Asura_Vector_3(-0.190929f, 1.42679f, 0.810039f),
};

float Simp_ClientEntity_HandOfBuddha::s_fScreenScrollRate = 0.01f;
float Simp_ClientEntity_HandOfBuddha::s_fFlickRange = 1.2f;
float Simp_ClientEntity_HandOfBuddha::s_fFlickDamage = 200.0f;
float Simp_ClientEntity_HandOfBuddha::s_fLightningRange = 4.0f;
float Simp_ClientEntity_HandOfBuddha::s_fLightningDamage = 100.0f;
float Simp_ClientEntity_HandOfBuddha::s_fMovementAnimBlendSpeed = 0.02f;
float Simp_ClientEntity_HandOfBuddha::s_fRotationAcceleration = 0.05f;
float Simp_ClientEntity_HandOfBuddha::s_fActivationDelay = 0.5f;
bool Simp_ClientEntity_HandOfBuddha::s_bRenderTargetSquare;
Asura_Hashed_List<Simp_ClientEntity_HandOfBuddha> Simp_ClientEntity_HandOfBuddha::s_xList;

Simp_ClientEntity_HandOfBuddha::Simp_ClientEntity_HandOfBuddha(unsigned int)
{
    m_uLOSIgnoreGuid = ASURA_GUID_UNREGISTERED;
    m_xHandDirection.x = 0.0f;
    m_xHandDirection.y = 0.0f;
    m_xHandDirection.z = 0.0f;
    m_xCursorPosition.x = 0.0f;
    m_xCursorPosition.y = 0.0f;
    m_xCursorPosition.z = 0.0f;
    m_fHandMovementScale = 0.0f;
    m_fMovementAnimBlendWeight = 0.0f;
    m_fRotationSpeed = 0.0f;
    m_fActivationTime = 0.0f;
    m_pxOwnerPlayer = 0;
    m_pxCamVolume = 0;
    m_uObjectHoldingGuid = ASURA_GUID_UNREGISTERED;
    m_pxMovementAnimGroup = 0;
    m_pxActionAnimGroup = 0;
    m_pxCurrentAnimController = 0;
    m_pxMovementForwardBackAnimController = 0;
    m_pxMovementLeftRightAnimController = 0;
    m_pxCurrentAnimBlend = 0;
    m_pxMovementForwardBackAnimBlend = 0;
    m_pxMovementLeftRightAnimBlend = 0;
    m_uNextAnimToPlayHash = 0;
    m_uLastAnimToPlayHash = 0;
    m_iHOBBraceletPFXID = -1;
    m_iHOBDownLightPFXID = -1;
    m_iHOBCursorPFXID = -1;
    m_uBuddhaFlags = 0;
    Classification = SIMP_ENTITYCLASS_HANDOFBUDDHA;
    m_bFlicked = true;
    m_bLightningShot = true;
    m_xHandScreenPosition.x = (float)(Asura_Viewport::Width / 2) - 10.0f;
    m_xHandScreenPosition.y = (float)(Asura_Viewport::Height / 2) - 10.0f;
    m_uCursorColour = 0xffff0000;
    m_bObjectDropEnabled = true;
    m_bObjectPickupEnabled = true;
    AddToUpdateableList();
    s_xList.AddToList(this);
}

Simp_ClientEntity_HandOfBuddha::~Simp_ClientEntity_HandOfBuddha()
{
    RemoveFromUpdateableList(true);
    s_xList.RemoveFromList(this);
}

void Simp_ClientEntity_HandOfBuddha::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"HandOfBuddha.ScreenScrollRate", &s_fScreenScrollRate, 0.0f, 1.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.RenderTargetingSquare", &s_bRenderTargetSquare,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.FlickDamageRadius", &s_fFlickRange, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.FlickDamage", &s_fFlickDamage, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.LightningDamageRadius", &s_fLightningRange, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.LightningDamage", &s_fLightningDamage, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.MovementAnimBlendSpeed", &s_fMovementAnimBlendSpeed, 0.0f, 1.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.RotationAcceleration", &s_fRotationAcceleration, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.ActivationDelay", &s_fActivationDelay, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

void Simp_ClientEntity_HandOfBuddha::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_HandOfBuddha *pxHoB = new Simp_ClientEntity_HandOfBuddha(pxMsg->From);
    pxHoB->HandleMessage(pxMsg);
}

// True if a new action animation can start: the current one has finished or is one of the idles, and the new one
// isn't the one last started.
inline bool Simp_ClientEntity_HandOfBuddha::CanPlayAnim(unsigned int uAnimHash)
{
    return (!m_pxCurrentAnimController || m_pxCurrentAnimController->IsFinished() ||
            m_pxCurrentAnimController->m_uAnimationHash == 0x1795f9a7 ||    // "lisa_hog_idle"
            m_pxCurrentAnimController->m_uAnimationHash == 0x1795ae92 ||    // "lisa_hog_hold"
            m_pxCurrentAnimController->m_uAnimationHash == 0x7c4d1019) &&    // "lisa_hog_active"
           uAnimHash && uAnimHash != m_uLastAnimToPlayHash;
}

// True if the next action animation is one of the looping idles.
inline bool Simp_ClientEntity_HandOfBuddha::IsNextAnimIdle()
{
    return m_uNextAnimToPlayHash == 0x1795f9a7 || m_uNextAnimToPlayHash == 0x7c4d1019;    // "lisa_hog_idle", "lisa_hog_active"
}

// True if the next action animation loops.
inline bool Simp_ClientEntity_HandOfBuddha::IsNextAnimLooped()
{
    return IsNextAnimIdle() || m_uNextAnimToPlayHash == 0x1795ae92;    // "lisa_hog_hold"
}

// Clears the highlight on whatever object the hand last highlighted.
inline void Simp_ClientEntity_HandOfBuddha::UnhighlightObject()
{
    if (m_uHighlightedObjectGuid != ASURA_GUID_UNREGISTERED) {
        Simp_ClientEntity_PhysicalObject *pxObject = Simp_ClientEntity_PhysicalObject::s_xList.FindObject(m_uHighlightedObjectGuid, false);
        if (pxObject && pxObject->m_xShapeInstance.m_pxAnimation)
            Simp_SpecialFX::SetAnimationProjectFlag(pxObject->m_xShapeInstance.m_pxAnimation, 256, false);
        m_uHighlightedObjectGuid = ASURA_GUID_UNREGISTERED;
    }
}

// Server state, activation (with its player and camera volume), and the drop and pickup switches.
bool Simp_ClientEntity_HandOfBuddha::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID) {
    case ASURA_MSG_CLIENTUPDATE:
        ((const Simp_HandOfBuddha_ServerToClient_Message *)pxMsg->m_pData)->Extract_Buddha(this, pxMsg->GetSentTime());
        return true;
    case SIMP_MSGID_ACTIVATE_HANDOFBUDDHA: {
        const unsigned int *puGuids = (const unsigned int *)pxMsg->m_pData;
        const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(puGuids[0]);
        if (pxPlayer) {
            m_fMovementAnimBlendWeight = 0.0f;
            m_bAnimsSetup = false;
            m_pxMovementForwardBackAnimController = 0;
            m_pxMovementLeftRightAnimController = 0;
            m_uObjectHoldingGuid = ASURA_GUID_UNREGISTERED;
            m_uObjectToPickupGuid = ASURA_GUID_UNREGISTERED;
            m_uHighlightedObjectGuid = ASURA_GUID_UNREGISTERED;
            m_pxCurrentAnimController = 0;
            m_pxActionAnimGroup = 0;
            m_pxMovementAnimGroup = 0;
            m_pxCurrentAnimBlend = 0;
            m_pxMovementForwardBackAnimBlend = 0;
            m_pxMovementLeftRightAnimBlend = 0;
            m_bRequestObjectDrop = false;
            m_bRequestObjectPickup = false;
            m_bRequestExit = false;
            m_pxOwnerPlayer = Simp_Player::FindEntity(pxPlayer->m_uOwnerGUID);
            m_pxCamVolume = (Simp_ClientEntity_CameraVolume *)Asura_ClientEntity_CameraVolume::FindEntity(puGuids[1]);
            if (m_pxCamVolume)
                m_pxCamVolume->SetOwnerGuid(puGuids[0]);
            m_bActivationPending = true;
            m_fActivationTime = Asura_Timers::s_fLocalScaledTime;
        }
        return true;
    }
    case SIMP_MSGID_SET_OBJECT_DROP_ENABLED:
        m_bObjectDropEnabled = *(const bool *)pxMsg->m_pData;
        return true;
    case SIMP_MSGID_SET_OBJECT_PICKUP_ENABLED:
        m_bObjectPickupEnabled = *(const bool *)pxMsg->m_pData;
        return true;
    }
    return Asura_Entity::HandleMessage(pxMsg);
}

// Takes control. Faces the hand the way a fixed-angle camera volume looks, moves the sound centre to the hand and
// clears the effects.
void Simp_ClientEntity_HandOfBuddha::Activate()
{
    if (m_pxOwnerPlayer) {
        if (m_pxCamVolume) {
            m_pxCamVolume->m_bActive = true;
            if (m_pxCamVolume->GetProperty().m_xShared.m_iType == 6) {
                Asura_Euler_3 xEuler;
                xEuler.FromMatrix(m_xCurrentOrientation);
                xEuler.y = m_pxCamVolume->GetProperty().m_xFixedAngle.m_fRotation;
                xEuler.ToMatrix(m_xCurrentOrientation);
                Asura_Sound_System::SetUseAutomaticSoundCentre(false);
                UpdateSoundCentre();
            }
        }
        m_bActive = true;
        m_bActivationPending = false;
        m_iHOBBraceletPFXID = -1;
        m_iHOBDownLightPFXID = -1;
        m_iHOBCursorPFXID = -1;
        m_bActivationSoundPending = true;
    } else {
        m_bActive = false;
    }
}

// Gives control back. Exit sound, automatic sound centre, highlighted object, effects.
void Simp_ClientEntity_HandOfBuddha::ExitHandOfBuddha()
{
    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x6efda3e8, false);    // "code_lisa_hob_stop"
    if (pxEvent)
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
    Asura_Sound_System::SetUseAutomaticSoundCentre(true);
    UnhighlightObject();
    if (m_pxCamVolume)
        m_pxCamVolume->m_bActive = false;
    m_uObjectHoldingGuid = ASURA_GUID_UNREGISTERED;
    m_uObjectToPickupGuid = ASURA_GUID_UNREGISTERED;
    m_bActive = false;
    m_bActivationPending = false;
    unsigned int uPFXID = m_iHOBDownLightPFXID;
    Asura_PFX_System::s_xHandler.DestroyEffect(uPFXID);
    uPFXID = m_iHOBCursorPFXID;
    Asura_PFX_System::s_xHandler.DestroyEffect(uPFXID);
}

// Starts an action animation, tweened in from the current one.
void Simp_ClientEntity_HandOfBuddha::PlayActionAnim(Asura_Animation *pxHandAnim, unsigned int uAnimHash, bool bLooped)
{
    if (uAnimHash) {
        m_pxCurrentAnimBlend = new Asura_AnimationBlend_Tween(0.1f, false);
        if (m_pxCurrentAnimController && m_pxCurrentAnimController->IsLooped())
            m_pxCurrentAnimController->SetLooped(false);
        unsigned int uFlags = 5;
        if (bLooped)
            uFlags |= 0x10000;
        m_pxCurrentAnimController = pxHandAnim->CreateControllerAnimation(uAnimHash, uFlags, 0, uAnimHash, m_pxCurrentAnimBlend,
                                                                          m_pxActionAnimGroup);
        m_pxCurrentAnimController->ChangeState(Asura_AnimationController_Animation::PLAYING);
        m_uLastAnimToPlayHash = uAnimHash;
    }
}

void Simp_ClientEntity_HandOfBuddha::Update()
{
    if (!m_bActive && m_bActivationPending) {
        if (m_fActivationTime <= Asura_Timers::GetLocalScaledTime() - s_fActivationDelay) {
            Activate();
        } else {
            UnhighlightObject();
            return;
        }
    }

    Simp_ClientEntity_PhysicalObject *pxHand = Simp_ClientEntity_PhysicalObject::FindEntity(m_uLOSIgnoreGuid);
    if (!pxHand)
        return;

    float fGameTimeSlice = 100.0f * Asura_Timers::GetGameTimeSlice();

    Simp_ClientEntity_PhysicalObject *pxHeld = Simp_ClientEntity_PhysicalObject::FindEntity(m_uObjectHoldingGuid);
    if (pxHeld) {
        if (pxHeld->IsDestroyed()) {
            m_bPickingUpOrDropping = false;
            m_uObjectHoldingGuid = ASURA_GUID_UNREGISTERED;
        }
    } else {
        m_bPickingUpOrDropping = false;
    }

    if (m_bActive && pxHand) {
        pxHand->m_bEntityAlwaysMoves = true;
        Asura_Animation *pxHandAnim = pxHand->m_xShapeInstance.m_pxAnimation;
        if (pxHandAnim) {
            if (!m_bAnimsSetup) {
                if (!Simp_ClientEntity_PhysicalObject::FindEntity(m_uObjectHoldingGuid)) {
                    if (!m_pxActionAnimGroup)
                        m_pxActionAnimGroup = pxHandAnim->CreateControllerGroup(0x06758c62, 0x10001, 0x8001, 0, 0);
                    m_pxCurrentAnimController = pxHandAnim->CreateControllerAnimation(0x1795f9a7, 5, 0, 0x1795f9a7, 0,    // "lisa_hog_idle"
                                                                                      m_pxActionAnimGroup);
                    if (!m_pxMovementAnimGroup) {
                        m_pxMovementLeftRightAnimBlend = new Asura_AnimationBlend(1.0f, false);
                        m_pxMovementAnimGroup = pxHandAnim->CreateControllerGroup(0x24c529ea, 0x10001, 0x8001,
                                                                                  m_pxMovementLeftRightAnimBlend, 0);
                    }
                    if (!m_pxMovementLeftRightAnimController) {
                        m_pxMovementLeftRightAnimController = pxHandAnim->CreateControllerAnimation(
                            0xdb66bf48, 5, 0, 0xdb66bf48, 0, m_pxMovementAnimGroup);    // "lisa_hog_moveL"
                        m_pxMovementLeftRightAnimController->ChangeState(Asura_AnimationController_Animation::PLAYING);
                        m_pxMovementLeftRightAnimController->SetParametricTimer(
                            m_pxMovementLeftRightAnimController->m_fParametricEndTime, true);
                        m_pxMovementLeftRightAnimController->ChangeState(Asura_AnimationController_Animation::PAUSED);
                    }
                }
                m_pxCurrentAnimController = 0;
                m_bAnimsSetup = true;
            }

            if (!m_pxCurrentAnimController) {
                m_bPickingUpOrDropping = false;
            } else if (m_pxCurrentAnimController->IsFinished()) {
                if (m_uLastAnimToPlayHash == 0x96329b8f || m_uLastAnimToPlayHash == 0x1793e8c2)    // "lisa_hog_pickup", "lisa_hog_drop"
                    m_bPickingUpOrDropping = false;
            }

            if (CanPlayAnim(m_uNextAnimToPlayHash)) {
                bool bLooped = IsNextAnimLooped();
                unsigned int uAnim = m_uNextAnimToPlayHash;
                PlayActionAnim(pxHandAnim, uAnim, bLooped);
            }
        }

        if (Simp_ClientEntity_PhysicalObject::FindEntity(m_uObjectToPickupGuid))
            m_uCursorColour = 0xff00ff00;
        else
            m_uCursorColour = 0xffff0000;

        UpdateInput(fGameTimeSlice, pxHandAnim);
        UpdateSoundCentre();

        if (m_iHOBBraceletPFXID == -1 && pxHandAnim) {
            m_iHOBBraceletPFXID = Simp_PFX_ParticleObject::Create(axHOB_BRACELET_PFX_POSITIONS, 10, 0xa955d068, 527);    // "LisaHogPearls_E"
            Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(m_iHOBBraceletPFXID, true);
            if (pxAttachment) {
                pxAttachment->SetStartOnFirstUpdate(true);
                if (!pxAttachment->LinkAttachment(pxHandAnim, 0x95f96e00, true))    // "Lisa_HOG_pearls"
                    m_iHOBBraceletPFXID = -2;
            }
        }

        if (Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted)
            UpdateFlick();
        if (Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted)
            UpdateLightning();
    }

    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_HANDOFBUDDHA_CLIENT_TO_SERVER, sizeof(Simp_HandOfBuddha_ClientToServer_Message), 0, 0);
    if (pxMessage) {
        ((Simp_HandOfBuddha_ClientToServer_Message *)pxMessage->m_pData)->FillIn_Buddha(this);
        pxMessage->To = GetGuid();
        pxMessage->From = GetGuid();
        if (!m_bActive)
            pxMessage->UseGuaranteedDelivery();
        Asura_Network::Send(pxMessage, true, true);
    }

    if (m_bActive) {
        unsigned int uHighlightGuid = m_uObjectHoldingGuid;
        bool bPickup = false;
        if (uHighlightGuid == ASURA_GUID_UNREGISTERED) {
            uHighlightGuid = m_uObjectToPickupGuid;
            bPickup = true;
        }
        if (m_uHighlightedObjectGuid != uHighlightGuid) {
            UnhighlightObject();
            m_uHighlightedObjectGuid = uHighlightGuid;
            if (uHighlightGuid != ASURA_GUID_UNREGISTERED) {
                Simp_ClientEntity_PhysicalObject *pxObject = Simp_ClientEntity_PhysicalObject::FindEntity(m_uHighlightedObjectGuid);
                if (pxObject && pxObject->m_xShapeInstance.m_pxAnimation) {
                    Simp_SpecialFX::SetAnimationProjectFlag(pxObject->m_xShapeInstance.m_pxAnimation, 256, true);
                    Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_HUD_LIGHT, GetGuid());
                }
            }
        }
        if (bPickup)
            Simp_SpecialFX::s_xGlowColour = Asura_RGBA(0.0f, 1.0f, 0.0f, 1.0f);
        else
            Simp_SpecialFX::s_xGlowColour = Asura_RGBA(1.0f, 0.0f, 0.0f, 1.0f);
    } else {
        UnhighlightObject();
    }
}

// Puts the cursor where the hand points (straight down from above the hand onto whatever's below), and works out
// the hand's screen position.
void Simp_ClientEntity_HandOfBuddha::UpdatePosition(const Asura_Vector_3 &xHandPos)
{
    if (m_bActive) {
        Asura_Vector_3 xAboveEnv = m_xCurrentPosition;
        xAboveEnv.y = xHandPos.y;
        Asura_Vector_3 xUp(0.0f, 1.0f, 0.0f);
        Asura_LOS_InputData xLOSInput;
        xLOSInput.Initialise(xAboveEnv, xUp, m_uObjectHoldingGuid, 50.0f, true, 0);
        const Asura_LOS_OutputData *xLOSOutput = Simp_LOS::TestAgainstEverythingExceptActorsAndAwakeHobObjects(&xLOSInput);
        m_xCursorPosition = xHandPos;
        if (xLOSOutput->m_bHitEnvironment)
            m_xCursorPosition.y = xAboveEnv.y + xLOSOutput->m_fDistanceToIntersection;
        else
            m_xCursorPosition.y = 50.0f + xAboveEnv.y;
        Asura_Vector_3 xScreenPos = m_xCursorPosition;
        m_xCursorPosition.y -= 0.75f;
        Asura_Camera::ProjectWorldCoordsToScreenSpace(xScreenPos, true);
        m_xHandScreenPosition.x = xScreenPos.x;
        m_xHandScreenPosition.y = xScreenPos.y;
    }
}

// Player controls: exit toggle, hand movement and its animation blend, camera rotation, lightning and smash
// animations, and the pickup/drop requests.
void Simp_ClientEntity_HandOfBuddha::UpdateInput(float fGameTimeSlice, Asura_Animation *pxHandAnim)
{
    Simp_Player *pxOwner = m_pxOwnerPlayer;
    if (!pxOwner)
        return;

    if (pxOwner->GetControlData()->m_bHoBToggle) {
        if (!Simp_ClientEntity_PhysicsObject::FindEntity(m_uObjectHoldingGuid))
            m_bRequestExit = true;
    }

    Asura_Vector_3 xDir(m_xCurrentOrientation.e11, 0.0f, m_xCurrentOrientation.e31);
    m_xHandDirection = -xDir * pxOwner->GetControlData()->m_xHoBDirection.x * m_fHandMovementScale;
    xDir = Asura_Vector_3(m_xCurrentOrientation.e13, 0.0f, m_xCurrentOrientation.e33);
    xDir.y = 0.0f;
    xDir.Normalise();
    m_xHandDirection += -xDir * pxOwner->GetControlData()->m_xHoBDirection.y * m_fHandMovementScale;
    m_xHandDirection.y = 0.0f;

    m_fMovementAnimBlendWeight = 0.0f;
    if (m_fMovementAnimBlendWeight <= 0.0f) {
        if (m_pxMovementLeftRightAnimController && m_pxMovementLeftRightAnimController->m_uAnimationHash != 0xdb66bf48) {    // "lisa_hog_moveL"
            m_pxMovementLeftRightAnimController = pxHandAnim->CreateControllerAnimation(0xdb66bf48, 5, 0, 0xdb66bf48, 0,    // "lisa_hog_moveL"
                                                                                        m_pxMovementAnimGroup);
            m_pxMovementLeftRightAnimController->ChangeState(Asura_AnimationController_Animation::PLAYING);
            m_pxMovementLeftRightAnimController->SetParametricTimer(
                m_pxMovementLeftRightAnimController->m_fParametricEndTime, true);
            m_pxMovementLeftRightAnimController->ChangeState(Asura_AnimationController_Animation::PAUSED);
        }
        if (m_pxMovementLeftRightAnimBlend)
            m_pxMovementLeftRightAnimBlend->SetWeight(-1.0f * m_fMovementAnimBlendWeight);
    } else {
        if (m_pxMovementLeftRightAnimController && m_pxMovementLeftRightAnimController->m_uAnimationHash != 0xdb66bf4e) {    // "lisa_hog_moveR"
            m_pxMovementLeftRightAnimController = pxHandAnim->CreateControllerAnimation(0xdb66bf4e, 5, 0, 0xdb66bf4e, 0,    // "lisa_hog_moveR"
                                                                                        m_pxMovementAnimGroup);
            m_pxMovementLeftRightAnimController->ChangeState(Asura_AnimationController_Animation::PLAYING);
            m_pxMovementLeftRightAnimController->SetParametricTimer(
                m_pxMovementLeftRightAnimController->m_fParametricEndTime, true);
            m_pxMovementLeftRightAnimController->ChangeState(Asura_AnimationController_Animation::PAUSED);
        }
        if (m_pxMovementLeftRightAnimBlend)
            m_pxMovementLeftRightAnimBlend->SetWeight(m_fMovementAnimBlendWeight);
    }

    if (m_bCameraRotationEnabled) {
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(m_xCurrentOrientation);
        m_fRotationSpeed += fGameTimeSlice * (s_fRotationAcceleration *
                                              (pxOwner->GetControlData()->m_fHoBLookHorizontal - m_fRotationSpeed));
        xEuler.y += 0.02f * m_fRotationSpeed * fGameTimeSlice;
        xEuler.ToMatrix(m_xCurrentOrientation);
    }

    if (Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted && pxOwner->GetControlData()->m_bHoBLightning &&
        !m_bPickingUpOrDropping && m_uObjectHoldingGuid == ASURA_GUID_UNREGISTERED && CanPlayAnim(0x546096e6)) {    // "lisa_hog_attack_lightning"
        {
            m_bLightningShot = false;
            PlayActionAnim(pxHandAnim, 0x546096e6, false);    // "lisa_hog_attack_lightning"
        }
    }

    if (Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted && pxOwner->GetControlData()->m_bHoBFlick &&
        !m_bPickingUpOrDropping && m_uObjectHoldingGuid == ASURA_GUID_UNREGISTERED && CanPlayAnim(0x4d64be27)) {    // "lisa_hog_attack_flick"
        {
            m_bFlicked = false;
            PlayActionAnim(pxHandAnim, 0x4d64be27, false);    // "lisa_hog_attack_flick"
        }
    }

    m_bRequestObjectPickup = false;
    m_bRequestObjectDrop = false;
    if (!m_bPickingUpOrDropping) {
        if (m_uObjectHoldingGuid == ASURA_GUID_UNREGISTERED && m_bObjectPickupEnabled && pxOwner->GetControlData()->m_bHoBObjectPickup &&
            CanPlayAnim(0x96329b8f)) {    // "lisa_hog_pickup"
            m_bRequestObjectPickup = true;
        } else if (m_uObjectHoldingGuid != ASURA_GUID_UNREGISTERED && m_bObjectDropEnabled && pxOwner->GetControlData()->m_bHoBObjectDrop) {
            m_bRequestObjectDrop = true;
        }
    }
}

// Takes hold of the object under the cursor.
void Simp_ClientEntity_HandOfBuddha::PickupObject()
{
    Simp_ClientEntity_PhysicalObject *pxObject = Simp_ClientEntity_PhysicalObject::FindEntity(m_uObjectToPickupGuid);
    if (pxObject) {
        m_uObjectHoldingGuid = m_uObjectToPickupGuid;
        if (pxObject)
            pxObject->m_bEntityAlwaysMoves = true;
        m_bPickingUpOrDropping = true;
        m_bRequestObjectPickup = false;
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa06544e2, false);    // "code_lisa_hob_pickup"
        if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
    }
}

// Lets go of the held object.
void Simp_ClientEntity_HandOfBuddha::DropObject()
{
    Simp_ClientEntity_PhysicsObject *pxObject = Simp_ClientEntity_PhysicsObject::FindEntity(m_uObjectHoldingGuid);
    if (pxObject) {
        pxObject->m_bEntityAlwaysMoves = false;
        m_uObjectHoldingGuid = ASURA_GUID_UNREGISTERED;
        m_bPickingUpOrDropping = true;
        m_bRequestObjectDrop = false;
    }
}

void Simp_ClientEntity_HandOfBuddha::SetObjectToPickupGuid(unsigned int uGuid)
{
    m_uObjectToPickupGuid = uGuid;
}

// Halfway through the smash anim. Every NPC in range gets knocked away from the hand, and an effect for whatever
// the smash hit plays at the cursor.
void Simp_ClientEntity_HandOfBuddha::UpdateFlick()
{
    if (m_pxCurrentAnimController && m_pxCurrentAnimController->m_uAnimationHash == 0x4d64be27 &&    // "lisa_hog_attack_flick"
        m_pxCurrentAnimController->GetParametricTimer() >=
            (m_pxCurrentAnimController->GetParametricEndTime() - m_pxCurrentAnimController->GetParametricStartTime()) / 2.0f &&
        !m_bFlicked) {
        m_bFlicked = true;
        {
            Asura_Hashed_List_ConstIt<Simp_ClientActor_NPC> xIt(&Simp_ClientActor_NPC::s_xList);
            while (!xIt.Done()) {
                const Simp_ClientActor_NPC *pxNPC = xIt.GetCurrent();
                if (pxNPC) {
                    Asura_Vector_3 xFlickDirection = *pxNPC->GetCurrentPosition() - m_xCurrentPosition;
                    xFlickDirection.y = 0.0f;
                    if (xFlickDirection.MagnitudeSquared() < s_fFlickRange * s_fFlickRange) {
                        xFlickDirection.Normalise();
                        Simp_Damage_System::DealDamage(GetGuid(), pxNPC->GetGuid(), xFlickDirection, s_fFlickDamage,
                                                       SIMP_DT_HOB_FLICK, 0, 0, Asura_Maths::ZeroVector3, 1);
                    }
                }
                xIt.Next();
            }
        }
        Asura_LOS_InputData xLOSInput;
        xLOSInput.Initialise(m_xCursorPosition + Asura_Vector_3(0.0f, -0.5f, 0.0f), Asura_Vector_3(0.0f, 2.0f, 0.0f),
                             GetGuid(), 2.5f);
        const Asura_LOS_OutputData *pxLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
        Asura_LOS_OutputData xLOSOutput = *pxLOSOutput;
        Asura_Entity_System::FindEntityInLOS(&xLOSInput, &xLOSOutput);
        unsigned int uEffect = 0x8980112d;    // "Hob_flick_E"
        if (!xLOSOutput.m_uHitEntity) {
            switch (Simp_Material_System::GetMaterialTypeFromMaterialID(pxLOSOutput->m_sMaterialID)) {
            case SIMP_MATERIAL_TYPE_PUDDLE: uEffect = 0x157f4bf5; break;   // "Gen_WaterSplash_E"
            case SIMP_MATERIAL_TYPE_BLOOD: uEffect = 0x28fd1201; break;   // "Gen_Blood_splash_E"
            case SIMP_MATERIAL_TYPE_LAVA: uEffect = 0xc34827fc; break;   // "Gen_Lavasplash_E"
            case SIMP_MATERIAL_TYPE_GOO: uEffect = 0x4542c7a5; break;   // "Gen_GooSplash_E"
            case SIMP_MATERIAL_TYPE_CHOCOLATE: uEffect = 0x0ad10115; break;   // "Gen_Chocsplash_E"
            }
        }
        Asura_Vector_3 xOrientDir(0.0f, -1.0f, 0.0f);
        if (uEffect == 0x8980112d) {    // "Hob_flick_E"
            xOrientDir.x = 1.0f;
            xOrientDir.y = 0.0f;
        }
        Asura_PFX_Entity_Effect::Create(m_xCursorPosition, xOrientDir, uEffect, 0, 15);
        Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY_LONG, m_xCursorPosition);
    }
}

// Halfway through the lightning anim. Plays the bolt's effect at the hand's marker, and every NPC in range is struck
// and shows the hit effect.
void Simp_ClientEntity_HandOfBuddha::UpdateLightning()
{
    if (m_pxCurrentAnimController && m_pxCurrentAnimController->m_uAnimationHash == 0x546096e6 &&    // "lisa_hog_attack_lightning"
        m_pxCurrentAnimController->GetParametricTimer() >=
            (m_pxCurrentAnimController->GetParametricEndTime() - m_pxCurrentAnimController->GetParametricStartTime()) / 2.0f &&
        !m_bLightningShot) {
        m_bLightningShot = true;
        Asura_Vector_3 xLightningPosition;
        xLightningPosition.Zero();
        m_pxCurrentAnimController->m_pxAsuraAnimation->GetMarkerLocationFromHash(0x00346332, &xLightningPosition, 0, true, -1);   // "palm"
        Asura_PFX_Entity_Effect::Create(xLightningPosition, Asura_Vector_3(0.0f, 0.0f, 1.0f), 0x3103462c, 0, 15);    // "HOB_LIGHTNING_E"
        Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY, m_xCursorPosition);
        Asura_Hashed_List_ConstIt<Simp_ClientActor_NPC> xIt(&Simp_ClientActor_NPC::s_xList);
        while (!xIt.Done()) {
            const Simp_ClientActor_NPC *pxNPC = xIt.GetCurrent();
            if (pxNPC) {
                Asura_Vector_3 xFromLightningImpactDirection = *pxNPC->GetCurrentPosition() - m_xCurrentPosition;
                xFromLightningImpactDirection.y = 0.0f;
                if (xFromLightningImpactDirection.MagnitudeSquared() < s_fLightningRange * s_fLightningRange) {
                    Simp_Damage_System::DealDamage(GetGuid(), pxNPC->GetGuid(), xFromLightningImpactDirection,
                                                   s_fLightningDamage, SIMP_DT_HOB_LIGHTNING, 0, 0,
                                                   Asura_Maths::ZeroVector3, 1);
                    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX, sizeof(Simp_MsgData_PlayPFX),
                                                                        pxNPC->GetClassification(), 0);
                    if (pxMsg) {
                        Simp_MsgData_PlayPFX *pxData = (Simp_MsgData_PlayPFX *)pxMsg->GetData();
                        pxData->m_uPFXEffectHash = 0x1b1f5b00;    // "HOB_Lightning death_E"
                        pxData->m_uMarkerHash = 0;
                        pxData->m_bAttach = true;
                        pxMsg->From = pxNPC->GetGuid();
                        Send(pxMsg, pxNPC->GetGuid());
                    }
                }
            }
            xIt.Next();
        }
    }
}

// Draws the hand's effects: activation sound, the down light under the hand, the cursor and the targeting square.
void Simp_ClientEntity_HandOfBuddha::Render()
{
    Simp_ClientEntity_PhysicalObject *pxHand = Simp_ClientEntity_PhysicalObject::FindEntity(m_uLOSIgnoreGuid);
    if (m_bActive && pxHand) {
        Asura_Animation *pxHandAnim;
        Asura_PFX_Entity_Effect *pxEffect;
        Asura_Vector_3 xDisplayHandPos = *pxHand->GetCurrentPosition();
        m_xCurrentPosition = xDisplayHandPos;
        UpdatePosition(xDisplayHandPos);
        if (m_bActivationSoundPending) {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x70b6a53c, false);    // "code_lisa_hob_start"
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, pxHand->GetCurrentPosition(), 1.0f);
            m_bActivationSoundPending = false;
        }
        pxHandAnim = pxHand->m_xShapeInstance.m_pxAnimation;
        if (pxHandAnim) {
            if (m_iHOBDownLightPFXID == -1) {
                Asura_Vector_3 xDownLightPosition;
                    xDownLightPosition.Zero();
                pxHandAnim->GetMarkerLocationFromHash(0x00346332, &xDownLightPosition, 0, true, -1);   // "palm"
                m_iHOBDownLightPFXID = Asura_PFX_Entity_Effect::Create(xDownLightPosition, Asura_Vector_3(0.0f, 0.0f, 1.0f),
                                                                       0xa287bae8, 0, 15);    // "Hob_downlightfx_E"
            } else {
                pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_iHOBDownLightPFXID);
                if (pxEffect && pxHand) {
                    Asura_Vector_3 xDownLightPosition;
                    xDownLightPosition.Zero();
                    pxHandAnim->GetMarkerLocationFromHash(0x00346332, &xDownLightPosition, 0, true, -1);   // "palm"
                    pxEffect->SetPosition(xDownLightPosition, false);
                }
            }
        }
        if (m_iHOBCursorPFXID == -1) {
            unsigned short usViewFlags = 15;
            if (m_pxCamVolume) {
                const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(m_pxCamVolume->GetOwnerGuid());
                if (pxPlayer && pxPlayer->m_pxGameCamera)
                    usViewFlags = 1 << pxPlayer->m_pxGameCamera->GetCameraIndex();
            }
            m_iHOBCursorPFXID = Asura_PFX_Entity_Effect::Create(m_xCursorPosition, Asura_Vector_3(0.0f, 0.0f, 1.0f),
                                                                0x650a0312, 0, usViewFlags);    // "Hob_Cursorfx_E"
        } else {
            Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_iHOBCursorPFXID);
            if (pxEffect)
                pxEffect->SetPosition(m_xCursorPosition, false);
        }
        if (s_bRenderTargetSquare) {
            Asura_Render::Overlay.SetRectXY(m_xHandScreenPosition.x - 10.0f, m_xHandScreenPosition.y - 10.0f, 20.0f, 20.0f);
            Asura_Render::Overlay.Colour = m_uCursorColour;
            Asura_Render::Overlay.TextureIndex = -1;
            Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_OFF;
            Asura_Render::Overlay.Render(true);
        }
    }
}

// Hand object's position, or this entity's own once the hand has gone.
Asura_Vector_3 *Simp_ClientEntity_HandOfBuddha::GetCurrentPosition() const
{
    Simp_ClientEntity_PhysicalObject *pxHand = Simp_ClientEntity_PhysicalObject::FindEntity(m_uLOSIgnoreGuid);
    if (pxHand)
        return pxHand->GetCurrentPosition();
    return (Asura_Vector_3 *)&m_xCurrentPosition;
}

// Each active camera hears from its player. Lisa hears from the hand's cursor, the others from the camera.
void Simp_ClientEntity_HandOfBuddha::UpdateSoundCentre()
{
    Asura_Sound_System::SetUseAutomaticSoundCentre(false);
    int iSoundCentre = 0;
    for (int iCameraIndex = 0; iCameraIndex < Asura_Camera::GetNumberOfCameras(); ++iCameraIndex) {
        Asura_Camera::SetCameraIndex(iCameraIndex);
        if (Asura_Camera::IsCameraActive()) {
            for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done();
                 xIt.Next()) {
                const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
                if (pxPlayer->IsActive() && iCameraIndex == pxPlayer->m_pxGameCamera->GetCameraIndex()) {
                    if (pxPlayer->GetCharacterType() == SIMP_CHARACTER_TYPE_LISA)
                        Asura_Sound_System::SetSoundCentre(iSoundCentre, m_xCursorPosition, Asura_Camera::GetOrientation());
                    else
                        Asura_Sound_System::SetSoundCentre(iSoundCentre, Asura_Camera::GetPosition(),
                                                           Asura_Camera::GetOrientation());
                    break;
                }
            }
            ++iSoundCentre;
        }
    }
}
