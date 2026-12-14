// Cutscene actors. Base actor follows its tracks and hides the entity it replaces; hierarchy actor has skin, anim and
// attachments; camera has target, anim and hand-held shake; plus the shape actor.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_Track.h"
#include "Simp_Cutscene.h"
#include "Asura_Cutscene_Actor_Camera.h"
#include "Asura_ClientCutscene_Actor_Camera.h"
#include "Asura_Cutscene_Actor.h"
#include "Asura_Cutscene_Attachment.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Physics_Object.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_Animation_System.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Collision_Box.h"
#include "Asura_TextureManagement.h"
#include "Asura_Camera.h"
#include "Asura_Maths.h"
#include "Asura_PerlinNoise_System.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Hash.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_String.h"
#include "Simp_Settings.h"
#include "MSL_math.h"
#include "MSL_string.h"
#include "Asura_Guid.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

bool Asura_ClientCutscene_Actor_Hierarchy::DontRender = false;
bool Asura_ClientCutscene_Actor_Camera::Disable = false;

Asura_Cutscene_Actor::Asura_Cutscene_Actor(Asura_Cutscene *pxCutscene, int iType)
{
    Cutscene = pxCutscene;
    Type = iType;
    NumberOfTracks = 0;
    Tracks = 0;
    m_uGuid = ASURA_GUID_UNREGISTERED;
    m_uGuidToReplace = ASURA_GUID_UNREGISTERED;
    m_bAttached = false;
    m_uActorFlags = 0;
    m_fTrackTimer = 0.0f;
    m_bTryToHideEntityAgain = false;
    m_pxDynamicObject = 0;
}

Asura_Cutscene_Actor::~Asura_Cutscene_Actor()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    for (int i = 0; i < NumberOfTracks; i++)
        delete Tracks[i];
    if (Tracks) {
        delete[] Tracks;
        Tracks = 0;
    }
    Asura_ResourceAllocator::PopResource();
    if (m_pxDynamicObject) {
        Asura_Physics_Object::Destroy(m_pxDynamicObject);
        m_pxDynamicObject = 0;
    }
}

// Project allocator gets first choice, else the engine's own actor of the type (only the camera target is made on
// the server).
Asura_Cutscene_Actor *Asura_Cutscene_Actor::AllocateActor(int iActorType, bool bServer, Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Actor *pxActor = Project_AllocateActor(iActorType, bServer, pxCutscene);
    if (!pxActor) {
        switch (iActorType) {
        case ACAT_Camera:
            if (!bServer)
                return new Asura_ClientCutscene_Actor_Camera(pxCutscene);
            break;
        case ACAT_CameraTarget:
            return new Asura_Cutscene_Actor_CameraTarget(pxCutscene);
        case ACAT_Hierarchy:
            if (!bServer)
                return new Asura_ClientCutscene_Actor_Hierarchy(pxCutscene, ACAT_Hierarchy);
            break;
        case ACAT_Shape:
            if (!bServer)
                return new Asura_ClientCutscene_Actor_Shape(pxCutscene);
            break;
        }
    }
    return pxActor;
}

// Hides (or reshows) the entity the actor replaces. On the client it may not exist yet, so hiding is retried next
// update.
inline void Asura_Cutscene_Actor::HideEntityToReplace(bool bHide)
{
    if (m_uGuidToReplace == ASURA_GUID_UNREGISTERED)
        return;
    if (Cutscene->PlaysOnServer) {
        Asura_ServerEntity_PhysicalObject *pxEntity = Asura_ServerEntity_PhysicalObject::FindEntity(m_uGuidToReplace);
        if (pxEntity)
            pxEntity->HideForCutscene(bHide);
    } else {
        Asura_ClientEntity_PhysicalObject *pxEntity = Asura_ClientEntity_PhysicalObject::FindEntity(m_uGuidToReplace);
        if (pxEntity)
            pxEntity->HideForCutscene(bHide);
        else if (bHide)
            m_bTryToHideEntityAgain = true;
    }
}

// Resets track timer and position, hides the replaced entity (on the client it may not exist yet; retried next
// update).
void Asura_Cutscene_Actor::Initialise()
{
    CurrentTrack = 0;
    Orientation.Identity();
    Position.x = Position.y = Position.z = -1.0e30f;
    m_bAttached = false;
    m_fTrackTimer = 0.0f;
    m_bTryToHideEntityAgain = false;
    HideEntityToReplace(true);
}

void Asura_Cutscene_Actor::Finish()
{
    m_bTryToHideEntityAgain = false;
    HideEntityToReplace(false);
    if (m_pxDynamicObject) {
        Asura_Physics_Object::Destroy(m_pxDynamicObject);
        m_pxDynamicObject = 0;
    }
}

// Moves along the tracks (to the track whose start time has been reached); keeps a collision object in step if the
// actor has collisions.
void Asura_Cutscene_Actor::Update(float fFrameTime)
{
    if (m_bTryToHideEntityAgain) {
        m_bTryToHideEntityAgain = false;
        HideEntityToReplace(true);
    }
    if (!NumberOfTracks)
        return;
    if (!(m_uActorFlags & 1)) {
        float fNewTime = m_fTrackTimer + fFrameTime;
        if (fNewTime < m_fTrackTimer)
            CurrentTrack = 0;
        m_fTrackTimer = fNewTime;
        while (CurrentTrack + 1 < NumberOfTracks && m_fTrackTimer >= Tracks[CurrentTrack + 1]->GetStartTime())
            CurrentTrack++;
    }
    Asura_Cutscene_Track *pxTrack = Tracks[CurrentTrack];
    Asura_Cutscene_Track *pxNextTrack = CurrentTrack + 1 < NumberOfTracks ? Tracks[CurrentTrack + 1] : 0;
    if (!m_bAttached)
        pxTrack->GetPositionFromTime(m_fTrackTimer, &Position, pxNextTrack);
    if (m_uActorFlags & 2) {
        if (!m_pxDynamicObject) {
            m_pxDynamicObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
            if (!SetCollisionObject()) {
                Asura_Physics_Object::Destroy(m_pxDynamicObject);
                m_pxDynamicObject = 0;
            }
        }
        if (m_pxDynamicObject) {
            m_pxDynamicObject->TeleportTo(Position);
            m_pxDynamicObject->SetOrientation(Orientation);
        }
    }
}

void Asura_Cutscene_Actor::UpdateOrientation()
{
    Asura_Cutscene_Track *pxTrack = Tracks[CurrentTrack];
    pxTrack->GetOrientationFromTime(m_fTrackTimer, &Orientation,
                                    CurrentTrack + 1 < NumberOfTracks ? Tracks[CurrentTrack + 1] : 0);
}

float Asura_Cutscene_Actor::GetLastPointTime() const
{
    if (NumberOfTracks)
        return Tracks[NumberOfTracks - 1]->GetEndTime();
    return 0.0f;
}

// Loads the animation from its file name if not already loaded.
bool Asura_Cutscene_Actor::LoadAnimFile(const Asura_String &xAnimName, Asura_String &xAnimFileName)
{
    if (!xAnimName.LengthInCharacters)
        return false;
    if (!Asura_Animation_System::s_xHandler.GetAnimByHash(Asura_GetHashID(xAnimName.GetString()))) {
        if (!xAnimFileName.IsNull())
            return LoadAsuraFile(xAnimFileName.GetString());
        return false;
    }
    return true;
}

Asura_Cutscene_Actor_Hierarchy::~Asura_Cutscene_Actor_Hierarchy()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);
    for (int i = 0; i < m_iNumberOfAttachments; i++)
        delete m_ppxAttachments[i];
    if (m_ppxAttachments) {
        delete[] m_ppxAttachments;
        m_ppxAttachments = 0;
    }
    Asura_ResourceAllocator::PopResource();
    if (m_pxCollisionObject)
        delete m_pxCollisionObject;
}

void Asura_Cutscene_Actor_Hierarchy::Initialise()
{
    Asura_Cutscene_Actor::Initialise();
    Asura_Cutscene_Track *pxTrack = Tracks[CurrentTrack];
    Asura_Cutscene_Track *pxNextTrack = CurrentTrack + 1 < NumberOfTracks ? Tracks[CurrentTrack + 1] : 0;
    pxTrack->GetPositionFromTime(0.0f, &Position, pxNextTrack);
    pxTrack->GetOrientationFromTime(0.0f, &Orientation, pxNextTrack);
    m_bIgnoreAnimMovement = false;
}

void Asura_Cutscene_Actor_Hierarchy::Finish()
{
    if (m_pxCollisionObject) {
        delete m_pxCollisionObject;
        m_pxCollisionObject = 0;
    }
    Asura_Cutscene_Actor::Finish();
}

// Anim movement offset moves the actor while its track is stopped. Attachments updated after the animation is posed.
void Asura_Cutscene_Actor_Hierarchy::Update(float frameTime)
{
    if (!NumberOfTracks)
        return;
    Asura_Cutscene_Actor::Update(frameTime);
    if (!m_bAttached)
        UpdateOrientation();
    Asura_Animation *pxAnim = GetAnimation();
    if (pxAnim && !m_bIgnoreAnimMovement) {
        UpdateAnimTimers();
        Asura_Vector_3 xOffset;
        if (pxAnim->GetMovementOffset(&xOffset, 0)) {
            if (Tracks[CurrentTrack]->GetSpeedFromTime(m_fTrackTimer) == 0.0f)
                Position += xOffset * Orientation;
        }
    }
    if (pxAnim) {
        pxAnim->m_uFrameOfLastBoneUpdate = (unsigned int)-1;
        pxAnim->m_uFrameOfLastBoundingBoxUpdate = (unsigned int)-1;
        for (int i = 0; i < m_iNumberOfAttachments; i++)
            m_ppxAttachments[i]->InvalidateBonesUpdateFrameStamp();
    }
    if (pxAnim && m_iNumberOfAttachments) {
        UpdateAnimTimers();
        pxAnim->Render(Position, Orientation, 0x3000000);
    }
    for (int i = 0; i < m_iNumberOfAttachments; i++)
        m_ppxAttachments[i]->Update(frameTime);
}

void Asura_Cutscene_Actor_Hierarchy::PreDestructionCleanup()
{
    if (AnimID != -1) {
        Cutscene->AnimationNames.RemoveName(AnimID);
        Cutscene->AnimationFileNames.RemoveName(AnimID);
        AnimID = -1;
    }
    if (SkinID != -1) {
        Cutscene->SkinNames.RemoveName(SkinID);
        Cutscene->SkinFileNames.RemoveName(SkinID);
        SkinID = -1;
    }
    for (int i = 0; i < m_iNumberOfAttachments; i++)
        m_ppxAttachments[i]->PreDestructionCleanup();
}

// Loads the skin (characters folder, else cutscene props folder; keeps whichever name worked) and the animation.
void Asura_Cutscene_Actor_Hierarchy::LoadFiles()
{
    if (SkinID == -1)
        return;
    const Asura_String &xSkinName = Cutscene->SkinNames.GetName(SkinID);
    if (!xSkinName.LengthInCharacters)
        return;
    if (!Asura_Animation_System::s_xHandler.GetSkin(xSkinName.GetString())) {
        Asura_String &xSkinFileName = Cutscene->SkinFileNames.GetName(SkinID);
        if (!xSkinFileName.IsNull()) {
            LoadAsuraFile(xSkinFileName.GetString());
        } else {
            char filename[200];
            Asura_PrintfToBfr(filename, "Characters\\%s\\%s.asr", 200, true, xSkinName.GetString(), xSkinName.GetString());
            if (!LoadAsuraFile(filename) && Cutscene->CutsceneDirectory.LengthInCharacters) {
                Asura_PrintfToBfr(filename, "Cutscenes\\%s\\Props\\%s.asr", 200, true, Cutscene->CutsceneDirectory.GetString(),
                                  xSkinName.GetString());
                LoadAsuraFile(filename);
            }
            if (Asura_Animation_System::s_xHandler.GetSkin(xSkinName.GetString()))
                xSkinFileName = filename;
        }
    }
    if (AnimID != -1)
        LoadAnimFile(Cutscene->AnimationNames.GetName(AnimID), Cutscene->AnimationFileNames.GetName(AnimID));
}

// Loads the animation as the base actor does, else from the skin animation folder or the cutscene folder.
bool Asura_Cutscene_Actor_Hierarchy::LoadAnimFile(const Asura_String &animName, Asura_String &animFileName)
{
    if (!animName.LengthInCharacters)
        return false;
    if (!Asura_Cutscene_Actor::LoadAnimFile(animName, animFileName)) {
        const Asura_String &xSkinName = Cutscene->SkinNames.GetName(SkinID);
        if (!xSkinName.LengthInCharacters)
            return false;
        char filename[200];
        Asura_PrintfToBfr(filename, "Characters\\%s\\Anims\\%s.asr", 200, true, xSkinName.GetString(), animName.GetString());
        if (!LoadAsuraFile(filename) && Cutscene->CutsceneDirectory.LengthInCharacters) {
            Asura_PrintfToBfr(filename, "Cutscenes\\%s\\%s.asr", 200, true, Cutscene->CutsceneDirectory.GetString(),
                              animName.GetString());
            LoadAsuraFile(filename);
        }
        if (Asura_Animation_System::s_xHandler.GetAnimByHash(Asura_GetHashID(animName.GetString()))) {
            animFileName = filename;
            return true;
        }
        return false;
    }
    return true;
}

void Asura_Cutscene_Actor_Hierarchy::ActivateAttachment(unsigned int uID, bool bActivate)
{
    for (int i = 0; i < m_iNumberOfAttachments; i++) {
        if (uID == m_ppxAttachments[i]->GetID()) {
            m_ppxAttachments[i]->Activate(bActivate);
            return;
        }
    }
}

// Skin collision object, else a box round its collision bounds.
bool Asura_Cutscene_Actor_Hierarchy::SetCollisionObject()
{
    if (!m_pxDynamicObject)
        return false;
    if (GetAnimation() && GetAnimation()->Skin) {
        if (GetAnimation()->Skin->GetCollisionObject()) {
            m_pxDynamicObject->SetCollisionObject(GetAnimation()->Skin->GetCollisionObject());
        } else {
            m_pxCollisionObject = new Asura_Collision_Box(GetAnimation()->Skin->GetCollisionBB());
            m_pxDynamicObject->SetCollisionObject(m_pxCollisionObject);
        }
        return true;
    }
    return false;
}

Asura_ClientCutscene_Actor_Hierarchy::Asura_ClientCutscene_Actor_Hierarchy(Asura_Cutscene *pxCutscene,
                                                                           Asura_Cutscene_Actor_Type eType)
    : Asura_Cutscene_Actor_Hierarchy(pxCutscene, eType)
{
    Animation = 0;
}

// Makes the skin's animation with its texture, starts the actor animation.
void Asura_ClientCutscene_Actor_Hierarchy::Initialise()
{
    Asura_Cutscene_Actor_Hierarchy::Initialise();
    if (SkinID == -1)
        return;
    const Asura_String &xSkinName = Cutscene->SkinNames.GetName(SkinID);
    if (!xSkinName.LengthInCharacters)
        return;
    if (!Animation)
        Animation = new Asura_Animation(xSkinName.GetString());
    if (m_uTextureHash) {
        int iTextureID = Asura_Texture_Management::GetIndexFromHashID(m_uTextureHash);
        Animation->m_iAnimTexID = iTextureID;
    }
    LastAnimTimer = 0.0f;
    Animation->TimersUpdatedBeforeRender = true;
    if (AnimID != -1) {
        const Asura_String &xAnimName = Cutscene->AnimationNames.GetName(AnimID);
        if (xAnimName.LengthInCharacters) {
            Animation->m_xPrimaryWrapper.StartAnim2(Asura_GetHashID(xAnimName.GetString()),
                                                   m_iAnimationFlags & 0x3FFFFFFF, 0.0f, m_fAnimationDelay);
            m_bIgnoreAnimMovement = (m_iAnimationFlags & 0x40000000) != 0;
        }
    }
}

void Asura_ClientCutscene_Actor_Hierarchy::InitialiseAttachments()
{
    for (int i = 0; i < m_iNumberOfAttachments; i++)
        m_ppxAttachments[i]->Initialise();
}

void Asura_ClientCutscene_Actor_Hierarchy::Finish()
{
    Asura_Cutscene_Actor_Hierarchy::Finish();
    for (int i = 0; i < m_iNumberOfAttachments; i++)
        m_ppxAttachments[i]->Finish();
    delete Animation;
    Animation = 0;
}

// Advances the animation by the cutscene time since the last update, at the track speed.
void Asura_ClientCutscene_Actor_Hierarchy::UpdateAnimTimers()
{
    if (NumberOfTracks && !DontRender && Animation && Cutscene->Timer != LastAnimTimer) {
        float fSpeed = Tracks[CurrentTrack]->GetSpeedFromTime(m_fTrackTimer);
        if (fSpeed > 0.0f)
            Animation->m_xPrimaryWrapper.SetAnimDurationBySpeed(fSpeed, 0);
        Animation->UpdateTimers(Cutscene->Timer - LastAnimTimer, true);
        LastAnimTimer = Cutscene->Timer;
    }
}

void Asura_ClientCutscene_Actor_Hierarchy::Render()
{
    if (!m_bAttached && NumberOfTracks && !DontRender && Animation) {
        if (Cutscene->Timer != LastAnimTimer) {
            float fSpeed = Tracks[CurrentTrack]->GetSpeedFromTime(m_fTrackTimer);
            if (fSpeed > 0.0f)
                Animation->m_xPrimaryWrapper.SetAnimDurationBySpeed(fSpeed, 0);
        }
        unsigned int uRenderFlags = 0x1000000;
        if (Cutscene->m_iCutsceneFlags & 0x10)
            uRenderFlags |= 0x20000000;
        if (m_uHierarchyFlags & 1)
            uRenderFlags |= 0x40000000;
        if (m_uHierarchyFlags & 2)
            uRenderFlags |= 0x2000000;
        Animation->UpdateTimers(Cutscene->Timer - LastAnimTimer, false);
        Animation->Render(Position, Orientation, uRenderFlags);
        Animation->PlaySoundsForLastFrame();
        LastAnimTimer = Cutscene->Timer;
        for (int i = 0; i < m_iNumberOfAttachments; i++)
            m_ppxAttachments[i]->Render();
    }
}

void Asura_ClientCutscene_Actor_Hierarchy::RenderShadow()
{
    if (!m_bAttached && !DontRender && Animation) {
        if (m_uHierarchyFlags & 1 || m_uHierarchyFlags & 2)
            return;
        Animation->RenderShadow(Position, Orientation, 0);
        for (int i = 0; i < m_iNumberOfAttachments; i++)
            m_ppxAttachments[i]->RenderShadow();
    }
}

void Asura_ClientCutscene_Actor_Hierarchy::ChangeAnimation(int iAnimID, float time, int flags, float tweenDuration)
{
    if (!Animation)
        return;
    Asura_String animationName(Cutscene->AnimationNames.GetName(iAnimID).GetString());
    if (!animationName.LengthInCharacters)
        return;
    Animation->m_xPrimaryWrapper.StartAnim2(Asura_GetHashID(animationName.GetString()), flags, tweenDuration,
                                           time - LastAnimTimer);
}

void Asura_ClientCutscene_Actor_Hierarchy::ChangeAnimation(unsigned int uAnimHash, float time, int flags,
                                                           float fTweenDuration)
{
    Animation->m_xPrimaryWrapper.StartAnim2(uAnimHash, flags, fTweenDuration, time - LastAnimTimer);
}

void Asura_ClientCutscene_Actor_Hierarchy::PlayAnimationToPos(int iAnimID, float fTime, float fStartTimer,
                                                              float fEndTimer, int iFlags, float fTweenDuration)
{
    if (!Animation)
        return;
    Asura_String xAnimationName(Cutscene->AnimationNames.GetName(iAnimID).GetString());
    if (!xAnimationName.LengthInCharacters)
        return;
    Animation->m_xPrimaryWrapper.PlayAnimToPos(Asura_GetHashID(xAnimationName.GetString()), fStartTimer, fEndTimer,
                                              iFlags, fTweenDuration);
    Animation->m_xPrimaryWrapper.SetTimeDelay(fTime - LastAnimTimer, 0);
}

int Asura_ClientCutscene_Actor_Hierarchy::GetAnimationFlagsForLastFrame() const
{
    if (Animation)
        return Animation->m_xPrimaryWrapper.GetFlagsForAllAnimsLastFrame();
    return 0;
}

int Asura_ClientCutscene_Actor_Hierarchy::PlaySecondaryAnimation(int iAnimID, float time, int flags, float weight,
                                                                 float fTweenDuration, bool bAutoRemove)
{
    if (!Animation)
        return -1;
    Asura_String animationName(Cutscene->AnimationNames.GetName(iAnimID).GetString());
    if (!animationName.LengthInCharacters)
        return -1;
    if (bAutoRemove)
        flags |= 8;
    int iHandle = Animation->m_xPrimaryWrapper.AddOneShotAnim2(Asura_GetHashID(animationName.GetString()), weight,
                                                              flags, time - LastAnimTimer);
    if (iHandle != -1)
        Animation->m_xPrimaryWrapper.SetTweenDuration(fTweenDuration, iHandle);
    return iHandle;
}

int Asura_ClientCutscene_Actor_Hierarchy::PlaySecondaryAnimationToPos(int iAnimID, float fTime, float fStartTimer,
                                                                      float fEndTimer, int iFlags, float fWeight,
                                                                      float fTweenDuration, bool bAutoRemove)
{
    if (!Animation)
        return -1;
    Asura_String xAnimationName(Cutscene->AnimationNames.GetName(iAnimID).GetString());
    if (!xAnimationName.LengthInCharacters)
        return -1;
    if (bAutoRemove)
        iFlags |= 8;
    int iHandle = Animation->m_xPrimaryWrapper.PlayOneShotAnimToPos(Asura_GetHashID(xAnimationName.GetString()), fWeight,
                                                                   fStartTimer, fEndTimer, iFlags);
    if (iHandle != -1) {
        Animation->m_xPrimaryWrapper.SetTimeDelay(fTime - LastAnimTimer, iHandle);
        Animation->m_xPrimaryWrapper.SetTweenDuration(fTweenDuration, iHandle);
    }
    return iHandle;
}

void Asura_ClientCutscene_Actor_Hierarchy::RemoveSecondaryAnimation(int iHandle)
{
    Animation->m_xPrimaryWrapper.RemoveOneShotAnim(iHandle);
}

void Asura_ClientCutscene_Actor_Hierarchy::ChangeTextureAnimation(int iAnimID, float fSpeed, unsigned int uFlags)
{
    if (!Animation)
        return;
    if (uFlags & 1)
        Animation->m_xTextureAnimController.SetSequence(iAnimID);
    if (uFlags & 2)
        Animation->m_xTextureAnimController.m_fSpeed = fSpeed;
}

// Actor position, moved to the skin compass point if it has one.
void Asura_ClientCutscene_Actor_Hierarchy::GetSoundPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = Position;
    if (Animation) {
        Asura_Vector_3 xOffset;
        if (Animation->GetOffsetFromCompassPoint(xOffset))
            xPosition += xOffset * Orientation;
    }
}

// Starts at the initial FOV, finds its target by name, becomes the active camera if there is none.
void Asura_Cutscene_Actor_Camera::Initialise()
{
    Asura_Cutscene_Actor::Initialise();
    m_fCurrentFOV = m_fInitialFOV;
    if (m_xTargetName.IsNull())
        Target = 0;
    else
        Target = Cutscene->GetActorByName(m_xTargetName.GetString());
    if (!Cutscene->m_pxActiveCamera)
        Cutscene->SetActiveCamera(this);
    m_pxAnim = 0;
}

// Points at the target (keeping track roll if asked) or follows the track orientation; then camera anim and hand-held
// shake.
void Asura_Cutscene_Actor_Camera::Update(float fFrameTime)
{
    if (!NumberOfTracks)
        return;
    Asura_Cutscene_Actor::Update(fFrameTime);
    Asura_Cutscene_Track *pxTrack = Tracks[CurrentTrack];
    Asura_Cutscene_Track *pxNextTrack = CurrentTrack + 1 < NumberOfTracks ? Tracks[CurrentTrack + 1] : 0;
    bool bUseCameraTarget = false;
    if (Target && Target->NumberOfTracks)
        bUseCameraTarget = true;
    if (m_pxAnim && !(m_iAnimationFlags & 0x20000000))
        bUseCameraTarget = false;
    if (bUseCameraTarget) {
        Asura_Vector_3 direction = Target->Position - Position;
        if (direction.x || direction.y || direction.z) {
            direction.Normalise();
            Asura_Maths::OrientationFromDirection(Orientation, direction);
        }
        if (pxTrack->m_uTrackFlags & 4) {
            Asura_Matrix_3x3 xMat;
            pxTrack->GetOrientationFromTime(Cutscene->Timer, &xMat, pxNextTrack);
            Asura_Euler_3 xEuler;
            xEuler.FromMatrix(xMat);
            xEuler.x = 0.0f;
            xEuler.y = 0.0f;
            xEuler.ToMatrix(xMat);
            Orientation = Orientation * xMat;
        }
    } else if (!m_bAttached) {
        pxTrack->GetOrientationFromTime(m_fTrackTimer, &Orientation, pxNextTrack);
    }
    if (m_pxAnim) {
        m_fAnimTimer = (Cutscene->Timer - m_fLastAnimUpdateTime) + m_fAnimTimer;
        m_fLastAnimUpdateTime = Cutscene->Timer;
        if (m_pxAnim->Duration && (m_iAnimationFlags & 1)) {
            while (m_fAnimTimer > m_pxAnim->Duration)
                m_fAnimTimer -= m_pxAnim->Duration;
        }
        float fDuration = m_pxAnim->Duration ? m_pxAnim->Duration : 1.0f;
        float fTimer = Asura_Maths::ClampToRange(m_fAnimTimer / fDuration, 0.0f, 1.0f);
        Asura_Quat xAnimQuat;
        Asura_Vector_3 xAnimOffset;
        m_pxAnim->GetRelativeBonePosition(0, fTimer, &xAnimOffset, &xAnimQuat);
        Asura_Matrix_3x3 xAnimMat;
        xAnimQuat.ToMatrix(xAnimMat);
        Position += xAnimOffset * Orientation;
        Orientation = Orientation * xAnimMat;
    }
    if (m_bHandheldCamera) {
        float fSpeed = Tracks[CurrentTrack]->GetSpeedFromTime(m_fTrackTimer);
        fSpeed *= m_fHandheldSpeedScale;
        if (fSpeed > 1.0f)
            fSpeed = 1.0f;
        if (fSpeed < m_fHandheldMinScale)
            fSpeed = m_fHandheldMinScale;
        Asura_Vector_3 xXVec(Orientation.e11, Orientation.e21, Orientation.e31);
        Asura_Vector_3 xYVec(Orientation.e12, Orientation.e22, Orientation.e32);
        Asura_Vector_3 xZVec(Orientation.e13, Orientation.e23, Orientation.e33);
        float fJitterX = fSpeed * m_fHandheldPitch *
                         Asura_PerlinNoise_System::GetNoise(fSpeed * (m_fTrackTimer * m_fHandheldFrequency), 0);
        float fJitterY = fSpeed * m_fHandheldYaw *
                         Asura_PerlinNoise_System::GetNoise(4.0f + fSpeed * (m_fTrackTimer * m_fHandheldFrequency), 0);
        float fJitterZ = fSpeed * m_fHandheldRoll *
                         Asura_PerlinNoise_System::GetNoise(12.0f + fSpeed * (m_fTrackTimer * m_fHandheldFrequency), 0);
        Asura_Euler_3 xJitter(fJitterX, fJitterY, fJitterZ);
        Asura_Matrix_3x3 xJitterMat;
        xJitter.ToMatrix(xJitterMat);
        Orientation = Orientation * xJitterMat;
    }
}

unsigned int Asura_Cutscene_Actor_Camera::GetDefaultTrackFlags() const
{
    return 8;
}

// The camera animation starts at the given cutscene time.
void Asura_Cutscene_Actor_Camera::ChangeAnimation(int iAnimID, float fTime, int iFlags)
{
    m_pxAnim = 0;
    m_fAnimTimer = Cutscene->Timer - fTime;
    m_fLastAnimUpdateTime = Cutscene->Timer;
    m_iAnimationFlags = iFlags;
    if (iAnimID != -1) {
        const char *pcName = Cutscene->AnimationNames.GetName(iAnimID).GetString();
        if (pcName)
            m_pxAnim = Asura_Animation_System::s_xHandler.GetAnimByHash(Asura_GetHashID(pcName));
    }
}

void Asura_Cutscene_Actor_Camera::SetCameraTarget(const char *pcTargetName)
{
    if (!pcTargetName)
        Target = 0;
    else
        Target = Cutscene->GetActorByName(pcTargetName);
}

// Active camera moves the game camera, widening the FOV for wide screen in the Wii-moment games.
void Asura_ClientCutscene_Actor_Camera::Update(float fFrameTime)
{
    Asura_Cutscene_Actor_Camera::Update(fFrameTime);
    if (this == Cutscene->m_pxActiveCamera && !Disable) {
        Asura_Camera::SetPosition(Position);
        Asura_Camera::SetOrientation(Orientation);
        Asura_Camera::SetCameraIndex(0);
        if (Asura_Camera::s_bIsWidescreen && Simp_Settings::s_eGameType == 5) {
            float fTan = tan(0.5f * m_fCurrentFOV);
            float fAngle = atan2(1.33333349f * fTan, 1.0);
            Asura_Camera::SetHorizontalFieldOfView(2.0f * fAngle, 1.0f);
        } else {
            Asura_Camera::SetHorizontalFieldOfView(m_fCurrentFOV, 1.0f);
        }
    }
}

void Asura_Cutscene_Actor_Shape::Update(float fFrameTime)
{
    if (!NumberOfTracks)
        return;
    Asura_Cutscene_Actor::Update(fFrameTime);
    if (!m_bAttached)
        UpdateOrientation();
}

void Asura_ClientCutscene_Actor_Shape::Initialise()
{
    Asura_Cutscene_Actor::Initialise();
    m_xShapeInstance.SetShape(m_uShapeHash);
    if (m_uShapeFlags & 1)
        m_xShapeInstance.m_uFlags |= 2;
    else
        m_xShapeInstance.m_uFlags &= ~2;
}

void Asura_ClientCutscene_Actor_Shape::Render()
{
    if (m_bAttached)
        return;
    if (Cutscene && (Cutscene->m_iCutsceneFlags & 0x10))
        m_xShapeInstance.m_uFlags |= 0x40;
    else
        m_xShapeInstance.m_uFlags &= ~0x40;
    m_xShapeInstance.SetNewPosAndOri(Position, Orientation);
    m_xShapeInstance.Render(0);
}

void Asura_ClientCutscene_Actor_Shape::RenderShadow()
{
    if (!m_bAttached && !(m_uShapeFlags & 1))
        m_xShapeInstance.RenderShadow(0);
}
