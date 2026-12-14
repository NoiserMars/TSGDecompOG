// Client half of every game character (players, buddies, NPCs). Anims from its anim table (plus an idle actor's
// fidgets), gamescene anim sequences, dialogue anims. Blinks, poses head and aim, drives its blob shadow effect (and
// a mob member's mob shadow). Footstep and body-fall sounds from anim flags. Every client actor is kept in a list.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_SpecialFX.h"

// Outline and darken colours for the special effects.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

#include "Simp_ClientEntity_Actor.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_ClientActor_BuddyBart.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_Player_Message.h"
#include "Simp_Client.h"
#include "Simp_Moves.h"
#include "Simp_NPC_Moves.h"
#include "Simp_Player_Melee_Moves.h"
#include "Simp_Movement_System.h"
#include "Simp_Animation_Posable.h"
#include "Simp_OnModelAnimation_System.h"
#include "Simp_Material_System.h"
#include "Simp_Material_Sound_System.h"
#include "Simp_Dialogue_Manager.h"
#include "Simp_Dynamic_Extents.h"
#include "Simp_LOS.h"
#include "Axon_System.h"
#include "Axon_Gamescene_AnimTemplate_System.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Classified_List.h"
#include "Asura_Animation.h"
#include "Asura_Animation_System.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimationController_Group.h"
#include "Asura_AnimTable.h"
#include "Asura_AnimTable_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Blueprint.h"
#include "Asura_Blueprint_System.h"
#include "Asura_TextureManagement.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Camera.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_CommandConsole.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_ServerEntity_PhysicalObject.h"
#include "MSL_math.h"
#include "Asura_Maths.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Sound_Event.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// The actor list uses its own ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_Actor>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Actor> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Actor>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Blob shadow console variables: its scale at the largest and smallest height above the ground, those heights, the
// bounding-box-to-size factor, and the camera distance past which it isn't drawn.
float Simp_ClientEntity_Actor::s_fMaxBlobShadowScale = 1.3f;
float Simp_ClientEntity_Actor::s_fMinBlobShadowScale = 0.5f;
float Simp_ClientEntity_Actor::s_fMaxBlobShadowDistance = 10.0f;
float Simp_ClientEntity_Actor::s_fMinBlobShadowDistance = 0.5f;
float Simp_ClientEntity_Actor::s_fBlobShadowBBSizeFactor = 1.4f;
float Simp_ClientEntity_Actor::s_fBlobShadowCameraDistanceThreshold = 40.0f;

const float Simp_ClientEntity_Actor::s_fMinFidgetTime = 12.0f;

// Every client actor.
Asura_Hashed_List<Simp_ClientEntity_Actor> Simp_ClientEntity_Actor::s_xList(5);

// Angle limits for an actor's aim and head while posing.
static Asura_Euler_3 xSIMP_ACTOR_POSE_AIM_LIMTS_HIGH(0.2617994f, 0.7853982f, 0.0f);
static Asura_Euler_3 xSIMP_ACTOR_POSE_AIM_LIMTS_LOW(-0.34906587f, -0.7853982f, 0.0f);
static Asura_Euler_3 xSIMP_ACTOR_POSE_HEAD_LIMTS_HIGH(0.5235988f, 0.7853982f, 0.0f);
static Asura_Euler_3 xSIMP_ACTOR_POSE_HEAD_LIMTS_LOW(-0.5235988f, -0.7853982f, 0.0f);

// Finds a targetable object by Guid, skipping destroyed objects and deleted nodes.
static inline Simp_ClientEntity_PhysicalObject *FindTargetableEntity(unsigned int guid)
{
    Simp_ClientEntity_PhysicalObject *pxObject;
    Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject> *pxNode;
    if (guid == 999) return 0;
    for (pxNode = Simp_ClientEntity_PhysicalObject::s_xTargetList.m_ppxHeadOfList[
             guid & (Simp_ClientEntity_PhysicalObject::s_xTargetList.m_uHashSize - 1)];
         pxNode; pxNode = pxNode->m_pxNext) {
        pxObject = pxNode->m_pxObject;
        if (guid == pxObject->Guid && !pxObject->IsDestroyed() && !pxNode->m_bDeleted)
            return pxObject;
    }
    return 0;
}

inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

// Sound message: who made the sound, where, how far it carries, and what kind.
struct Simp_Msg_RegisterSound {
    unsigned int m_uSourceGuid;
    unsigned int m_uClassification;
    Asura_Vector_3 m_xPosition;
    float m_fRange;
    unsigned int m_uSoundType;
};

// Daze message: whether the actor is dazed, and whether its stun ends.
struct Simp_Msg_Dazed {
    unsigned int m_bDazed:1, m_bEndStun:1;
};

// Adds the animation table's mirror and reverse flags for an animation.
static inline void AddAnimTableFlags(const Simp_ClientEntity_Actor *pxActor, unsigned int uAnimID, unsigned int &uFlags)
{
    const Asura_AnimTable *pxTable = pxActor->m_pxAnimTable;
    if (pxTable->m_ppxAnimFlags) {
        const Asura_AnimTable_AnimFlags &xFlags = pxTable->GetAnimFlags(pxActor->m_uCurrentAnimTablePage, uAnimID, 0);
        if (xFlags.m_bMirrored)
            uFlags |= 0x40000;
        if (xFlags.m_bReversed)
            uFlags |= 0x20000;
    }
}

// Gives a running death-volume move a new respawn point.
static inline void SetDeathVolumeRespawn(Simp_Move_DeathVolume *pxMove, Asura_Vector_3 xPosition, float fOri)
{
    pxMove->m_xRespawn = xPosition;
    pxMove->m_fRespawnOri = fOri;
    pxMove->m_bHasDropped = true;
}

// True if a move plays its own animation (not a secondary one).
static inline bool IsPrimaryAnimMove(const Simp_Move *pxMove)
{
    return pxMove->m_uAnimID && !pxMove->m_bSecondaryAnim;
}

// True if the actor is playing a gamescene animation.
static inline bool HasGamesceneAnimController(const Simp_ClientEntity_Actor *pxActor)
{
    return pxActor->m_uCurrentGamesceneAnimControllerHash != 0;
}

// True if the actor has picked a fidget animation.
static inline bool HasFidgetAnim(const Simp_ClientEntity_Actor *pxActor)
{
    return pxActor->m_uFidgetHash != 0;
}

// True if a gamescene animation sequence has a start time.
static inline bool IsSequenceStarted(const Axon_Gamescene_AnimSequenceData &xData)
{
    return xData.m_fStartTimer != -1.0e30f;
}

Simp_ClientEntity_Actor::Simp_ClientEntity_Actor()
    : m_pxMovementSystem(0), m_pxCurrentAnimationTemplateEntry(0), m_pxCurrentFidgetAnimationTemplate(0),
      m_fGamesceneAnimSequenceFidgetTimer(0.0f), m_fGamesceneAnimSequenceFidgetDurationTimer(0.0f),
      m_uCurrentGamesceneAnimControllerHash(0), m_uFlags(0), m_pxAnimTable(0), m_uCurrentAnimControllerHash(0),
      m_uCurrentAnimTablePage(0), m_pxAnimForOtherCamera(0), m_uShadowPFXID(0), m_uSecondaryShadowPFXID(0),
      m_uSecondaryShadowTemplateHash(0), m_uCodeAnimFlags(0), m_fInitialHealth(100.0f),
      m_eAllegiance(SIMP_ALLEGIANCE_CIVILIAN), m_eCharacterType(SIMP_CHARACTER_TYPE_GENERIC_ACTOR), m_eBoundingBoxType(SIMP_BB_TYPE_FAT_ADULT),
      m_uOnModelAnimHash(0), m_uActorBlueprintHashID(0), m_uUseGuid(ASURA_GUID_UNREGISTERED), m_fStunTimer(0.0f), m_fEyelidTimer(0.0f),
      m_fDelayBeforeBlink(0.0f), m_fFidgetTimer(0.0f), m_uFidgetHash(0), m_uCurrentForcedLeftEyeAttachID(0),
      m_uCurrentForcedRightEyeAttachID(0), m_iCurrentDialogueNameIndex(-1), m_uDialogueAnimHash(0),
      m_fShadowYPosition(-1.0e30f), m_sShadowMaterialID(-1)
{
    Classification = SIMP_ENTITYCLASS_ACTOR;
    s_xList.AddToList(this);
    m_xLastActorLinVelocity.Zero();
}

void Simp_ClientEntity_Actor::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Rendering.BlobShadows.MaxBlobShadowScale", &s_fMaxBlobShadowScale, 0.0f, 100.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Rendering.BlobShadows.MinBlobShadowScale", &s_fMinBlobShadowScale, 0.0f, 100.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Rendering.BlobShadows.MaxBlobShadowDistance", &s_fMaxBlobShadowDistance, 0.0f,
                                 100.0f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Rendering.BlobShadows.MinBlobShadowDistance", &s_fMinBlobShadowDistance, 0.0f,
                                 100.0f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Rendering.BlobShadows.BlobShadowBBSizeFactor", &s_fBlobShadowBBSizeFactor, 0.0f,
                                 100.0f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Rendering.BlobShadows.BlobShadowCameraDistanceThreshold",
                                 &s_fBlobShadowCameraDistanceThreshold, 0.0f, 100.0f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

// Leaves the actor list, deletes the moves and the other camera's animation, and kills both shadow effects.
Simp_ClientEntity_Actor::~Simp_ClientEntity_Actor()
{
    s_xList.RemoveFromList(this);
    delete m_pxMovementSystem;
    delete m_pxAnimForOtherCamera;
    if (m_uShadowPFXID) {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uShadowPFXID);
        if (pxEffect) {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
            m_uShadowPFXID = 0;
        }
    }
    if (m_uSecondaryShadowPFXID) {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uSecondaryShadowPFXID);
        if (pxEffect) {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
            m_uSecondaryShadowPFXID = 0;
        }
    }
}

// Lines of sight that ignore actors pass through.
bool Simp_ClientEntity_Actor::LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput)
{
    if (pxInput->m_uPolyFlagsToIgnore & 0x80)
        return false;
    return Simp_ClientEntity_PhysicalObject::LOSTest(pxInput, pxOutput);
}

// Handles the update message and places the shape. For an actor already in the updateable list, either updates its
// code animation flags (active actor) or deactivates it.
void Simp_ClientEntity_Actor::InitialiseFromUpdateMsg(const Asura_Message *pxMsg)
{
    HandleMessage(pxMsg);
    InitialiseShapePositionAndOrientation();
    if (Asura_Entity_Client::s_xUpdateableList.FindEntity(((Asura_Entity_Client *)this)->GetGuid())) {
        const Simp_Message_Actor_ClientUpdate *pxData = (const Simp_Message_Actor_ClientUpdate *)pxMsg->m_pData;
        if (!pxData->m_bIsActive) {
            Asura_Message *pxDeactivateMsg = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
            if (pxDeactivateMsg) {
                HandleMessage(pxDeactivateMsg);
                Asura_Network::DestroyMessage(pxDeactivateMsg);
            }
        } else if (m_uCodeAnimFlags) {
            UpdateCodeAnimFlagEvents();
        }
    }
}

// Moves the entity and its physics object. A death-volume move that's still running takes the new respawn point.
void Simp_ClientEntity_Actor::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    Asura_Entity_Renderable::TeleportTo(xPosition, xOrientation);
    if (m_pxDynamicObject) {
        m_pxDynamicObject->TeleportTo(xPosition);
        m_pxDynamicObject->SetOrientation(xOrientation);
        m_pxDynamicObject->ZeroMomentum();
    }
    if (m_pxMovementSystem) {
        Simp_Move_DeathVolume *pxMove = (Simp_Move_DeathVolume *)m_pxMovementSystem->m_pxCurrentMove;
        if (pxMove && pxMove->m_uHash == 0x540f6026 && !pxMove->m_bFinished) {    // "Simp_Move_DeathVolume"
            SetDeathVolumeRespawn(pxMove, xPosition, xOrientation.Heading());
        }
    }
}

// True if the actor is a buddy (never when asked for the check form).
bool Simp_ClientEntity_Actor::IsBuddy(bool bCheck) const
{
    if (!bCheck)
        return FindAttractorParent(Simp_ServerActor_NPC::s_xBuddies, Guid) != 0;
    return false;
}

// True if the current move is the heavy flinch or a dazed knockdown.
bool Simp_ClientEntity_Actor::IsInHeavyFlinchOrDazedMove() const
{
    if (m_pxMovementSystem) {
        Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
        if (pxMove) {
            unsigned int uHash = pxMove->m_uHash;
            if (uHash == 0xdf352b2f || uHash == 0xc58789f9 || uHash == 0xeaf926ae)    // "Simp_Move_HeavyFlinch", "Simp_Move_KnockdownLand", "Simp_Move_KnockdownDazed"
                return true;
        }
    }
    return false;
}

void Simp_ClientEntity_Actor::Update()
{
    Asura_Entity::Update();
    if (m_pxMovementSystem)
        m_pxMovementSystem->Update();
    UpdateGamesceneAnimSequence();
    UpdateAnimFlagEvents();
    UpdateCodeAnimFlagEvents();
    UpdatePosing();
    if (m_bHasEyelids)
        UpdateEyelids();
    if (m_uDialogueAnimHash)
        UpdateDialogue();
}

// Halo effect above the actor's head (bone 9 if the skin has one).
void Simp_ClientEntity_Actor::PlayHaloPFX() const
{
    Asura_Vector_3 xPos = *GetCurrentPosition();
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation) {
        Asura_Hierarchy_Skin *pxSkin = pxAnimation->Skin;
        if (pxSkin && pxSkin->NumberOfBones >= 10)
            pxAnimation->GetBoneLocation(9, &xPos, 0, true);
    }
    Asura_PFX_Entity_Effect::Create(xPos, Asura_Vector_3(0.0f, 0.0f, 1.0f), 0xc3bf40f1, 0, 15);    // "Gen_Halo_E"
}

// Once neither the actor's nor its partner's dialogue is playing, the talking animation tweens out.
void Simp_ClientEntity_Actor::UpdateDialogue()
{
    unsigned int uSecondaryGuid = GetSecondaryDialogueGuid();
    unsigned int uGuid = m_bIsAnnouncer ? 1 : Guid;
    if (!Simp_Dialogue_Manager::IsDialogueEventStillPlaying(uGuid) &&
        (uSecondaryGuid == ASURA_GUID_UNREGISTERED || !Simp_Dialogue_Manager::IsDialogueEventStillPlaying(uSecondaryGuid))) {
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        Asura_AnimationController_Animation *pxAnim = pxAnimation->GetControllerAnimationFromHash(m_uDialogueAnimHash);
        if (pxAnim) {
            pxAnim->ReplaceBlendToPreviousController(new Asura_AnimationBlend_TweenOut(0.1f));
            pxAnim->HandleMessage(2, 0);
        }
        m_uDialogueAnimHash = 0;
    }
}

// An active buddy talks with the first inactive player.
unsigned int Simp_ClientEntity_Actor::GetSecondaryDialogueGuid()
{
    if (IsBuddy(false)) {
        Simp_ServerEntity_Actor *pxServer = Simp_ServerEntity_Actor::FindEntity(Guid);
        if (pxServer->m_bIsActive) {
            for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList);
                 !xIt.Done(); xIt.Next()) {
                const Simp_ClientEntity_Player *pxPlayer = xIt.GetCurrent();
                if (!pxPlayer->IsActive())
                    return pxPlayer->GetGuid();
            }
        }
    }
    return 999;
}

// A buddy talks along with the inactive player of its character.
void Simp_ClientEntity_Actor::SyncToPlayer()
{
    if (!IsBuddy(false))
        return;
    const Simp_ClientEntity_Player *pxPlayer = 0;
    for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ClientEntity_Player *pxCurrent = xIt.GetCurrent();
        if (!pxCurrent->IsActive()) {
            pxPlayer = pxCurrent;
            break;
        }
    }
    if (pxPlayer && pxPlayer->m_uDialogueAnimHash) {
        Asura_AnimationController_Animation *pxAnim =
            PlayAnim(65, 0x10008, 0.2f, false, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        if (pxAnim)
            m_uDialogueAnimHash = pxAnim->m_uControllerHash;
    }
}

// Works out whether the actor is the announcer the first time a dialogue name is set.
void Simp_ClientEntity_Actor::SetCurrentDialogueNameIndex(int iIndex)
{
    m_iCurrentDialogueNameIndex = iIndex;
    if (!m_bAnnouncerStateInitialised) {
        m_bAnnouncerStateInitialised = true;
        m_bIsAnnouncer = Simp_Dialogue_Manager::IsAnnouncer(Simp_Dialogue_Manager::GetDialogueEACharacterName(iIndex));
    }
}

// Blob shadow. Drawn when the actor is alive, visible, near a camera and in its view, on the ground found below. Size
// from height above ground and shadow scale (or the skin's bounding box). Mob members also get the mob marker (a
// different one while in a mob).
void Simp_ClientEntity_Actor::UpdateShadowPFX()
{
    Asura_PFX_Entity_Effect *pxEffect;
    Asura_Vector_3 xShadowPosition;
    Asura_Matrix_3x3 xShadowOrientation;
    float fShadowSize = 1.0f;
    bool bNeedsShadow = true;
    Asura_Vector_3 xPosition = *GetCurrentPosition();
    unsigned int uOriginalCamera = Asura_Camera::s_uCameraIndex;
    float fNearestCameraDist = 1.0e30f;
    xPosition.y -= 0.1f;
    unsigned int uNumCameras = Asura_Camera::s_iNumberOfCameras;
    for (unsigned int uCamera = 0; uCamera < uNumCameras; ++uCamera) {
        if (Asura_Camera::IsCameraActive(uCamera)) {
            Asura_Camera::SetCameraIndex(uCamera);
            Asura_Vector_3 xCameraOffset = Asura_Camera::GetPosition() - xPosition;
            float fCameraDistanceSquared = xCameraOffset.MagnitudeSquared();
            fNearestCameraDist = Asura_Maths::Min(fNearestCameraDist, fCameraDistanceSquared);
        }
    }
    Asura_Camera::SetCameraIndex(uOriginalCamera);
    if (IsDead() || IsInvisible() ||
        fNearestCameraDist > s_fBlobShadowCameraDistanceThreshold * s_fBlobShadowCameraDistanceThreshold ||
        !Asura_Camera::IsSphereInFrustum(xPosition, 1.0f)) {
        bNeedsShadow = false;
        m_fShadowYPosition = -1.0e30f;
    } else {
        float fShadowScale;
        Asura_LOS_OutputData *xLOSResult;
        Asura_LOS_InputData xLOSData;
        Asura_Vector_3 xLightDirection(0.0f, 1.0f, 0.0f);
        xLOSData.Initialise(xPosition, xLightDirection, Guid, 50.0f, false);
        xLOSResult = Simp_LOS::TestAgainstEverythingExceptActors(&xLOSData);
        xShadowPosition = xPosition + xLightDirection * xLOSResult->m_fDistanceToIntersection + xLOSResult->m_xNormal * 0.02f;
        m_fShadowYPosition = xShadowPosition.y;
        m_sShadowMaterialID = xLOSResult->m_sMaterialID;
        Asura_Maths::OrientationFromDirection(xShadowOrientation, xLOSResult->m_xNormal);
        float fScale = xLOSResult->m_fDistanceToIntersection - s_fMinBlobShadowDistance;
        if (fScale > s_fMaxBlobShadowDistance)
            fScale = s_fMaxBlobShadowDistance;
        else if (fScale < 0.0f)
            fScale = 0.0f;
        fShadowSize = s_fMaxBlobShadowScale +
                      fScale / s_fMaxBlobShadowDistance * (s_fMinBlobShadowScale - s_fMaxBlobShadowScale);
        float fSize = GetShadowPFXScale();
        if (fSize < 0.0f) {
            fSize = 1.0f;
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation && pxAnimation->Skin) {
                fSize = s_fBlobShadowBBSizeFactor * pxAnimation->Skin->GetCollisionBB().CalculateRadius();
            }
        }
        fShadowSize *= fSize;
    }
    if (bNeedsShadow) {
        if (!m_uShadowPFXID) {
            m_uShadowPFXID = Asura_PFX_Entity_Effect::Create(xShadowPosition, xShadowOrientation, 0xd2eabd06, 0, 15);    // "shadow_E"
            Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uShadowPFXID);
            if (pxEffect)
                pxEffect->SetSizeScale(fShadowSize);
        } else {
            pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uShadowPFXID);
            if (pxEffect) {
                pxEffect->SetPosition(xShadowPosition, false);
                pxEffect->SetOrientation(xShadowOrientation, 0);
                pxEffect->SetSizeScale(fShadowSize);
            }
        }
    } else if (m_uShadowPFXID) {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uShadowPFXID);
        if (pxEffect) {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
            m_uShadowPFXID = 0;
        }
    }
    if (m_bIsMobable && bNeedsShadow) {
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(xShadowOrientation);
        xEuler.x -= 1.5707964f;
        Asura_Matrix_3x3 xMarkerOrientation;
        xEuler.ToMatrix(xMarkerOrientation);
        xShadowPosition.y -= 0.1f;
        unsigned int uTemplate = 0xca032248;    // "Mob_member_indicator_Free_E"
        if (m_bIsInMob)
            uTemplate = 0x900b93af;    // "Mob_member_indicator_E"
        if (uTemplate != m_uSecondaryShadowTemplateHash && m_uSecondaryShadowPFXID) {
            Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uSecondaryShadowPFXID);
            if (pxEffect) {
                pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
                m_uSecondaryShadowPFXID = 0;
            }
            m_uSecondaryShadowTemplateHash = 0;
        }
        if (!m_uSecondaryShadowPFXID) {
            m_uSecondaryShadowPFXID =
                Asura_PFX_Entity_Effect::Create(xShadowPosition, xMarkerOrientation, uTemplate, 0, 143);
            m_uSecondaryShadowTemplateHash = uTemplate;
        } else {
            Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uSecondaryShadowPFXID);
            if (pxEffect) {
                pxEffect->SetPosition(xShadowPosition, false);
                pxEffect->SetOrientation(xMarkerOrientation, 0);
            }
        }
    } else if (m_uSecondaryShadowPFXID) {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uSecondaryShadowPFXID);
        if (pxEffect) {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
            m_uSecondaryShadowPFXID = 0;
        }
        m_uSecondaryShadowTemplateHash = 0;
    }
}

// Material under the actor: the ground its shadow found, else the animation's ground material.
static inline short GetGroundMaterial(const Simp_ClientEntity_Actor *pxActor)
{
    if (pxActor->m_fShadowYPosition == -1.0e30f) {
        Asura_Animation *pxAnimation = pxActor->m_xShapeInstance.m_pxAnimation;
        return pxAnimation ? pxAnimation->GetGroundMaterialID() : -1;
    }
    return pxActor->m_sShadowMaterialID;
}

// Last frame's animation flags: footsteps (none while nearly dead), body falls, hand grabs near the camera, the noise
// message, camera shake, and the forced eye attachments.
void Simp_ClientEntity_Actor::UpdateAnimFlagEvents()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (!pxAnimation)
        return;
    int uFlags = pxAnimation->GetFlagsForAllAnimsLastFrame();
    if (m_fHealth < 0.01f) {
        uFlags &= ~0x380;
        uFlags |= 0x400;
    }
    if ((uFlags & 1) || (uFlags & 2)) {
        SIMP_MATERIAL_TYPE eFloorMaterial = Simp_Material_System::GetMaterialTypeFromMaterialID(GetGroundMaterial(this));
        if (uFlags & 1)
            Simp_Material_Sound_System::PlayEvent(eFloorMaterial, SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP,
                                                  GetCurrentPosition(), Guid, 1.0f);
        else if (uFlags & 2)
            Simp_Material_Sound_System::PlayEvent(eFloorMaterial, SIMP_MATERIAL_SOUND_LIGHT_FOOTSTEP,
                                                  GetCurrentPosition(), Guid, 1.0f);
        const Asura_Sound_Event *pxSoundEvent =
            Simp_Material_Sound_System::GetMaterialSoundEvent(eFloorMaterial, SIMP_MATERIAL_SOUND_HEAVY_FOOTSTEP);
        if (pxSoundEvent) {
            Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_REGISTER_SOUND, sizeof(Simp_Msg_RegisterSound), 0, 0);
            if (pxMsg) {
                Simp_Msg_RegisterSound *pxData = (Simp_Msg_RegisterSound *)pxMsg->m_pData;
                if (pxData) {
                    pxData->m_fRange = pxSoundEvent->m_fOuterRadius;
                    pxData->m_uSoundType = 0;
                    pxData->m_uClassification = Classification;
                    pxData->m_uSourceGuid = Guid;
                    pxData->m_xPosition = *GetCurrentPosition();
                }
                pxMsg->To = Guid;
                pxMsg->From = Guid;
                Asura_Network::Send(pxMsg, true, true);
            }
        }
    }
    if (uFlags & 4) {
        SIMP_MATERIAL_TYPE eFloorMaterial = Simp_Material_System::GetMaterialTypeFromMaterialID(GetGroundMaterial(this));
        Simp_Material_Sound_System::PlayEvent(eFloorMaterial, SIMP_MATERIAL_SOUND_BODYFALL, GetCurrentPosition(), 999,
                                              1.0f);
    }
    if (uFlags & 0x10) {
        Asura_Vector_3 xOffset = Asura_Camera::GetPosition() - *GetCurrentPosition();
        if (xOffset.MagnitudeSquared() <= 100.0f)
            Simp_Material_Sound_System::PlayEvent(SIMP_MATERIAL_TYPE_DEFAULT, SIMP_MATERIAL_SOUND_HAND_GRAB,
                                                  GetCurrentPosition(), 999, 1.0f);
    }
    if (uFlags & 0x20) {
        Asura_Message *pxAnimMessage = Asura_Network::CreateMessage(SIMP_MSGID_ANIM_EVENT, sizeof(unsigned int), 0, 0);
        if (pxAnimMessage) {
            unsigned int *puData = (unsigned int *)pxAnimMessage->m_pData;
            if (puData)
                *puData = 32;
            pxAnimMessage->To = Guid;
            pxAnimMessage->From = Guid;
            Asura_Network::Send(pxAnimMessage, true, true);
        }
    }
    if (uFlags & 0x40)
        Simp_ClientEntity_Player::StartShakeForAllPlayers(0.075f, 15.0f, 0.5f,
                                                          Guid, 30.0f);
    m_bHasEyelids = Simp_OnModelAnimation_System::UpdateForcedEyeAttachments(
        m_xShapeInstance.m_pxAnimation, m_uCurrentForcedLeftEyeAttachID, m_uCurrentForcedRightEyeAttachID,
        m_bHasEyelids, m_bEyesClosed, uFlags, m_uActorBlueprintHashID);
}

// Code animation flags for an actor with no move and no gamescene sequence: the idle animation (sometimes a random
// fidget from the table, after the shortest fidget time), or the ready poses for the other flags.
void Simp_ClientEntity_Actor::UpdateCodeAnimFlagEvents()
{
    unsigned int uFlags = m_uCodeAnimFlags;
    if (m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID != (unsigned int)-1 || !m_pxMovementSystem ||
        m_pxMovementSystem->m_pxCurrentMove)
        return;
    if (uFlags & 0x200) {
        ResetIdleFidgetVars();
        PlayAnim(74, 0x400000, 0.2f, false, 1, false, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (uFlags & 0x400) {
        ResetIdleFidgetVars();
        PlayAnim(73, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (uFlags & 4) {
        ResetIdleFidgetVars();
        PlayAnim(12, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (uFlags & 8) {
        ResetIdleFidgetVars();
        PlayAnim(11, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if ((uFlags & 1) || (uFlags & 0x2000)) {
        ResetIdleFidgetVars();
        PlayAnim(29, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (uFlags & 0x800) {
        ResetIdleFidgetVars();
        PlayAnim(75, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if (uFlags & 0x1000) {
        ResetIdleFidgetVars();
        PlayAnim(131, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
    } else if ((uFlags & 2) || !uFlags) {
        m_fFidgetTimer += IsBuddy(true) ? Asura_Timers::GetGameTimeSlice() : 0.0f;
        unsigned int uAnim = 0;
        if (m_fFidgetTimer > s_fMinFidgetTime && Asura_Random::GetFloat(0.0f, 1.0f) > s_fMinFidgetTime / m_fFidgetTimer) {
            m_fFidgetTimer = 0.0f;
            int iTries = 0;
            do {
                ++iTries;
                uAnim = Asura_Random::GetInt(1, 10);
                m_uFidgetHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnim, 0);
            } while (iTries < 20 && (!m_uFidgetHash || m_uFidgetHash == 3507));
        }
        if (!uAnim) {
            if (HasFidgetAnim(this)) {
                bool bFinished = false;
                Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
                if (pxAnimation) {
                    Asura_AnimationController_Animation *pxAnim = pxAnimation->GetControllerAnimationFromHash(m_uFidgetHash);
                    if (pxAnim && pxAnim->IsFinished())
                        bFinished = true;
                } else {
                    bFinished = true;
                }
                if (bFinished) {
                    m_uFidgetHash = 0;
                    PlayAnim(uAnim, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                }
            } else {
                PlayAnim(uAnim, 0x410000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            }
        } else {
            PlayAnim(uAnim, 0x400000, 0.2f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        }
    }
}

// - 0x805a: actor revives. Back in the updateable list, no longer flinching, idle animation, no gamescene
//   sequence.
// - 3 / 4: activation adds the actor to the updateable list (and the target list if targetable) and syncs a buddy.
//   Deactivation removes it and unlinks its effects (not for a player character).
// - 91: client update (a change of allegiance changes whether it's targetable).
// - 61: a gamescene animation sequence (held pending while a tweening entry of the current one plays).
// - 8: an animation by its hash.
// - 0x8023: a dialogue event, with the talking animation. Skipped in player combat when flagged; only for the
//   taunted player when flagged.
bool Simp_ClientEntity_Actor::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_RESPAWN: {
        if (!Asura_Entity_Client::s_xUpdateableList.FindEntity(((Asura_Entity_Client *)this)->GetGuid()))
            ((Asura_Entity_Client *)this)->AddToUpdateableList();
        m_bIsFlinching = false;
        PlayAnim(0, 0x410008, 0.0f, false, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
        Axon_Gamescene_AnimSequenceData xData;
        xData.m_uAnimTemplateSequenceID = (unsigned int)-1;
        HandleGamesceneAnimSequenceData(xData);
        return true;
    }
    case ASURA_MSG_ACTIVATE:
        if (!Asura_Entity_Client::s_xUpdateableList.FindEntity(((Asura_Entity_Client *)this)->GetGuid()))
            ((Asura_Entity_Client *)this)->AddToUpdateableList();
        if (m_bIsTargetable) {
            if (!FindTargetableEntity(Guid))
                s_xTargetList.AddToList(this);
        }
        if (IsBuddy(false))
            SyncToPlayer();
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (Asura_Entity_Client::s_xUpdateableList.FindEntity(((Asura_Entity_Client *)this)->GetGuid()))
            ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
        s_xTargetList.RemoveFromList(this);
        if (!IsPlayerCharacter((SIMP_CHARACTER_TYPE)m_eCharacterType))
            UnlinkAllPFX(m_xShapeInstance.m_pxAnimation);
        return true;
    case ASURA_MSG_CLIENTUPDATE: {
        const Simp_Message_Actor_ClientUpdate *pxData = (const Simp_Message_Actor_ClientUpdate *)pxMessage->m_pData;
        SIMP_ALLEGIANCE eOldAllegiance = m_eAllegiance;
        pxData->Extract_Actor(this, pxMessage->GetSentTime());
        ProcessClientUpdate(pxData, pxMessage->GetSentTime(), true);
        if (eOldAllegiance != m_eAllegiance)
            SetTargetable(m_eAllegiance == 3 || m_eAllegiance == 4);
        return true;
    }
    case ASURA_MSG_AXON_GAMESCENE_ANIM_SEQUENCE: {
        const Axon_Gamescene_AnimSequenceData *pxData = (const Axon_Gamescene_AnimSequenceData *)pxMessage->m_pData;
        if (pxData) {
            if (IsSequenceStarted(m_xCurrentAnimSequenceData)) {
                unsigned int uIndex = Axon_Gamescene_AnimTemplate_System::GetIndexFromUniqueID(
                    m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID);
                Axon_Gamescene_AnimTemplate *pxTemplate = Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(uIndex);
                Axon_Gamescene_AnimTemplate_Entry *pxEntry = pxTemplate ? pxTemplate->GetCurrentEntry(0.0f) : 0;
                if (pxData->m_uAnimTemplateSequenceID == (unsigned int)-1 && pxEntry && pxEntry->m_bTween) {
                    m_xPendingAnimSequenceData = *pxData;
                    return true;
                }
            }
            HandleGamesceneAnimSequenceData(*pxData);
            UpdateGamesceneAnimSequence();
            RenderGamesceneAnimSequence();
        }
        return true;
    }
    case ASURA_MSG_CHANGE_ANIMATION: {
        const Asura_Message_PhysicalObject_ChangeAnimation *pxData =
            (const Asura_Message_PhysicalObject_ChangeAnimation *)pxMessage->m_pData;
        unsigned int uFlags = 0;
        if (pxData->m_iFlags & 0x407) {
            if (pxData->m_iFlags & 1)
                uFlags |= 0x10000;
            if (pxData->m_iFlags & 4)
                uFlags |= 0x20000;
            if (pxData->m_iFlags & 0x400)
                uFlags |= 0x40000;
        }
        PlayAnim(pxData->m_uAnimID, uFlags, pxData->m_fTweenDuration, true, 16, false, true, -1.0f, true, -1.0f, -1.0f,
                 -1.0f, false);
        return true;
    }
    case SIMP_MSGID_PLAY_DIALOGUE_EVENT: {
        const Simp_MsgData_PlayDialogueEvent *pxData = (const Simp_MsgData_PlayDialogueEvent *)pxMessage->m_pData;
        if ((pxData->m_uFlags & 1) == 1 && Axon_Project_System::IsEngagedInPlayerCombat())
            return true;
        if ((pxData->m_uFlags & 2) == 2 &&
            Guid != Simp_Dialogue_Manager::s_uTauntedPlayerGuid)
            return true;
        unsigned int uDialogueEventHash = pxData->m_uDialogueEventHash;
        bool bPlayed;
        if (pxData->m_bInterrupt)
            bPlayed = Simp_Dialogue_Manager::PlayDialogueEvent(uDialogueEventHash,
                                                               Guid, true,
                                                               m_bIsAnnouncer);
        else
            bPlayed = Simp_Dialogue_Manager::PlayDialogueEvent(uDialogueEventHash,
                                                               Guid, false,
                                                               m_bIsAnnouncer);
        if (bPlayed) {
            Asura_AnimationController_Animation *pxAnim =
                PlayAnim(65, 0x10008, 0.2f, false, 16, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
            if (pxAnim)
                m_uDialogueAnimHash = pxAnim->m_uControllerHash;
        }
        return true;
    }
    default:
        if (m_pxMovementSystem && m_pxMovementSystem->HandleMessage(pxMessage))
            return true;
        return Simp_ClientEntity_PhysicalObject::HandleMessage(pxMessage);
    }
}

// Unlinks the effect attachments of an animation, and of its linked animations too.
void Simp_ClientEntity_Actor::UnlinkAllPFX(Asura_Animation *pxAnimation)
{
    if (!pxAnimation)
        return;
    Asura_AnimationAttachment *pxAttachment = pxAnimation->GetFirstAttachment();
    while (pxAttachment) {
        if (!pxAttachment->GetAttachedAnimation()) {
            Asura_AnimationAttachment *pxUnlink = pxAttachment;
            pxAttachment = pxAttachment->GetNextAttachment();
            pxUnlink->UnlinkAttachment(true);
        } else {
            if (pxAttachment->GetAttachedAnimation() && pxAttachment->GetAttachedAnimation() != pxAnimation)
                UnlinkAllPFX(pxAttachment->GetAttachedAnimation());
            pxAttachment = pxAttachment->GetNextAttachment();
        }
    }
}

// A move that sets the position gives it (unless it moves by velocity). Otherwise the entity's.
Asura_Vector_3 *Simp_ClientEntity_Actor::GetCurrentPosition() const
{
    if (m_pxMovementSystem && m_pxMovementSystem->IsMoveInProgress() && !m_pxMovementSystem->m_pxCurrentMove->m_bUseVelocity)
        return &m_pxMovementSystem->m_xMovePosition;
    return Asura_Entity_Renderable::GetCurrentPosition();
}

// A move gives the orientation unless it uses the owner's.
Asura_Matrix_3x3 *Simp_ClientEntity_Actor::GetCurrentOrientation() const
{
    Simp_Movement_System *pxSystem = m_pxMovementSystem;
    if (pxSystem && pxSystem->IsMoveInProgress() && pxSystem->m_pxCurrentMove &&
        !pxSystem->m_pxCurrentMove->m_bUseOwnerOri)
        return &pxSystem->m_xMoveOrientation;
    return Asura_Entity_Renderable::GetCurrentOrientation();
}

void Simp_ClientEntity_Actor::GetCurrentVelocity(Asura_Vector_3 &xVelocity) const
{
    if (m_pxDynamicObject) {
        Asura_Vector_3 xTempAngular;
        m_pxDynamicObject->GetVelocities(xVelocity, xTempAngular);
        return;
    }
    xVelocity = m_xCurrentVelocity;
}

// Bart, Homer, Lisa, Marge and the two player-only types.
bool Simp_ClientEntity_Actor::IsPlayerCharacter(SIMP_CHARACTER_TYPE eType)
{
    return eType == 1 || eType == 2 || eType == 3 || eType == 4 || eType == 6;
}

// New skin for an actor with no animation yet: the animation is made, the moves and animations restart, and the
// movement group is created.
void Simp_ClientEntity_Actor::SetSkin(const unsigned int uSkin)
{
    if (!uSkin)
        return;
    Asura_Shape_Instance *pxShapeInstance = GetShapeInstance();
    if (pxShapeInstance->m_pxAnimation)
        return;
    pxShapeInstance->SetAnimationPointer(AllocateAnim(uSkin));
    RemoveAllAnimations();
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        pxAnimation->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 256, 0, 0);
    InitOnModelAnim();
}

// Animation table. Four tables (the family's) also give the on-model head animation (animation 127).
void Simp_ClientEntity_Actor::SetAnimTable(unsigned int uAnimTableHash)
{
    if (uAnimTableHash)
        m_pxAnimTable = Asura_AnimTable_System::s_xHandler.m_xLoadedTables.GetDataByHash(uAnimTableHash, true);
    if (uAnimTableHash == 0x2e06c1 || uAnimTableHash == 0x5eda773 || uAnimTableHash == 0x62dd2bc ||
        uAnimTableHash == 0x32b08b) {
        if (!m_pxAnimTable)
            return;
        m_uOnModelAnimHash = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, 127, 0);
        if (m_uOnModelAnimHash == 3507)
            m_uOnModelAnimHash = 0;
    } else {
        m_uOnModelAnimHash = 0;
    }
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        pxAnimation->ParentEntityGuid = Guid;
    InitOnModelAnim();
}

// Blueprint: animation table, accessory and second accessory (linked at their markers with their alpha), the flag,
// the eyelids, the texture animation.
void Simp_ClientEntity_Actor::InitialiseFromBlueprint(unsigned int uBlueprintHashID)
{
    m_uActorBlueprintHashID = uBlueprintHashID;
    Asura_Blueprint *pxBlueprint = 0;
    if (!Asura_Blueprint_System::GetBlueprint(0x3471fb4b, uBlueprintHashID, pxBlueprint))    // "Actor Blueprints"
        return;
    Asura_Value xValue;
    if (pxBlueprint->GetParameterValue(0xa3c980ff, xValue))    // "Anim Table"
        SetAnimTable(xValue.GetHashIDValue());
    if (pxBlueprint->GetParameterValue(0x4afa21cb, xValue)) {    // "Accessory Skin"
        unsigned int uSkinAccessoryHashID = xValue.GetHashIDValue();
        if (uSkinAccessoryHashID) {
            float fAlpha = 1.0f;
            if (pxBlueprint->GetParameterValue(0x83d322c9, xValue))    // "Accessory Skin Alpha"
                fAlpha = xValue.GetFloatValue();
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation && pxAnimation->Skin) {
                Asura_Animation *pxAccessory = new Asura_Animation(uSkinAccessoryHashID);
                if (pxAccessory) {
                    if (!pxAnimation->LinkAnimation(pxAccessory, 0x81ef4f12, true, 50051))    // "accessory"
                        delete pxAccessory;
                    else
                        pxAccessory->SetAlpha(fAlpha, true);
                }
            }
        }
    }
    if (pxBlueprint->GetParameterValue(0xa8a2dae1, xValue)) {    // "Halo Skin"
        unsigned int uSkinAccessoryHashID = xValue.GetHashIDValue();
        if (uSkinAccessoryHashID) {
            float fAlpha = 1.0f;
            if (pxBlueprint->GetParameterValue(0xf016335f, xValue))    // "Halo Skin Alpha"
                fAlpha = xValue.GetFloatValue();
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation && pxAnimation->Skin) {
                Asura_Animation *pxAccessory = new Asura_Animation(uSkinAccessoryHashID);
                if (pxAccessory) {
                    if (!pxAnimation->LinkAnimation(pxAccessory, 0x30c03c, true, 50052))
                        delete pxAccessory;
                    else
                        pxAccessory->SetAlpha(fAlpha, true);
                }
            }
        }
    }
    if (pxBlueprint->GetParameterValue(0xec607f8c, xValue))    // "Fade After Death"
        m_bFadeAfterDeath = xValue.GetBoolValue();
    unsigned int uSkinLEyelidHashID = 0;
    unsigned int uSkinREyelidHashID = 0;
    if (pxBlueprint->GetParameterValue(0x8b07f20e, xValue))    // "Left Eyelid Skin"
        uSkinLEyelidHashID = xValue.GetHashIDValue();
    if (pxBlueprint->GetParameterValue(0x49699ca3, xValue))    // "Right Eyelid Skin"
        uSkinREyelidHashID = xValue.GetHashIDValue();
    if (uSkinLEyelidHashID && uSkinREyelidHashID)
        m_bHasEyelids = Simp_OnModelAnimation_System::AttachEyelids(m_xShapeInstance.m_pxAnimation, uSkinLEyelidHashID,
                                                                     uSkinREyelidHashID, 50000, 50001);
    if (pxBlueprint->GetParameterValue(0x7825b531, xValue)) {
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        if (pxAnimation)
            pxAnimation->SetAnimTexID(Asura_Texture_Management::GetIndexFromHashID(xValue.GetHashIDValue()));
    }
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        pxAnimation->TimersUpdatedBeforeRender = true;
}

void Simp_ClientEntity_Actor::SetBBType(SIMP_BB_TYPE eType)
{
    m_eBoundingBoxType = eType;
    if (m_pxDynamicObject)
        SetCollisionObject(Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eType));
}

void Simp_ClientEntity_Actor::SetCollisionObject(int iActorBBIndex)
{
    if (m_pxDynamicObject) {
        const Asura_Collision_Object *pxCollObject = Asura_Dynamic_Extents::GetCollisionObject(iActorBBIndex, 0, 999);
        if (pxCollObject)
            m_pxDynamicObject->SetCollisionObject(pxCollObject);
    }
}

// Tells the server whether the actor is dazed.
void Simp_ClientEntity_Actor::SendDazedMessage(const bool bSet, const bool bForce)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_DAZED, sizeof(unsigned int), 0, 0);
    if (pxMessage) {
        Simp_Msg_Dazed *pxData = (Simp_Msg_Dazed *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_bDazed = bSet;
            pxData->m_bEndStun = bForce;
        }
        pxMessage->To = Guid;
        pxMessage->From = Guid;
        Asura_Network::Send(pxMessage, true, true);
    }
}

// Plays an animation from the table (or by its own hash). A primary animation joins the movement group and becomes
// the current one. If the same animation is already playing it's kept, unless forced to restart.
Asura_AnimationController_Animation *Simp_ClientEntity_Actor::PlayAnim(unsigned int uAnimID, unsigned int uFlags,
    float fTweenTime, bool bUsingActualHashID, unsigned int uPriority, bool bForceStart, bool bPrimary,
    float fTweenOutTime, bool bAnimatedTween, float fStartTime, float fEndTime, float fAnimDuration,
    bool bAllowMultipleInstances)
{
    Asura_Animation *pxDefaultAnim = m_xShapeInstance.m_pxAnimation;
    if (!pxDefaultAnim)
        return 0;
    if (!m_pxAnimTable && !bUsingActualHashID)
        return 0;
    unsigned int uAnimHashID;
    if (bUsingActualHashID) {
        uAnimHashID = uAnimID;
        m_bUsingActualHashID = true;
    } else {
        m_bUsingActualHashID = false;
        uAnimHashID = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnimID, 0);
        if (!uAnimHashID)
            return 0;
    }
    if (uAnimHashID == 3507)
        return 0;
    if (!Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHashID))
        return 0;
    if (!bUsingActualHashID)
        AddAnimTableFlags(this, uAnimID, uFlags);
    if (!bAllowMultipleInstances) {
        Asura_AnimationController_Animation *pxAnim = GetCurrentAnimationController();
        if (pxAnim && uAnimHashID == pxAnim->m_uAnimationHash &&
            pxAnim->m_eNewState != Asura_AnimationController_Animation::FINISHED && !pxAnim->IsFinished() &&
            !((uFlags ^ pxAnim->m_uFlags) & 0x60000)) {
            if (bForceStart)
                pxDefaultAnim->DestroyController(m_uCurrentAnimControllerHash);
            else
                return pxAnim;
        }
    }
    if (bPrimary) {
        if (m_bSkipNextPrimaryTween)
            fTweenTime = 0.0f;
        m_bSkipNextPrimaryTween = fTweenOutTime <= -2.0f;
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
            m_uCurrentAnimControllerHash = pxAnim->m_uControllerHash;
        pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING);
    }
    return pxAnim;
}

Asura_AnimationController_Animation *Simp_ClientEntity_Actor::GetCurrentAnimationController()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        return pxAnimation->GetControllerAnimationFromHash(m_uCurrentAnimControllerHash);
    return 0;
}

void Simp_ClientEntity_Actor::InitOnModelAnim()
{
    if (m_bOnModelAnimInitialised)
        return;
    m_bOnModelAnimInitialised = Simp_OnModelAnimation_System::InitOnModelAnim(
        m_xShapeInstance.m_pxAnimation, m_uOnModelAnimHash, m_uCodeAnimFlags, Guid, &m_pxAnimForOtherCamera);
}

void Simp_ClientEntity_Actor::UpdateOnModelAnim()
{
    if (m_uOnModelAnimHash)
        Simp_OnModelAnimation_System::UpdateOnModelAnim(m_xShapeInstance.m_pxAnimation, m_uOnModelAnimHash,
                                                        m_pxAnimForOtherCamera, -1, 0);
}

// Fire sound for Bart's slingshot. A buddy Bart always uses the default; the player's depends on his ammo type.
void Simp_ClientEntity_Actor::UpdateBartFireSlingshotSound(bool bBuddy)
{
    if (m_eCharacterType != 2)
        return;
    if (bBuddy) {
        Simp_ClientActor_BuddyBart *pxBart = (Simp_ClientActor_BuddyBart *)this;
        if (pxBart && pxBart->m_pxSlingshotAnimation &&
            (pxBart->m_pxSlingshotAnimation->GetFlagsForAllAnimsLastFrame() & 0x800)) {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x362ffbba, false);    // "wep_bart_slngsht_fire_011"
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
        return;
    }
    Simp_ClientEntity_Bart *pxBart = (Simp_ClientEntity_Bart *)this;
    if (pxBart && pxBart->m_pxSlingshotAnimation &&
        (pxBart->m_pxSlingshotAnimation->GetFlagsForAllAnimsLastFrame() & 0x800)) {
        SIMP_PROJECTILE eAmmo = pxBart->GetAmmoType();
        if (Simp_ClientEntity_Bart::IsAlternateAmmo(eAmmo)) {
            switch (eAmmo) {
            case SIMP_PROJECTILE_GEODE: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xe54307c0, false);    // "wep_geode_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_PILL: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x37d71255, false);    // "wep_krustypill_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_PINECONE: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x49082445, false);    // "wep_pinecone_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_ARCADEBULLET: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x87f4e687, false);    // "wep_coin_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_ATOM: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xa28273c7, false);    // "wep_atom_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_TUNATIN: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x48f88af6, false);    // "wep_tunacan_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_BASEBALL: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x4858aea8, false);    // "wep_baseball_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_M80: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xd6be7044, false);    // "wep_grenade_fire"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            case SIMP_PROJECTILE_GOLDBRICK: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x54be59be, false);
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            default: {
                const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x362ffbba, false);    // "wep_bart_slngsht_fire_011"
                if (pxEvent)
                    Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
                break;
            }
            }
        } else {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x362ffbba, false);    // "wep_bart_slngsht_fire_011"
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
    }
}

bool Simp_ClientEntity_Actor::PlayingGamesceneAnimSequence() const
{
    return m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID != (unsigned int)-1;
}

// A sequence whose start time has come becomes the current one (for the empty sequence, this ends the sequence
// animation and restores the idle code flags). An earlier one waits as the pending one.
void Simp_ClientEntity_Actor::HandleGamesceneAnimSequenceData(const Axon_Gamescene_AnimSequenceData &xAnimSequenceData)
{
    if (Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence() < xAnimSequenceData.m_fStartTimer) {
        m_xPendingAnimSequenceData = xAnimSequenceData;
    } else {
        if (m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID != xAnimSequenceData.m_uAnimTemplateSequenceID ||
            m_xCurrentAnimSequenceData.m_fStartTimer != xAnimSequenceData.m_fStartTimer) {
            m_xCurrentAnimSequenceData = xAnimSequenceData;
            m_pxCurrentAnimationTemplateEntry = 0;
            m_pxCurrentFidgetAnimationTemplate = 0;
            m_fGamesceneAnimSequenceFidgetTimer = 0.0f;
            m_fGamesceneAnimSequenceFidgetDurationTimer = 0.0f;
            if (m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID == (unsigned int)-1) {
                Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
                if (pxAnimation && HasGamesceneAnimController(this) &&
                    pxAnimation->DestroyController(m_uCurrentGamesceneAnimControllerHash)) {
                    m_uCurrentGamesceneAnimControllerHash = 0;
                    if (m_bIsInMob)
                        m_uCodeAnimFlags = 16;
                    else
                        m_uCodeAnimFlags = 2;
                    UpdateCodeAnimFlagEvents();
                }
            }
        }
    }
}

// Starts the pending sequence when its time comes, and plays the current fidget template's fidgets.
void Simp_ClientEntity_Actor::UpdateGamesceneAnimSequence()
{
    if (IsSequenceStarted(m_xPendingAnimSequenceData) &&
        Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence() >= m_xPendingAnimSequenceData.m_fStartTimer) {
        if (m_xPendingAnimSequenceData.m_uAnimTemplateSequenceID == (unsigned int)-1) {
            if (m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID != (unsigned int)-1) {
                Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
                if (pxAnimation)
                    pxAnimation->DestroyController(m_uCurrentGamesceneAnimControllerHash);
            }
        } else {
            m_xCurrentAnimSequenceData = m_xPendingAnimSequenceData;
            m_pxCurrentAnimationTemplateEntry = 0;
            m_pxCurrentFidgetAnimationTemplate = 0;
            m_fGamesceneAnimSequenceFidgetTimer = 0.0f;
            m_fGamesceneAnimSequenceFidgetDurationTimer = 0.0f;
        }
        m_xPendingAnimSequenceData.m_fStartTimer = -1.0e30f;
    }
    if (m_pxCurrentFidgetAnimationTemplate && m_fGamesceneAnimSequenceFidgetDurationTimer <= 0.0f) {
        m_fGamesceneAnimSequenceFidgetTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fGamesceneAnimSequenceFidgetTimer < 0.0f) {
            Axon_Gamescene_FidgetAnimTemplate_Entry *pxFidget = m_pxCurrentFidgetAnimationTemplate->ChooseFidget();
            if (pxFidget) {
                Asura_AnimationController_Animation *pxFidgetAnim = PlayAnim(
                    pxFidget->m_uAnimHashID, 0x400000, 0.2f, true, 1, true, false, -1.0f, true, -1.0f, -1.0f, -1.0f, false);
                if (pxFidgetAnim)
                    m_fGamesceneAnimSequenceFidgetDurationTimer = pxFidgetAnim->m_fDuration;
            }
            m_fGamesceneAnimSequenceFidgetTimer = Asura_Random::GetFloat(
                m_pxCurrentFidgetAnimationTemplate->m_fMinFidgetDelay, m_pxCurrentFidgetAnimationTemplate->m_fMaxFidgetDelay);
        }
    } else if (m_pxCurrentFidgetAnimationTemplate) {
        m_fGamesceneAnimSequenceFidgetDurationTimer -= Asura_Timers::GetGameTimeSlice();
    }
}

// Updates the animation and draws the actor (for the other camera too, if it has one).
void Simp_ClientEntity_Actor::Render()
{
    UpdateShadowPFX();
    RenderGamesceneAnimSequence();
    if (m_ucInvisibleFlags)
        return;
    unsigned int uRenderFlags = 0;
    if (m_bIgnoreVisibilityChecks)
        uRenderFlags |= 0x20000000;
    if (m_eBoundingBoxType == 10)
        uRenderFlags |= 0x10000;
    Asura_Vector_3 *xCurPos = GetCurrentPosition();
    Asura_Matrix_3x3 *xCurOri = GetCurrentOrientation();
    if (!m_pxAnimForOtherCamera) {
        Asura_Animation *pxAnim = m_xShapeInstance.m_pxAnimation;
        if (pxAnim)
            pxAnim->Update(*xCurPos, *xCurOri, -1.0f, uRenderFlags);
    } else {
        Asura_Animation *pxAnim = m_xShapeInstance.m_pxAnimation;
        if (pxAnim)
            pxAnim->Update(*xCurPos, *xCurOri, -1.0f, uRenderFlags | 0x2000000);
        Asura_Hierarchy_System::s_bJustRenderForCurCam = true;
        UpdateOnModelAnim();
        if (Asura_Camera::GetNumberOfCameras() > 1) {
            Asura_Camera::SetCameraIndex(1);
            if (m_pxAnimForOtherCamera)
                m_pxAnimForOtherCamera->Update(*xCurPos, *xCurOri, 0.0f, uRenderFlags | 0x80000000);
        }
        Asura_Camera::SetCameraIndex(0);
        pxAnim = m_xShapeInstance.m_pxAnimation;
        if (pxAnim)
            pxAnim->Update(*xCurPos, *xCurOri, 0.0f, uRenderFlags);
        Asura_Hierarchy_System::s_bJustRenderForCurCam = false;
    }
}

// Plays the current sequence's entry for the sequence time, with its mirror, reverse and tween flags. A static entry
// with a fidget behaviour starts its fidget template.
void Simp_ClientEntity_Actor::RenderGamesceneAnimSequence()
{
    if (m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID == (unsigned int)-1)
        return;
    unsigned int uIndex =
        Axon_Gamescene_AnimTemplate_System::GetIndexFromUniqueID(m_xCurrentAnimSequenceData.m_uAnimTemplateSequenceID);
    float fTime = Axon_Gamescene_AnimTemplate_System::GetTimeForAnimSequence() - m_xCurrentAnimSequenceData.m_fStartTimer;
    Axon_Gamescene_AnimTemplate *pxTemplate = Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(uIndex);
    Axon_Gamescene_AnimTemplate_Entry *pxEntry = pxTemplate ? pxTemplate->GetCurrentEntry(fTime) : 0;
    if (!pxEntry) {
        m_xCurrentAnimSequenceData.m_fStartTimer = -1.0e30f;
        return;
    }
    if (pxEntry == m_pxCurrentAnimationTemplateEntry)
        return;
    unsigned int uAnimFlags = 0x400000;
    if (pxEntry->m_bLoop)
        uAnimFlags |= 0x10000;
    if (pxEntry->m_bBackwards)
        uAnimFlags |= 0x20000;
    if (pxEntry->m_bMirror)
        uAnimFlags |= 0x40000;
    float fTween = pxEntry->m_bTween ? 0.2f : 0.0f;
    if (PlayAnim(pxEntry->m_uAnimHashID, uAnimFlags, fTween, true, 1, false, true, fTween, true, -1.0f, -1.0f, -1.0f,
                 false)) {
        m_uCurrentGamesceneAnimControllerHash = m_uCurrentAnimControllerHash;
        m_pxCurrentAnimationTemplateEntry = pxEntry;
        m_pxCurrentFidgetAnimationTemplate = 0;
        if (pxTemplate->m_uTemplateType == 0) {
            unsigned int uFidgetBehaviour = ((Axon_Gamescene_StaticAnimTemplate_Entry *)pxEntry)->GetFidgetBehaviourID();
            if (uFidgetBehaviour != (unsigned int)-1) {
                unsigned int uFidgetIndex = Axon_Gamescene_AnimTemplate_System::GetIndexFromUniqueID(uFidgetBehaviour);
                m_pxCurrentFidgetAnimationTemplate =
                    (Axon_Gamescene_FidgetAnimTemplate *)Axon_Gamescene_AnimTemplate_System::GetAnimTemplate(uFidgetIndex);
                m_fGamesceneAnimSequenceFidgetTimer = Asura_Random::GetFloat(
                    m_pxCurrentFidgetAnimationTemplate->m_fMinFidgetDelay,
                    m_pxCurrentFidgetAnimationTemplate->m_fMaxFidgetDelay);
            }
        }
    } else {
        m_uCurrentGamesceneAnimControllerHash = 0;
        m_pxCurrentAnimationTemplateEntry = 0;
    }
}

Asura_Animation *Simp_ClientEntity_Actor::AllocateAnim(unsigned int uSkinHashID) const
{
    return new Simp_Animation_Posable(uSkinHashID);
}

// Turns the posable animation's aim and head toward their targets. Each angle is wrapped, kept within its limits and
// moved at most a fixed rate per second (faster when posing is prevented, back to rest).
void Simp_ClientEntity_Actor::UpdatePosing()
{
    if (!m_xShapeInstance.m_pxAnimation)
        return;
    Simp_Animation_Posable *pxPosableAnim = (Simp_Animation_Posable *)m_xShapeInstance.m_pxAnimation;
    if (!pxPosableAnim)
        return;
    bool bHasHead = false;
    bool bFastReturn = false;
    Asura_Euler_3 xAimEuler;
    xAimEuler.Zero();
    Asura_Euler_3 xHeadEuler;
    xHeadEuler.Zero();
    if (PreventPosing()) {
        bFastReturn = true;
    } else {
        GetAimEuler(xAimEuler);
        bHasHead = GetHeadEuler(xHeadEuler);
    }
    Asura_Euler_3 xNewAimEuler = pxPosableAnim->GetHipOrient();
    Asura_Euler_3 xNewHeadEuler = pxPosableAnim->GetHeadOrient();
    const Asura_Euler_3 &xAimHigh = GetPosingAimLimitsHigh();
    const Asura_Euler_3 &xAimLow = GetPosingAimLimitsLow();
    Asura_Euler_3 xAimTarget = xAimEuler;
    float fRate = (bFastReturn ? 15.0f : 5.0f) * Asura_Timers::GetGameTimeSlice();
    for (unsigned int u = 0; u < 3; ++u) {
        float fAngle = Asura_Maths::RadiansToZeroCentredRange(xAimEuler.Element[u]);
        float fMax = xAimHigh.Element[u];
        float fMin = xAimLow.Element[u];
        xAimEuler.Element[u] = Asura_Maths::ClampToRange(fAngle, fMin, fMax);
        xNewAimEuler.Element[u] += Asura_Maths::ClampToRange(xAimEuler.Element[u] - xNewAimEuler.Element[u], -fRate, fRate);
    }
    if (bHasHead) {
        xHeadEuler.x -= xNewAimEuler.x;
        xHeadEuler.y -= xNewAimEuler.y;
        xHeadEuler.z -= xNewAimEuler.z;
    } else {
        xHeadEuler = xAimTarget - xNewAimEuler;
    }
    const Asura_Euler_3 &xHeadHigh = GetPosingHeadLimitsHigh();
    const Asura_Euler_3 &xHeadLow = GetPosingHeadLimitsLow();
    for (unsigned int u = 0; u < 3; ++u) {
        float fAngle = Asura_Maths::RadiansToZeroCentredRange(xHeadEuler.Element[u]);
        float fMax = xHeadHigh.Element[u];
        float fMin = xHeadLow.Element[u];
        xHeadEuler.Element[u] = Asura_Maths::ClampToRange(fAngle, fMin, fMax);
        xNewHeadEuler.Element[u] +=
            Asura_Maths::ClampToRange(xHeadEuler.Element[u] - xNewHeadEuler.Element[u], -fRate, fRate);
    }
    pxPosableAnim->SetHipOrient(xNewAimEuler);
    pxPosableAnim->SetHeadOrientation(xNewHeadEuler);
}

// No posing during a move that plays its own primary animation.
bool Simp_ClientEntity_Actor::PreventPosing() const
{
    Simp_Move *pxMove = m_pxMovementSystem->m_pxCurrentMove;
    if (pxMove && IsPrimaryAnimMove(pxMove))
        return true;
    return false;
}

const Asura_Euler_3 &Simp_ClientEntity_Actor::GetPosingAimLimitsHigh() const { return xSIMP_ACTOR_POSE_AIM_LIMTS_HIGH; }
const Asura_Euler_3 &Simp_ClientEntity_Actor::GetPosingAimLimitsLow() const { return xSIMP_ACTOR_POSE_AIM_LIMTS_LOW; }
const Asura_Euler_3 &Simp_ClientEntity_Actor::GetPosingHeadLimitsHigh() const { return xSIMP_ACTOR_POSE_HEAD_LIMTS_HIGH; }
const Asura_Euler_3 &Simp_ClientEntity_Actor::GetPosingHeadLimitsLow() const { return xSIMP_ACTOR_POSE_HEAD_LIMTS_LOW; }

// Blinking: eyes close after the delay, open 0.1s later, new delay of 2-5s. None while an eye attachment is forced.
void Simp_ClientEntity_Actor::UpdateEyelids()
{
    if (m_uCurrentForcedLeftEyeAttachID) {
        m_fEyelidTimer = 0.0f;
        return;
    }
    m_fEyelidTimer += Asura_Timers::GetGameTimeSlice();
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (m_bEyesClosed) {
        if (m_fEyelidTimer > 0.1f) {
            Simp_OnModelAnimation_System::OpenEyes(pxAnimation);
            m_fEyelidTimer = 0.0f;
            m_fDelayBeforeBlink = Asura_Random::GetFloat(2.0f, 5.0f);
            m_bEyesClosed = false;
        }
    } else if (m_fEyelidTimer > m_fDelayBeforeBlink) {
        Simp_OnModelAnimation_System::CloseEyes(pxAnimation);
        m_fEyelidTimer = 0.0f;
        m_bEyesClosed = true;
    }
}

bool Simp_ClientEntity_Actor::GetAimEuler(Asura_Euler_3 &xEuler) const { return false; }
bool Simp_ClientEntity_Actor::GetHeadEuler(Asura_Euler_3 &xEuler) const { return false; }

// Ends the moves and every animation, plus the other camera's animation.
void Simp_ClientEntity_Actor::RemoveAllAnimations()
{
    if (m_pxMovementSystem) {
        m_pxMovementSystem->AbortCurrentMove(true);
        m_pxMovementSystem->Reset();
    }
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        pxAnimation->m_xRootControllerGroup.DestroyAllChildControllers();
    delete m_pxAnimForOtherCamera;
    m_pxAnimForOtherCamera = 0;
    m_bOnModelAnimInitialised = false;
}

void Simp_ClientEntity_Actor::ResetAnimations(bool bStartIdles)
{
    RemoveAllAnimations();
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        pxAnimation->CreateControllerGroup(GetMovementAnimationGroup(), 0x10001, 256, 0, 0);
    InitOnModelAnim();
    if (bStartIdles)
        UpdateMotionAnims();
}

// Buddy moves: punch combo, flinches and knockdowns, death volume, the NPC jump and ladder moves.
void Simp_ClientEntity_Actor::SetupBuddyMoves()
{
    m_pxMovementSystem = new Simp_Movement_System(this);
    Simp_Move_Punch *pxPunch = new Simp_Move_Punch(m_pxMovementSystem);
    Simp_Move_Punch_Combo_2 *pxPunchCombo2 = new Simp_Move_Punch_Combo_2(m_pxMovementSystem);
    Simp_Move_Punch_Combo_3 *pxPunchCombo3 = new Simp_Move_Punch_Combo_3(m_pxMovementSystem);
    pxPunch->m_bIsBuddyAI = true;
    pxPunchCombo2->m_bIsBuddyAI = true;
    pxPunchCombo3->m_bIsBuddyAI = true;
    pxPunch->SetNextMoves(1, pxPunchCombo2);
    pxPunchCombo2->SetNextMoves(1, pxPunchCombo3);
    new Simp_Move_LightFlinch(m_pxMovementSystem);
    new Simp_Move_MediumFlinch(m_pxMovementSystem);
    Simp_Move_HeavyFlinch *pxHeavyFlinch = new Simp_Move_HeavyFlinch(m_pxMovementSystem);
    Simp_Move_KnockdownLand *pxKnockdownLand = new Simp_Move_KnockdownLand(m_pxMovementSystem);
    Simp_Move_KnockdownDazed *pxKnockdownDazed = new Simp_Move_KnockdownDazed(m_pxMovementSystem);
    Simp_Move_KnockdownGetUp *pxKnockdownGetUp = new Simp_Move_KnockdownGetUp(m_pxMovementSystem);
    new Simp_Move_DeathVolume(m_pxMovementSystem);
    Simp_NPC_Move_Jump *pxJump = new Simp_NPC_Move_Jump(m_pxMovementSystem);
    Simp_NPC_Move_Land *pxLand = new Simp_NPC_Move_Land(m_pxMovementSystem);
    Simp_Move_Flung *pxFlung = new Simp_Move_Flung(m_pxMovementSystem);
    Simp_NPC_Move_LadderEnter *pxLadderEnter = new Simp_NPC_Move_LadderEnter(m_pxMovementSystem);
    Simp_NPC_Move_LadderClimbUp *pxLadderClimbUp = new Simp_NPC_Move_LadderClimbUp(m_pxMovementSystem);
    Simp_NPC_Move_LadderClimbDown *pxLadderClimbDown = new Simp_NPC_Move_LadderClimbDown(m_pxMovementSystem);
    Simp_NPC_Move_LadderExit *pxLadderExit = new Simp_NPC_Move_LadderExit(m_pxMovementSystem);
    Simp_NPC_Move_LadderIdle *pxLadderIdle = new Simp_NPC_Move_LadderIdle(m_pxMovementSystem);
    Simp_NPC_Move_LadderSlideStop *pxLadderSlideStop = new Simp_NPC_Move_LadderSlideStop(m_pxMovementSystem);
    m_pxMovementSystem->AddInitialMove(pxPunch);
    pxHeavyFlinch->SetNextMoves(1, pxKnockdownLand);
    pxKnockdownLand->SetNextMoves(1, pxKnockdownDazed);
    pxKnockdownDazed->SetNextMoves(1, pxKnockdownGetUp);
    pxJump->SetNextMoves(1, pxLand);
    pxFlung->SetNextMoves(1, pxLand);
    pxLadderEnter->SetNextMoves(2, pxLadderClimbUp, pxLadderClimbDown);
    pxLadderClimbUp->SetNextMoves(2, pxLadderIdle, pxLadderExit);
    pxLadderClimbDown->SetNextMoves(2, pxLadderSlideStop, pxLadderExit);
    pxLadderIdle->SetNextMoves(2, pxLadderClimbDown, pxLadderClimbUp);
    pxLadderSlideStop->SetNextMoves(1, pxLadderIdle);
}

// Average speed of an animation from the table (or by its own hash).
bool Simp_ClientEntity_Actor::GetAverageAnimSpeed(unsigned int uAnimID, float &fAnimSpeed, bool bUsingActualHashID) const
{
    if (!m_pxAnimTable && !bUsingActualHashID)
        return false;
    unsigned int uAnimHashID;
    if (bUsingActualHashID) {
        uAnimHashID = uAnimID;
    } else {
        uAnimHashID = m_pxAnimTable->GetAnimID(m_uCurrentAnimTablePage, uAnimID, 0);
        if (!uAnimHashID)
            return false;
    }
    Asura_Hierarchy_Anim *pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHashID);
    if (pxAnim) {
        fAnimSpeed = pxAnim->Speed;
        return true;
    }
    return false;
}

void Simp_ClientEntity_Actor::FireRadialPFX() {}

void Simp_ClientEntity_Actor::OnVisibilityChanged()
{
    UpdateShadowPFX();
    Asura_ClientEntity_PhysicalObject::OnVisibilityChanged();
}

void Simp_ClientEntity_Actor::SetTargetable(bool bTargetable)
{
    m_bIsTargetable = bTargetable;
    Simp_ClientEntity_PhysicalObject::SetTargetable(bTargetable);
}

// Ground height under the actor: the one its shadow found (and the height above it), else the animation's.
float Simp_ClientEntity_Actor::GetShadowYPosition(float *pfHeightAboveGround, float fMaxHeight) const
{
    if (m_fShadowYPosition == -1.0e30f) {
        if (m_xShapeInstance.m_pxAnimation)
            return m_xShapeInstance.m_pxAnimation->GetGroundYPosition(pfHeightAboveGround, fMaxHeight);
        return -1.0e30f;
    }
    if (pfHeightAboveGround)
        *pfHeightAboveGround = m_fShadowYPosition - GetCurrentPosition()->y;
    return m_fShadowYPosition;
}

void Simp_ClientEntity_Actor::ResetIdleFidgetVars()
{
    m_fFidgetTimer = 0.0f;
    m_uFidgetHash = 0;
}

// Alpha of the actor's animation. A see-through animation gets the transparent render flag.
void Simp_ClientEntity_Actor::SetAlpha(float fAlpha)
{
    Asura_Shape_Instance *pxShape = &m_xShapeInstance;
    pxShape->m_fAlpha = fAlpha;
    Asura_Animation *pxAnimation = pxShape->m_pxAnimation;
    if (pxAnimation) {
        pxAnimation->SetAlpha(fAlpha, true);
        Simp_SpecialFX::SetAnimationProjectFlag(pxAnimation, 512, fAlpha < 1.0f);
    }
}
