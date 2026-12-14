// Hierarchy animations. The handler owns the loaded animations and skins; Asura_Animation is a skin playing a tree
// of animation controllers, with attachments, colour, lighting and a cached position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Hash.h"
#include "Asura_Maths.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Timers.h"
#include "Asura_Camera.h"
#include "Asura_Hierarchy.h"
#include "Asura_Chunk_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_AnimTable_System.h"
#include "Asura_Animation_System.h"
#include "Asura_Animation.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Sound.h"
#include "Asura_Sound_Event.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Module.h"
#include "Asura_Environment_System.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_CollisionMesh.h"
#include "Asura_GI_Solution.h"
#include "Asura_SphericalHarmonics.h"
#include "Asura_Animation_Posable.h"

// The rotation of a matrix.
inline Asura_Quat::Asura_Quat(const Asura_Matrix_3x3 &xMatrix)
{
    FromMatrix(xMatrix);
}

inline void Asura_Hierarchy_TweenStore_BoneData::GetPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = m_xPosition;
}

inline void Asura_Hierarchy_TweenStore_BoneData::GetOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    m_xOrientation.ToMatrix(xOrientation);
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The name being hashed while a skin is set by name.
static const char *g_szPreHashNameTemp;

Asura_Animation_Handler Asura_Animation_System::s_xHandler;

void (*Asura_Animation::s_pfnProjectInitialiseCallback)(Asura_Animation *);

// Starts empty: one bone, no key frames, flags, sounds or compressed data.
inline Asura_Hierarchy_Anim::Asura_Hierarchy_Anim()
{
    NumberOfBones = 1;
    Duration = 0.0f;
    BoneAnims = 0;
    BoneLengths = 0;
    m_iBoneForMovementScale = 0;
    NumberOfAnimationFlags = 0;
    AnimationFlags = 0;
    Speed = 0.0f;
    Direction = 0.0f;
    IsDeltaAnimation = false;
    m_bSharedAnimDeltaPos = false;
    m_bSharedAnimDeltaOrient = false;
    m_pxCompressedQuatKeyFrames = 0;
    m_pxCompressedTimeKeyFrames = 0;
    m_pxCompressedBoneData = 0;
    m_pxCompressedBoneOffsets = 0;
    m_uTotalNumberOfCompressedKeyFrames = 0;
    m_uTotalNumberOfCompressedBoneOffsets = 0;
    m_pxBB = 0;
    m_fBoundingRadius = 0.0f;
    m_fLoopPoint = 0.0f;
    m_iNumberOfAnimationSounds = 0;
    m_pxAnimationSounds = 0;
    m_iNumberOfSoundDefns = 0;
    m_pxSoundDefns = 0;
    m_bHasMovementData = false;
    m_uHashID = 0;
}

// Frees the bone animations, bone lengths, flags, compressed data, bounding box and sounds.
inline Asura_Hierarchy_Anim::~Asura_Hierarchy_Anim()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);
    if (BoneAnims) {
        delete[] BoneAnims;
        BoneAnims = 0;
    }
    if (BoneLengths) {
        delete[] BoneLengths;
        BoneLengths = 0;
    }
    if (AnimationFlags) {
        delete[] AnimationFlags;
        AnimationFlags = 0;
    }
    if (m_pxCompressedQuatKeyFrames) {
        delete[] m_pxCompressedQuatKeyFrames;
        m_pxCompressedQuatKeyFrames = 0;
    }
    if (m_pxCompressedTimeKeyFrames) {
        delete[] m_pxCompressedTimeKeyFrames;
        m_pxCompressedTimeKeyFrames = 0;
    }
    if (m_pxCompressedBoneData) {
        delete[] m_pxCompressedBoneData;
        m_pxCompressedBoneData = 0;
    }
    if (m_pxCompressedBoneOffsets) {
        delete[] m_pxCompressedBoneOffsets;
        m_pxCompressedBoneOffsets = 0;
    }
    if (m_pxBB)
        delete m_pxBB;
    if (m_pxAnimationSounds) {
        delete[] m_pxAnimationSounds;
        m_pxAnimationSounds = 0;
    }
    if (m_pxSoundDefns) {
        delete[] m_pxSoundDefns;
        m_pxSoundDefns = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

// The handler starts with empty animation and skin trees.
Asura_Animation_Handler::Asura_Animation_Handler()
{
}

// Frees every animation, then every skin.
void Asura_Animation_Handler::ReleaseAll()
{
    m_xAnimTree.Reset();
    ReleaseSkins();
}

Asura_Animation_Handler::~Asura_Animation_Handler()
{
    ReleaseAll();
}

// Deletes one skin of the skin tree.
void DeleteContents(unsigned int uHash, Asura_Hierarchy_Skin **ppxSkin)
{
    delete *ppxSkin;
    *ppxSkin = 0;
}

// Deletes every skin and frees the skin tree.
void Asura_Animation_Handler::ReleaseSkins()
{
    m_xSkinTree.Traverse(DeleteContents);
    m_xSkinTree.Reset();
}

// Adds an empty animation under the name's hash; fails if the name is already loaded.
bool Asura_Animation_Handler::NewAnimation(const char *pcName, Asura_Hierarchy_Anim *&pxAnim)
{
    unsigned int uHash = Asura_GetHashID(pcName);
    pxAnim = m_xAnimTree.GetDataByHash(uHash, true);
    if (!pxAnim) {
        pxAnim = m_xAnimTree.AddNode(uHash);
        return true;
    }
    return false;
}

// Adds and names a new skin under the name's hash; fails if the name is already loaded.
bool Asura_Animation_Handler::NewSkin(const char *szSkinName, Asura_Hierarchy_Skin *&pxSkin)
{
    unsigned int uHash = Asura_GetHashID(szSkinName);
    pxSkin = GetSkinByHash(uHash);
    if (!pxSkin) {
        Asura_Hierarchy_Skin *pxNewSkin = Asura_Hierarchy_System::Project_AllocateSkin();
        *m_xSkinTree.AddNode(uHash) = pxNewSkin;
        pxSkin = pxNewSkin;
        if (pxNewSkin) {
            pxNewSkin->Name = szSkinName;
            pxSkin->m_uNameHashID = uHash;
        }
        return pxSkin != 0;
    }
    return false;
}

Asura_Hierarchy_Skin *Asura_Animation_Handler::GetSkin(const char *pcName)
{
    Asura_Hierarchy_Skin **ppxSkin = m_xSkinTree.GetDataByHash(Asura_GetHashID(pcName), true);
    return ppxSkin ? *ppxSkin : 0;
}

Asura_Hierarchy_Skin *Asura_Animation_Handler::GetSkinByHash(unsigned int uHash)
{
    Asura_Hierarchy_Skin **ppxSkin = m_xSkinTree.GetDataByHash(uHash, true);
    return ppxSkin ? *ppxSkin : 0;
}

void Asura_Animation_System::Initialise()
{
    Asura_Hierarchy_System::Initialise();
    Asura_AnimTable_System::Initialise();
}

void Asura_Animation_System::Shutdown()
{
    Asura_Animation_Handler &xHandler = s_xHandler;
    xHandler.ReleaseAll();
    Asura_Hierarchy_System::Shutdown();
    Asura_AnimTable_System::Shutdown();
}

void Asura_Animation_System::Reset()
{
    s_xHandler.ReleaseAll();
    Asura_Hierarchy_System::Reset();
    Asura_AnimTable_System::Reset();
}

Asura_Animation::Asura_Animation(const char *szSkinName)
    : Skin(0), m_uSoundFrameStamp(0), m_xRootControllerGroup(0x3580E2, 0x20001, 0x4000), m_uNumTimerUpdates(0)
{
    m_xBSCentre = Asura_Maths::ZeroVector3;
    m_fBSRadius = -1.0f;
    m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    m_xPrimaryWrapper.m_pxAnimation = this;
    m_xRootControllerGroup.m_pxAsuraAnimation = this;
    g_szPreHashNameTemp = szSkinName;
    SetSkin(Asura_GetHashID(szSkinName), false);
    g_szPreHashNameTemp = 0;
    Initialise();
}

Asura_Animation::Asura_Animation(unsigned int uHashSkin)
    : Skin(0), m_uSoundFrameStamp(0), m_xRootControllerGroup(0x3580E2, 0x20001, 0x4000), m_uNumTimerUpdates(0)
{
    m_xBSCentre = Asura_Maths::ZeroVector3;
    m_fBSRadius = -1.0f;
    m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    m_xPrimaryWrapper.m_pxAnimation = this;
    m_xRootControllerGroup.m_pxAsuraAnimation = this;
    SetSkin(uHashSkin, false);
    Initialise();
}

Asura_Animation::Asura_Animation(const Asura_Animation *pxAnim)
    : Skin(0), m_uSoundFrameStamp(0), m_xRootControllerGroup(0x3580E2, 0x20001, 0x4000), m_uNumTimerUpdates(0)
{
    m_xBSCentre = Asura_Maths::ZeroVector3;
    m_fBSRadius = -1.0f;
    m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    m_xPrimaryWrapper.m_pxAnimation = this;
    m_xRootControllerGroup.m_pxAsuraAnimation = this;
    const char *szSkinName = pxAnim->Skin ? pxAnim->Skin->Name.Buffer : 0;
    g_szPreHashNameTemp = szSkinName;
    SetSkin(Asura_GetHashID(szSkinName), false);
    g_szPreHashNameTemp = 0;
    Initialise();
    Asura_Animation::Copy(pxAnim, false, false, true);
}

// Copies another animation's skin (optional), timers, colour, texture anim, position, flags, controllers and tween
// store, plus (optional) clones of its attachments.
void Asura_Animation::Copy(const Asura_Animation *pxSrcAnim, bool bCopySkin, bool bCopyOneShotAnims,
                           bool bCopyAttachments)
{
    while (m_pxFirstAttachment)
        m_pxFirstAttachment->UnlinkAttachment(true);
    if (Skin != pxSrcAnim->Skin && bCopySkin) {
        g_szPreHashNameTemp = pxSrcAnim->Skin->Name.Buffer;
        SetSkin(Asura_GetHashID(g_szPreHashNameTemp), false);
        g_szPreHashNameTemp = 0;
    }
    FrameNumberStamp = pxSrcAnim->FrameNumberStamp;
    m_xRGBA = pxSrcAnim->m_xRGBA;
    m_iAnimTexID = pxSrcAnim->m_iAnimTexID;
    m_xTextureAnimController = pxSrcAnim->m_xTextureAnimController;
    m_xPosition = pxSrcAnim->m_xPosition;
    m_xOrient = pxSrcAnim->m_xOrient;
    m_usAllBitFlags = pxSrcAnim->m_usAllBitFlags;
    m_pPaletteOverride = pxSrcAnim->m_pPaletteOverride;
    m_pfnPaletteDeallocateCallback = pxSrcAnim->m_pfnPaletteDeallocateCallback;
    m_uNumTimerUpdates = pxSrcAnim->m_uNumTimerUpdates;
    m_uFrameOfLastBoneUpdate = pxSrcAnim->m_uFrameOfLastBoneUpdate;
    m_uFrameOfLastBoundingBoxUpdate = pxSrcAnim->m_uFrameOfLastBoundingBoxUpdate;
    m_xRootControllerGroup.DestroyAllChildControllers();
    pxSrcAnim->m_xRootControllerGroup.Duplicate(this);
    m_xRootControllerGroup.CloneTweenStore(pxSrcAnim->m_xRootControllerGroup);
    if (bCopyAttachments) {
        Asura_AnimationAttachment *pxAttachment = pxSrcAnim->m_pxFirstAttachment;
        if (pxAttachment) {
            pxAttachment = pxAttachment->Clone(this);
            m_pxFirstAttachment = pxAttachment;
            do {
                pxAttachment->m_uDeleteWhenUnlinked = true;
                pxAttachment->m_uDeleteAttachedObjectWithParent = true;
                pxAttachment = pxAttachment->m_pxNextAttachment;
            } while (pxAttachment);
        }
    }
}

// Resets timers, attachments, colour, palette, position, ground and lighting info. Full module test is staggered
// over eight frames.
void Asura_Animation::Initialise()
{
    static unsigned int u;
    FrameNumberStamp = 0xFFFFFFFF;
    m_pxFirstAttachment = 0;
    m_uNumTimerUpdates = 0;
    m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    TimersUpdatedBeforeRender = false;
    ParentEntityGuid = 999;
    m_bPosable = false;
    m_xRGBA.m_fA = 1.0f;
    m_iAnimTexID = -1;
    m_pPaletteOverride = 0;
    m_pfnPaletteDeallocateCallback = 0;
    m_ausIntersectingModules[0] = 0xFFFF;
    m_uNextFrameForFullTest = Asura_Timers::GetFrameNumber() + u++;
    u &= 7;
    m_pxParent = 0;
    m_xPosition.x = m_xPosition.y = m_xPosition.z = 0.0f;
    m_xOrient = Asura_Maths::IdentityQuat;
    m_sGroundMaterialID = -1;
    m_usAllBitFlags = 0;
    m_pxLightingSolution = 0;
    if (s_pfnProjectInitialiseCallback)
        s_pfnProjectInitialiseCallback(this);
}

// Unlinks from the parent, deletes the lighting, tells each attachment its parent is going and unlinks it, then
// releases the palette override.
Asura_Animation::~Asura_Animation()
{
    if (m_pxParent)
        m_pxParent->UnlinkAnimation(this);
    delete m_pxLightingSolution;
    while (m_pxFirstAttachment) {
        m_pxFirstAttachment->OnParentDeletion();
        m_pxFirstAttachment->UnlinkAttachment();
    }
    if (m_pPaletteOverride && m_pfnPaletteDeallocateCallback)
        m_pfnPaletteDeallocateCallback(&m_pPaletteOverride);
}

void Asura_Animation::SetSkin(const char *pcSkinName)
{
    g_szPreHashNameTemp = pcSkinName;
    SetSkin(Asura_GetHashID(pcSkinName), false);
    g_szPreHashNameTemp = 0;
}

// Sets the skin by hash (0 = none). Attachments on marker points move to the new skin's marker of the same name.
void Asura_Animation::SetSkin(unsigned int uHash, bool)
{
    if (!uHash) {
        Skin = 0;
        return;
    }
    Asura_Hierarchy_Skin *pxOldSkin = Skin;
    Skin = Asura_Animation_System::s_xHandler.GetSkinByHash(uHash);
    if (pxOldSkin && Skin) {
        for (Asura_AnimationAttachment *pxCurrentAttachment = m_pxFirstAttachment; pxCurrentAttachment;
             pxCurrentAttachment = pxCurrentAttachment->m_pxNextAttachment) {
            if (pxCurrentAttachment->m_iMarkerPointIndex >= 0) {
                unsigned int uMarkerHash = pxOldSkin->GetMarkerPointHashID(pxCurrentAttachment->m_iMarkerPointIndex);
                int iNewMarkerIndex = -1;
                if (Skin->GetMarkerPointIndex(uMarkerHash, iNewMarkerIndex))
                    pxCurrentAttachment->m_iMarkerPointIndex = iNewMarkerIndex;
            }
        }
    }
    m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
}

// Adds an active controller animation's flags for the last frame to the running total.
bool Asura_Animation::GetFlagsForLastFrame_Traverse(unsigned int, Asura_AnimationController_Animation *const *ppxData,
                                                    void *pvCulmulativeFlags)
{
    Asura_AnimationController_Animation *pxAnimation = !ppxData ? 0 : *ppxData;
    if (pxAnimation && pxAnimation->IsActive())
        *(int *)pvCulmulativeFlags |= pxAnimation->GetFlagsForLastFrame();
    return true;
}

// Flags of every active controller animation for the last frame; none while the root group is inactive.
int Asura_Animation::GetFlagsForAllAnimsLastFrame() const
{
    if (m_xRootControllerGroup.IsActive()) {
        int iCulmulativeFlags = 0;
        void *pvCulmulativeFlags = &iCulmulativeFlags;
        m_xControllerAnimationContainer.Traverse(GetFlagsForLastFrame_Traverse, pvCulmulativeFlags);
        return iCulmulativeFlags;
    }
    return 0;
}

// Updates timers and renders in the order the animation asks for, then plays the last frame's sounds (once a frame).
void Asura_Animation::Update(const Asura_Vector_3 &p, const Asura_Matrix_3x3 &o, float time, unsigned int uRenderFlags)
{
    UpdateStoredPosition(p);
    m_xOrient.FromMatrix(o);
    if (TimersUpdatedBeforeRender) {
        UpdateTimers(time, false);
        Render(p, o, uRenderFlags);
    } else {
        Render(p, o, uRenderFlags);
        UpdateTimers(time, false);
    }
    if (m_uSoundFrameStamp != Asura_Timers::s_uFrameNumber) {
        if (!(uRenderFlags & 0x80000000))
            PlaySoundsForLastFrame();
        m_uSoundFrameStamp = Asura_Timers::s_uFrameNumber;
    }
}

inline void Asura_Animation::ResetDynamicLighting()
{
    if (m_pxLightingSolution)
        m_pxLightingSolution->m_bDynamicValid = false;
}

// Renders the hierarchy and then every attachment.
void Asura_Animation::Render(const Asura_Vector_3 &p, const Asura_Matrix_3x3 &o,
                             unsigned int uRenderFlags)
{
    if (m_pxLightingSolution)
        ResetDynamicLighting();
    UpdateStoredPosition(p);
    m_xOrient.FromMatrix(o);
    if (m_bNeverHasShadow)
        uRenderFlags |= 0x40000000;
    if (m_bNeverUseFrustumTest)
        uRenderFlags |= 0x10000000;
    Asura_Hierarchy_System::RenderAnimation(this, p, o, uRenderFlags);
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->m_pxNextAttachment) {
        uRenderFlags &= ~0x8000000;
        pxAttachment->Render(uRenderFlags);
    }
}

void Asura_Animation::RenderShadow(const Asura_Vector_3 &, const Asura_Matrix_3x3 &, unsigned int)
{
}

// Plays an active controller animation's sounds for the last frame.
void Asura_Animation::PlaySoundsForLastFrame_Traverse(unsigned int, Asura_AnimationController_Animation *const *ppxData)
{
    Asura_AnimationController_Animation *pxControllerAnimation = !ppxData ? 0 : *ppxData;
    if (pxControllerAnimation && pxControllerAnimation->IsActive())
        pxControllerAnimation->PlaySoundsForLastFrame();
}

// Plays an animation sound at a position. Sound definition comes from the skin, an attached animation or the
// animation itself; its sound event is played too.
void Asura_Animation::PlaySound(int iSoundID, const Asura_Hierarchy_Anim &xAnimation, const Asura_Vector_3 &xPosition) const
{
    const Asura_Hierarchy_Sound *pxSoundProp = GetSoundPropertiesFromAnimSoundID(iSoundID);
    if (!pxSoundProp)
        pxSoundProp = xAnimation.GetSoundPropertiesFromAnimSoundID(iSoundID);
    if (pxSoundProp) {
        if (pxSoundProp->m_uSoundEvent) {
            const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(pxSoundProp->m_uSoundEvent);
            if (pxEvent && !pxEvent->IsEndlessPlayback())
                Asura_Sound_Event_System::PlayEvent(pxEvent, 0, &xPosition, 1.0f);
        }
        Asura_Sound_ID eSound = Asura_Sound_System::GetSoundIDFromHash(pxSoundProp->m_uSoundHash);
        if (eSound) {
            unsigned int uCameraIndex = Asura_Camera::s_uCameraIndex;
            Asura_Sound_System::PlayOneShotSound(eSound, &xPosition, pxSoundProp->m_fOuterRadius, pxSoundProp->m_fInnerRadius,
                                                 pxSoundProp->m_fVolume, pxSoundProp->m_fPitch);
            Asura_Camera::SetCameraIndex(uCameraIndex);
        }
    }
}

// Plays the last frame's sounds of every active controller animation, then of every attached animation.
void Asura_Animation::PlaySoundsForLastFrame() const
{
    if (Skin && m_xRootControllerGroup.IsActive())
        m_xControllerAnimationContainer.Traverse(PlaySoundsForLastFrame_Traverse);
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->m_pxNextAttachment) {
        Asura_Animation *pxAnim = pxAttachment->GetAttachedAnimation();
        if (pxAnim)
            pxAnim->PlaySoundsForLastFrame();
    }
}

// Advances the texture anim and root controller group once a frame (or always if asked), then updates each
// attachment, unlinking any that ask to be deleted. Time step -1 = game time slice.
void Asura_Animation::UpdateTimers(float time, bool bIgnoreTimerFrameStamp)
{
    if (time == -1.0f)
        time = Asura_Timers::s_fGameTime;
    if (bIgnoreTimerFrameStamp || FrameNumberStamp != Asura_Timers::s_uFrameNumber) {
        FrameNumberStamp = Asura_Timers::s_uFrameNumber;
        m_xTextureAnimController.UpdateTimer(time);
        if (m_xRootControllerGroup.IsActive()) {
            m_xRootControllerGroup.UpdateTimers(time, bIgnoreTimerFrameStamp);
            m_uNumTimerUpdates++;
        }
    }
    Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment;
    while (pxAttachment) {
        Asura_AnimationAttachment *pxNextAttachment = pxAttachment->m_pxNextAttachment;
        pxAttachment->Update(time, bIgnoreTimerFrameStamp);
        if (pxAttachment->NeedsDeleting())
            pxAttachment->UnlinkAttachment(true);
        pxAttachment = pxNextAttachment;
    }
}

// Marker point pos / orientation in skin space, moved through its bone (from the tween store, chained up through the
// parents unless the store is already in world space) and into world space if asked. Bone data is brought up to date
// first if the tween store has no valid positions.
bool Asura_Animation::GetMarkerLocation(int iMarkerIndex, Asura_Vector_3 *pxOutputPosition,
                                        Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace) const
{
    if (!Skin)
        return false;
    if (iMarkerIndex < 0 || iMarkerIndex >= Skin->NumberOfMarkerPoints)
        return false;
    const Asura_Hierarchy_Marker_Point *pxMarker = &Skin->MarkerPoint[iMarkerIndex];
    Asura_Hierarchy_Tween *tweenStorage = const_cast<Asura_Animation *>(this)->GetTweenStore();
    if (!tweenStorage->m_bPositionDataValid) {
        Asura_Matrix_3x3 xOri;
        m_xOrient.ToMatrix(xOri);
        const_cast<Asura_Animation *>(this)->UpdateBoundingBox(m_xPosition, xOri);
        const_cast<Asura_Animation *>(this)->UpdateBoneData(1, Skin->NumberOfBones - 1);
        tweenStorage->m_bPositionDataValid = true;
        tweenStorage->m_bPositionDataInWorldspace = false;
    }
    Asura_Vector_3 xPosition = pxMarker->Position;
    Asura_Quat xQuat(pxMarker->Matrix);
    int iBoneIndex = pxMarker->BoneIndex;
    if (iBoneIndex != -1 && iBoneIndex < (int)tweenStorage->m_uNumberOfBones) {
        if (tweenStorage->m_bPositionDataInWorldspace) {
            const Asura_Hierarchy_TweenStore_BoneData &xBoneData = tweenStorage->GetBoneData(iBoneIndex);
            Asura_Vector_3 xBonePos;
            Asura_Quat xBoneQuat;
            xBoneData.GetPosition(xBonePos);
            xBoneData.GetOrientation(xBoneQuat);
            xBoneQuat.RotateVector(xPosition, xPosition);
            xPosition += xBonePos;
            xQuat = xBoneQuat * xQuat;
        } else {
            while (iBoneIndex >= 0) {
                const Asura_Hierarchy_TweenStore_BoneData &xBoneData = tweenStorage->GetBoneData(iBoneIndex);
                Asura_Vector_3 xBonePos;
                Asura_Quat xBoneQuat;
                xBoneData.GetPosition(xBonePos);
                xBoneData.GetOrientation(xBoneQuat);
                xBoneQuat.RotateVector(xPosition, xPosition);
                xPosition += xBonePos;
                xQuat = xBoneQuat * xQuat;
                if (!iBoneIndex)
                    break;
                iBoneIndex = Skin->ParentBone[iBoneIndex];
            }
        }
    }
    if (bWorldSpace && (!tweenStorage->m_bPositionDataInWorldspace || pxMarker->BoneIndex == -1)) {
        m_xOrient.RotateVector(xPosition, xPosition);
        xPosition += m_xPosition;
        xQuat = m_xOrient * xQuat;
    }
    if (pxOutputPosition)
        *pxOutputPosition = xPosition;
    if (pxOutputMatrix)
        xQuat.ToMatrix(*pxOutputMatrix);
    return true;
}

bool Asura_Animation::GetMarkerLocation(const char *pcMarkerName, Asura_Vector_3 *pxOutputPosition,
                                        Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace, int iAttachID) const
{
    return GetMarkerLocationFromHash(Asura_GetHashID(pcMarkerName), pxOutputPosition, pxOutputMatrix, bWorldSpace,
                                     iAttachID);
}

// Looks the marker up in this skin (unless an attachment is named), else in the attached animations, combining an
// attached animation's marker with the attachment's place on this one.
bool Asura_Animation::GetMarkerLocationFromHash(unsigned int uMarkerHash, Asura_Vector_3 *pxOutputPosition,
                                                Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace,
                                                int iAttachID) const
{
    if (!Skin)
        return false;
    int iIndex = -1;
    if (iAttachID == -1 && Skin->GetMarkerPointIndex(uMarkerHash, iIndex))
        return GetMarkerLocation(iIndex, pxOutputPosition, pxOutputMatrix, bWorldSpace);
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->m_pxNextAttachment) {
        if (iAttachID == -1 || iAttachID == pxAttachment->GetID()) {
            Asura_Animation *pxChildAnimation = pxAttachment->GetAttachedAnimation();
            if (pxChildAnimation) {
                Asura_Matrix_3x3 xMarkerMat;
                Asura_Vector_3 xMarkerPos;
                if (pxChildAnimation->GetMarkerLocationFromHash(uMarkerHash, &xMarkerPos, &xMarkerMat, false, -1)) {
                    Asura_Matrix_3x3 xParentMarkerMat;
                    Asura_Vector_3 xParentMarkerPos;
                    if (pxAttachment->GetParentRelativePosition(&xParentMarkerPos, &xParentMarkerMat)) {
                        if (pxOutputPosition)
                            *pxOutputPosition = xMarkerPos * xParentMarkerMat + xParentMarkerPos;
                        if (pxOutputMatrix)
                            *pxOutputMatrix = xParentMarkerMat * xMarkerMat;
                        if (bWorldSpace) {
                            if (pxOutputPosition) {
                                m_xOrient.RotateVector(*pxOutputPosition, *pxOutputPosition);
                                *pxOutputPosition += m_xPosition;
                            }
                            if (pxOutputMatrix) {
                                Asura_Matrix_3x3 xOri;
                                m_xOrient.ToMatrix(xOri);
                                *pxOutputMatrix = xOri * *pxOutputMatrix;
                            }
                        }
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

// Bone pos / orientation from the tween store, chained up through the parents when the store isn't in world space,
// then moved into or out of world space as asked.
bool Asura_Animation::GetBoneLocation(int iBoneIndex, Asura_Vector_3 *pxOutputPosition,
                                      Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace) const
{
    if (!Skin)
        return false;
    if (iBoneIndex < 0 || iBoneIndex >= Skin->NumberOfBones)
        return false;
    const Asura_Hierarchy_Tween *tweenStorage = &m_xRootControllerGroup.m_xTweenStore;
    if (!tweenStorage->m_bPositionDataValid)
        return false;
    Asura_Vector_3 xPosition;
    Asura_Quat xQuat;
    tweenStorage->m_pxBoneData[iBoneIndex].GetPosition(xPosition);
    tweenStorage->m_pxBoneData[iBoneIndex].GetOrientation(xQuat);
    if (!tweenStorage->m_bPositionDataInWorldspace) {
        while (iBoneIndex > 0) {
            iBoneIndex = Skin->ParentBone[iBoneIndex];
            Asura_Vector_3 xBonePos;
            Asura_Quat xBoneQuat;
            tweenStorage->m_pxBoneData[iBoneIndex].GetPosition(xBonePos);
            tweenStorage->m_pxBoneData[iBoneIndex].GetOrientation(xBoneQuat);
            xBoneQuat.RotateVector(xPosition, xPosition);
            xPosition += xBonePos;
            xQuat = xBoneQuat * xQuat;
        }
    }
    if (pxOutputPosition)
        *pxOutputPosition = xPosition;
    if (pxOutputMatrix)
        xQuat.ToMatrix(*pxOutputMatrix);
    if (bWorldSpace && !tweenStorage->m_bPositionDataInWorldspace) {
        if (pxOutputPosition) {
            m_xOrient.RotateVector(*pxOutputPosition, *pxOutputPosition);
            *pxOutputPosition += m_xPosition;
        }
        if (pxOutputMatrix) {
            Asura_Matrix_3x3 xOri;
            m_xOrient.ToMatrix(xOri);
            *pxOutputMatrix = xOri * *pxOutputMatrix;
        }
    } else if (!bWorldSpace && tweenStorage->m_bPositionDataInWorldspace) {
        if (pxOutputPosition) {
            *pxOutputPosition -= m_xPosition;
            Asura_Matrix_3x3 xTrans;
            m_xOrient.ToMatrix(xTrans);
            xTrans.Transpose();
            *pxOutputPosition = *pxOutputPosition * xTrans;
        }
        if (pxOutputMatrix) {
            Asura_Matrix_3x3 xOri;
            m_xOrient.ToMatrix(xOri);
            xOri.Transpose();
            *pxOutputMatrix = xOri * *pxOutputMatrix;
        }
    }
    return true;
}

bool Asura_Animation::LinkAnimation(Asura_Animation *pxChildAnimation, const char *pcMarkerName, bool bDeleteWithParent,
                                    int iID)
{
    if (!pcMarkerName)
        return false;
    return LinkAnimation(pxChildAnimation, Asura_GetHashID(pcMarkerName), bDeleteWithParent, iID);
}

// Attaches another animation at a marker through a new animation attachment.
bool Asura_Animation::LinkAnimation(Asura_Animation *pxChildAnimation, unsigned int uMarkerHash, bool bDeleteWithParent,
                                    int iID)
{
    if (pxChildAnimation) {
        Asura_AnimationAttachment *pxAttachment =
            new Asura_AnimationAttachment_Animation(pxChildAnimation, bDeleteWithParent);
        pxAttachment->SetID(iID);
        return pxAttachment->LinkAttachment(this, uMarkerHash, true);
    }
    return false;
}

// First sound with this ID in the skin, else in the attached animations.
const Asura_Hierarchy_Sound *Asura_Animation::GetSoundPropertiesFromAnimSoundID(int iAnimSoundID) const
{
    const Asura_Hierarchy_Sound *pxSoundProp = 0;
    if (Skin)
        pxSoundProp = Skin->GetSoundPropertiesFromAnimSoundID(iAnimSoundID);
    if (!pxSoundProp) {
        for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment && !pxSoundProp;
             pxAttachment = pxAttachment->m_pxNextAttachment) {
            Asura_Animation *pxAnimation = pxAttachment->GetAttachedAnimation();
            if (pxAnimation)
                pxSoundProp = pxAnimation->GetSoundPropertiesFromAnimSoundID(iAnimSoundID);
        }
    }
    return pxSoundProp;
}

// Attaches another animation at an object-space position and orientation, held relative to a bone.
bool Asura_Animation::LinkAnimation_BoneRelativeObjectSpace(Asura_Animation *pxChildAnimation,
                                                            const Asura_Vector_3 &xObjectSpacePos,
                                                            const Asura_Quat &xObjectSpaceOri, int iBoneID,
                                                            bool bDeleteWithParent, int iID)
{
    Asura_Vector_3 xBoneSpacePosition;
    Asura_Quat xBoneSpaceOri;
    if (!GetBoneRelativePositionAndOrientation(xObjectSpacePos, xObjectSpaceOri, iBoneID, xBoneSpacePosition,
                                               xBoneSpaceOri))
        return false;
    if (pxChildAnimation) {
        Asura_AnimationAttachment *pxAttachment =
            new Asura_AnimationAttachment_BoneRelativeAnimation(pxChildAnimation, bDeleteWithParent, false);
        pxAttachment->SetID(iID);
        return pxAttachment->LinkAttachment_BoneRelative(this, xBoneSpacePosition, xBoneSpaceOri, iBoneID, true);
    }
    return false;
}

// Finds the attachment holding this animation, here or further down, and unlinks it.
bool Asura_Animation::UnlinkAnimation(Asura_Animation *pxChildAnimation)
{
    if (!pxChildAnimation)
        return false;
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->m_pxNextAttachment) {
        Asura_Animation *pxAttachedAnim = pxAttachment->GetAttachedAnimation();
        if (pxAttachedAnim) {
            if (pxAttachedAnim == pxChildAnimation) {
                pxAttachment->UnlinkAttachment();
                return true;
            }
            if (pxAttachedAnim->UnlinkAnimation(pxChildAnimation))
                return true;
        }
    }
    return false;
}

static Asura_Vector_3 g_xBonePositionWorkspace[45];
static Asura_Matrix_3x3 g_xBoneOrientationWorkspace[45];

// Fills the bone workspaces from a tween store. World-space store: copied; otherwise each bone is chained onto its
// parent (root onto the given pos and orientation).
void Asura_Animation::UpdateBoneWorkspace(const Asura_Hierarchy_Tween &xTweenStore, const Asura_Vector_3 &xPosition,
                                          const Asura_Matrix_3x3 &xOrientation) const
{
    for (int i = 0; i < Skin->NumberOfBones; i++) {
        const Asura_Hierarchy_TweenStore_BoneData &xBoneData = const_cast<Asura_Hierarchy_Tween &>(xTweenStore).GetBoneData(i);
        if (xTweenStore.m_bPositionDataInWorldspace) {
            xBoneData.GetPosition(g_xBonePositionWorkspace[i]);
            xBoneData.GetOrientation(g_xBoneOrientationWorkspace[i]);
        } else {
            Asura_Vector_3 xBonePos;
            Asura_Matrix_3x3 xBoneMat;
            xBoneData.GetPosition(xBonePos);
            xBoneData.GetOrientation(xBoneMat);
            if (i == 0) {
                g_xBonePositionWorkspace[0] = xBonePos * xOrientation + xPosition;
                g_xBoneOrientationWorkspace[0] = xOrientation * xBoneMat;
            } else {
                int iParentIndex = Skin->ParentBone[i];
                g_xBonePositionWorkspace[i] =
                    xBonePos * g_xBoneOrientationWorkspace[iParentIndex] + g_xBonePositionWorkspace[iParentIndex];
                g_xBoneOrientationWorkspace[i] = g_xBoneOrientationWorkspace[iParentIndex] * xBoneMat;
            }
        }
    }
}

// LOS test against the animation. No valid bone positions: only a rough sphere around the position. Otherwise the
// bounding sphere, then each bone's collision mesh or section box (unless the input asks for sphere only), then every
// attachment that can be tested.
bool Asura_Animation::LOSTest(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                              const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const
{
    if (!Skin)
        return false;
    if (!Skin->m_pxSectionBoundingBoxData)
        return false;
    float fDistance;
    const Asura_Hierarchy_Tween &xTweenStore = m_xRootControllerGroup.m_xTweenStore;
    if (!xTweenStore.m_bPositionDataValid) {
        Asura_Vector_3 xTestPosition = xPosition;
        if (Skin->m_pxSectionBoundingBoxData[0].m_uValid)
            xTestPosition.y -= Skin->m_pxSectionBoundingBoxData[0].m_xBB.MaxY - Skin->m_pxSectionBoundingBoxData[0].m_xBB.MinY;
        else
            xTestPosition.y -= Skin->GetBoundingRadius();
        if (Asura_Maths::RayIntersectsSphere(pxInput->m_xOrigin, pxInput->m_xDirection, xTestPosition,
                                             Skin->GetBoundingRadius(), &fDistance, false) &&
            fDistance < pxOutput->m_fDistanceToIntersection) {
            pxOutput->m_iHitBoneID = -1;
            pxOutput->m_iHitAttachmentID = -1;
            Asura_Vector_3 xSphereHitPosition = pxInput->m_xOrigin + pxInput->m_xDirection * fDistance;
            pxOutput->m_xNormal = xSphereHitPosition - xTestPosition;
            pxOutput->m_xNormal.Normalise();
            pxOutput->m_fDistanceToIntersection = fDistance;
            pxOutput->m_usPolyFlags = 0;
            pxOutput->m_sMaterialID = -1;
            return true;
        }
        return false;
    }
    bool bLOSHit = false;
    if (Asura_Maths::RayIntersectsSphere(pxInput->m_xOrigin, pxInput->m_xDirection, m_xBSCentre, m_fBSRadius,
                                         &fDistance, false)) {
        if (pxInput->m_bBoundingSphereOnly) {
            if (fDistance < pxOutput->m_fDistanceToIntersection) {
                pxOutput->m_iHitBoneID = -1;
                pxOutput->m_iHitAttachmentID = -1;
                Asura_Vector_3 xSphereHitPosition = pxInput->m_xOrigin + pxInput->m_xDirection * fDistance;
                pxOutput->m_xNormal = xSphereHitPosition - m_xBSCentre;
                pxOutput->m_xNormal.Normalise();
                pxOutput->m_fDistanceToIntersection = fDistance;
                bLOSHit = true;
                pxOutput->m_usPolyFlags = 0;
                pxOutput->m_sMaterialID = -1;
            }
        } else {
            UpdateBoneWorkspace(xTweenStore, xPosition, xOrient);
            for (int i = 0; i < Skin->NumberOfBones; i++) {
                if (Skin->m_pxSectionBoundingBoxData[i].m_uIgnoreForLOS)
                    continue;
                Asura_CollisionMesh *pxMesh;
                if (Skin->SectionData && (pxMesh = Skin->SectionData[i].m_pxCollisionMesh) != 0) {
                    if (pxMesh->LOSTest(g_xBonePositionWorkspace[i], g_xBoneOrientationWorkspace[i], pxInput,
                                        pxOutput)) {
                        pxOutput->m_iHitBoneID = i;
                        bLOSHit = true;
                        pxOutput->m_iHitAttachmentID = -1;
                    }
                } else if (Skin->m_pxSectionBoundingBoxData[i].m_uValid) {
                    bool bIntersects;
                    bool bStartedInside;
                    float fTempDist;
                    Asura_Vector_3 xAlpha = pxInput->m_xOrigin;
                    Asura_Vector_3 xBeta = pxInput->m_xDirection;
                    Asura_Vector_3 xTempNormal;
                    xAlpha -= g_xBonePositionWorkspace[i];
                    Asura_Matrix_3x3 xMat = g_xBoneOrientationWorkspace[i];
                    xMat.Transpose();
                    xAlpha = xAlpha * xMat;
                    xBeta = xBeta * xMat;
                    if (pxInput->m_bUseBoneScale) {
                        Asura_Bounding_Box xBoundingBox = Skin->m_pxSectionBoundingBoxData[i].m_xBB;
                        xBoundingBox.MinX *= pxInput->m_xBoneScale.x;
                        xBoundingBox.MinY *= pxInput->m_xBoneScale.y;
                        xBoundingBox.MinZ *= pxInput->m_xBoneScale.z;
                        xBoundingBox.MaxX *= pxInput->m_xBoneScale.x;
                        xBoundingBox.MaxY *= pxInput->m_xBoneScale.y;
                        xBoundingBox.MaxZ *= pxInput->m_xBoneScale.z;
                        bIntersects = Asura_Maths::RayIntersectsBoundingBox(xAlpha, xBeta, xBoundingBox, &fTempDist, 0,
                                                                            &bStartedInside, &xTempNormal);
                    } else {
                        bIntersects = Asura_Maths::RayIntersectsBoundingBox(
                            xAlpha, xBeta, Skin->m_pxSectionBoundingBoxData[i].m_xBB, &fTempDist, 0, &bStartedInside,
                            &xTempNormal);
                    }
                    if (bIntersects && fTempDist < pxOutput->m_fDistanceToIntersection) {
                        pxOutput->m_iHitBoneID = i;
                        bLOSHit = true;
                        pxOutput->m_iHitAttachmentID = -1;
                        pxOutput->m_fDistanceToIntersection = fTempDist;
                        pxOutput->m_xNormal = xTempNormal * g_xBoneOrientationWorkspace[i];
                        pxOutput->m_sMaterialID = -1;
                        pxOutput->m_usPolyFlags = 0;
                        pxOutput->m_bStartedInside = bStartedInside;
                    }
                }
            }
        }
    }
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->GetNextAttachment()) {
        Asura_Matrix_3x3 xMarkerOrientation;
        Asura_Vector_3 xMarkerPosition;
        if (pxAttachment->m_uCanBeTestedForLOS && pxAttachment->GetPosition(&xMarkerPosition, &xMarkerOrientation)) {
            Asura_Vector_3 xWorldPosition = xMarkerPosition * xOrient + xPosition;
            Asura_Matrix_3x3 xWorldOrientation = xOrient * xMarkerOrientation;
            bool bHitAttachment = pxAttachment->LOSTest(xWorldPosition, xWorldOrientation, pxInput, pxOutput);
            if (bHitAttachment) {
                pxOutput->m_iHitBoneID = pxAttachment->GetBoneID();
                if (pxOutput->m_iHitAttachmentID == -1)
                    pxOutput->m_iHitAttachmentID = pxAttachment->GetID();
                bLOSHit = true;
            }
        }
    }
    return bLOSHit;
}

// The root bone's position in the tween store, when it holds valid positions.
bool Asura_Animation::GetOffsetFromCompassPoint(Asura_Vector_3 &xOffset) const
{
    if (!m_xRootControllerGroup.m_xTweenStore.m_bPositionDataValid)
        return false;
    m_xRootControllerGroup.m_xTweenStore.m_pxBoneData->GetPosition(xOffset);
    return true;
}

static Asura_Animation *g_pxCallbackAnim;
static bool g_bCallbackFoundVisModule;
static unsigned int g_uCallbackNumModulesFound;
static bool g_bCallbackInNonExteriorModule;

// Per-module callback for the bounding box. Records up to eight (interior modules replace exterior ones) and notes
// whether any is visible to the current camera.
void Asura_Animation::IntersectingModuleCallback(const unsigned int uIdx)
{
    if (Asura_Environment_System::s_pxCurrentEnvironment->Modules[uIdx].m_uModuleFlags & 2)
        return;
    bool bNonExterior = !Asura_Module_System::s_xHandler.IsExteriorModule(uIdx);
    if (bNonExterior && !g_bCallbackInNonExteriorModule) {
        g_bCallbackFoundVisModule = false;
        g_uCallbackNumModulesFound = 0;
        g_bCallbackInNonExteriorModule = true;
    }
    if (bNonExterior == g_bCallbackInNonExteriorModule) {
        if (!g_bCallbackFoundVisModule)
            g_bCallbackFoundVisModule =
                Asura_Module_System::s_xHandler.IsModuleVisible(uIdx, Asura_Camera::s_ucCameraIndexBitFlag);
        if (g_uCallbackNumModulesFound != 0xFFFFFFFF) {
            if (g_uCallbackNumModulesFound < 8)
                g_pxCallbackAnim->m_ausIntersectingModules[g_uCallbackNumModulesFound++] = uIdx;
            else
                g_uCallbackNumModulesFound = 0xFFFFFFFF;
        }
    }
}

// True if the animation is in a module the current camera can see. Modules touched by the bounding box are found
// again when it has moved and the next full-test frame has come; otherwise the recorded list is used.
bool Asura_Animation::IsInModuleVisibleToCurCam(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient) const
{
    if (!Skin)
        return false;
    bool bTestModules;
    if (m_ausIntersectingModules[0] == 0xFFFF)
        bTestModules = true;
    else if (xPos.ApproximatelyEquals(m_xCachedPos, 0.1f * 0.1f))
        bTestModules = false;
    else
        bTestModules = Asura_Timers::s_uFrameNumber >= m_uNextFrameForFullTest;
    if (bTestModules) {
        Asura_Animation *pxThis = const_cast<Asura_Animation *>(this);
        g_pxCallbackAnim = pxThis;
        g_bCallbackFoundVisModule = false;
        g_uCallbackNumModulesFound = 0;
        g_bCallbackInNonExteriorModule = false;
        Asura_Bounding_Box xBB;
        Asura_Bounding_Box xUnrotatedBB = m_xRootControllerGroup.m_xTweenStore.m_xBoundingBox;
        xBB.FromOBB(xUnrotatedBB, xOrient, false);
        xBB.Displace(xPos);
        if (Asura_Module_System::s_xHandler.NumberOfModules > 0)
            Asura_Module_System::s_xHandler.TestModuleTree(xBB, IntersectingModuleCallback);
        else
            return true;
        if (!g_uCallbackNumModulesFound || g_uCallbackNumModulesFound == 0xFFFFFFFF) {
            pxThis->m_ausIntersectingModules[0] = 0xFFFF;
        } else {
            if (g_uCallbackNumModulesFound < 8)
                pxThis->m_ausIntersectingModules[g_uCallbackNumModulesFound++] = 0xFFFF;
            pxThis->m_uNextFrameForFullTest = Asura_Timers::s_uFrameNumber + 8;
            pxThis->m_xCachedPos = xPos;
        }
        return g_bCallbackFoundVisModule;
    }
    for (unsigned int u = 0; u < 8; u++) {
        unsigned short usNext = m_ausIntersectingModules[u];
        if (usNext == 0xFFFF)
            break;
        if (Asura_Module_System::s_xHandler.IsModuleVisible(usNext, Asura_Camera::s_ucCameraIndexBitFlag))
            return true;
    }
    return false;
}

// Sets the alpha, and that of every attachment when asked.
void Asura_Animation::SetAlpha(const float fAlpha, bool bSetAttachments)
{
    m_xRGBA.m_fA = fAlpha;
    if (bSetAttachments) {
        for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
             pxAttachment = pxAttachment->GetNextAttachment())
            pxAttachment->SetAlpha(fAlpha, bSetAttachments);
    }
}

// Sets the colour, and that of every attachment when asked.
void Asura_Animation::SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments)
{
    m_xRGBA.m_fR = fR;
    m_xRGBA.m_fG = fG;
    m_xRGBA.m_fB = fB;
    if (bPropogateToAttachments) {
        for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
             pxAttachment = pxAttachment->GetNextAttachment())
            pxAttachment->SetRGB(fR, fG, fB, bPropogateToAttachments);
    }
}

// Updates every attachment's cached position from the tween store's bones (chained into skin space unless the store
// is already in world space).
void Asura_Animation::UpdateAttachmentLocations() const
{
    if (Skin && m_pxFirstAttachment) {
        const Asura_Hierarchy_Tween &xTweenStore = m_xRootControllerGroup.m_xTweenStore;
        if (xTweenStore.m_bPositionDataValid) {
            Asura_Hierarchy_Bone_RestFrame axBoneWorkspace[45];
            Asura_Hierarchy_Bone_RestFrame *pxBoneData = axBoneWorkspace;
            const Asura_Hierarchy_Bone_RestFrame *pxParent;
            if (xTweenStore.m_bPositionDataInWorldspace) {
                for (int i = 0; i < Skin->NumberOfBones; i++) {
                    const Asura_Hierarchy_TweenStore_BoneData &xBoneData =
                        const_cast<Asura_Hierarchy_Tween &>(xTweenStore).GetBoneData(i);
                    xBoneData.GetPosition(pxBoneData[i].Position);
                    xBoneData.GetOrientation(pxBoneData[i].Quat);
                }
            } else {
                for (int i = 0; i < Skin->NumberOfBones; i++) {
                    const Asura_Hierarchy_TweenStore_BoneData &xBoneData =
                        const_cast<Asura_Hierarchy_Tween &>(xTweenStore).GetBoneData(i);
                    if (!i) {
                        xBoneData.GetPosition(pxBoneData[i].Position);
                        xBoneData.GetOrientation(pxBoneData[i].Quat);
                    } else {
                        int iParentIndex = Skin->ParentBone[i];
                        pxParent = &axBoneWorkspace[iParentIndex];
                        Asura_Quat xQuat;
                        xBoneData.GetPosition(pxBoneData[i].Position);
                        xBoneData.GetOrientation(xQuat);
                        pxParent->Quat.RotateVector(pxBoneData[i].Position, pxBoneData[i].Position);
                        pxBoneData[i].Position += pxParent->Position;
                        pxBoneData[i].Quat = pxParent->Quat * xQuat;
                    }
                }
            }
            for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
                 pxAttachment = pxAttachment->GetNextAttachment())
                pxAttachment->UpdateCachedPosition(pxBoneData, Skin, xTweenStore.m_bPositionDataInWorldspace);
        }
    }
}

// Ground height under the animation (via the parent when attached). Found the first time by an LOS test down from
// just above the position, then kept until invalidated. Returns the ground's Y position.
float Asura_Animation::GetGroundYPosition(float *pfHeightAboveGround, float fMaxHeight) const
{
    if (m_pxParent)
        return m_pxParent->GetGroundYPosition(pfHeightAboveGround, fMaxHeight);
    if (!m_bHeightAboveGroundValid) {
        Asura_Vector_3 xDownwards(0.0f, 1.0f, 0.0f);
        Asura_LOS_InputData xInputData;
        xInputData.Initialise(m_xPosition, xDownwards, 999, 10000.0f);
        if (fMaxHeight)
            xInputData.m_fInitialMaximumRange = fMaxHeight;
        xInputData.m_xOrigin.y -= 0.1f;
        xInputData.m_fInitialMaximumRange += 0.1f;
        Asura_LOS_OutputData *pxOutputData = Asura_LOS::TestAgainstEnvironment(&xInputData);
        Asura_Animation *pxThis = const_cast<Asura_Animation *>(this);
        pxThis->m_fHeightAboveGround =
            (xInputData.m_xOrigin.y + pxOutputData->m_fDistanceToIntersection) - m_xPosition.y;
        pxThis->m_sGroundMaterialID = pxOutputData->m_sMaterialID;
        pxThis->m_bHeightAboveGroundValid = true;
    }
    if (pfHeightAboveGround)
        *pfHeightAboveGround = m_fHeightAboveGround;
    return m_xPosition.y + m_fHeightAboveGround;
}

// The material of the ground under the animation (through its parent when attached).
short Asura_Animation::GetGroundMaterialID() const
{
    if (m_pxParent)
        return m_pxParent->GetGroundMaterialID();
    GetGroundYPosition(0, 0.0f);
    return m_sGroundMaterialID;
}

// Lighting setup for rendering. Attached: the parent's. Self-lit: own colour as the ambient term. Otherwise a lighting
// solution sampled at the skin's centre, moved with the root bone.
void Asura_Animation::UpdateLighting(unsigned int uRenderFlags) const
{
    if (m_pxParent) {
        m_pxParent->UpdateLighting(uRenderFlags);
    } else if (uRenderFlags & 0x4000000) {
        Asura_GI_Solution::s_xSHForCurrentRender.Zero();
        Asura_GI_Solution::s_xSHForCurrentRender.m_afRedCoefficients[0] = m_xRGBA.m_fR;
        Asura_GI_Solution::s_xSHForCurrentRender.m_afGreenCoefficients[0] = m_xRGBA.m_fG;
        Asura_GI_Solution::s_xSHForCurrentRender.m_afBlueCoefficients[0] = m_xRGBA.m_fB;
    } else if (Skin && m_xRootControllerGroup.m_xTweenStore.m_bPositionDataValid) {
        Asura_Vector_3 xLightingPos = Skin->m_xBB.CalculateCentre();
        Asura_Vector_3 xBone0Pos;
        m_xRootControllerGroup.m_xTweenStore.m_pxBoneData->GetPosition(xBone0Pos);
        if (m_xRootControllerGroup.m_xTweenStore.m_bPositionDataInWorldspace) {
            xLightingPos += xBone0Pos;
        } else {
            m_xOrient.RotateVector(xBone0Pos, xBone0Pos);
            xBone0Pos += m_xPosition;
            xLightingPos += xBone0Pos;
        }
        xLightingPos -= Skin->BoneRestPosition[0];
        bool bJustLightOnce = m_bJustLightOnce;
        bool bSetPosition;
        if (m_pxLightingSolution) {
            bSetPosition = !bJustLightOnce;
        } else {
            const_cast<Asura_Animation *>(this)->m_pxLightingSolution = new Asura_Lighting_Solution(true, !bJustLightOnce);
            bSetPosition = true;
        }
        if (bSetPosition)
            m_pxLightingSolution->SetPosition(xLightingPos);
        m_pxLightingSolution->RecalculateLighting(true, !bJustLightOnce);
    }
}

// Object-space pos / orientation -> relative to a bone (bone pos from the tween store, chained up through the parents
// unless the store is in world space).
bool Asura_Animation::GetBoneRelativePositionAndOrientation(const Asura_Vector_3 &xObjectSpacePos,
                                                            const Asura_Quat &xObjectSpaceOri, int iBoneID,
                                                            Asura_Vector_3 &xBoneRelativePos,
                                                            Asura_Quat &xBoneRelativeOri) const
{
    const Asura_Hierarchy_Skin *pxSkin = Skin;
    if (pxSkin) {
        if (iBoneID < 0 || iBoneID >= pxSkin->NumberOfBones)
            return false;
    } else {
        return false;
    }
    const Asura_Hierarchy_Tween *pxTweenStore = &m_xRootControllerGroup.m_xTweenStore;
    if (!pxTweenStore || !pxTweenStore->m_bPositionDataValid)
        return false;
    if (pxTweenStore->m_bPositionDataInWorldspace) {
        const Asura_Hierarchy_TweenStore_BoneData &xBoneData =
            const_cast<Asura_Hierarchy_Tween *>(pxTweenStore)->GetBoneData(iBoneID);
        Asura_Quat xBoneQuat;
        Asura_Vector_3 xBonePos;
        xBoneData.GetOrientation(xBoneQuat);
        xBoneData.GetPosition(xBonePos);
        Asura_Vector_3 xTempPosition = xObjectSpacePos - xBonePos;
        Asura_Quat xInverseObjectOrientation = xObjectSpaceOri;
        xInverseObjectOrientation.Invert();
        xBoneRelativeOri = xInverseObjectOrientation * xBoneQuat;
        xInverseObjectOrientation.RotateVector(xTempPosition, xBoneRelativePos);
    } else {
        int iBoneIndex = iBoneID;
        Asura_Vector_3 xPosition(0.0f, 0.0f, 0.0f);
        Asura_Quat xQuat(0.0f, 0.0f, 0.0f, 1.0f);
        while (iBoneIndex >= 0) {
            const Asura_Hierarchy_TweenStore_BoneData &xBoneData =
                const_cast<Asura_Hierarchy_Tween *>(pxTweenStore)->GetBoneData(iBoneIndex);
            Asura_Quat xBoneQuat;
            Asura_Vector_3 xBonePos;
            xBoneData.GetOrientation(xBoneQuat);
            xBoneData.GetPosition(xBonePos);
            xBoneQuat.RotateVector(xPosition, xPosition);
            xPosition -= xBonePos;
            xQuat = xBoneQuat * xQuat;
            if (!iBoneIndex)
                break;
            iBoneIndex = pxSkin->ParentBone[iBoneIndex];
        }
        xQuat.Invert();
        xBoneRelativePos = xObjectSpacePos + xPosition;
        xQuat.RotateVector(xBoneRelativePos, xBoneRelativePos);
        xBoneRelativeOri = xQuat * xObjectSpaceOri;
    }
    return true;
}

// The attachment at a marker, searched through this animation's attachments and the animations attached to them.
Asura_AnimationAttachment *Asura_Animation::GetAttachmentFromMarkerIndex(int iMarkerIndex)
{
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->GetNextAttachment()) {
        if (pxAttachment->m_iMarkerPointIndex == iMarkerIndex)
            return pxAttachment;
        if (pxAttachment->GetAttachedAnimation()) {
            Asura_AnimationAttachment *pxChildAttachment =
                pxAttachment->GetAttachedAnimation()->GetAttachmentFromMarkerIndex(iMarkerIndex);
            if (pxChildAttachment)
                return pxChildAttachment;
        }
    }
    return 0;
}

// The attachment with an ID, searched through this animation's attachments and the animations attached to them.
Asura_AnimationAttachment *Asura_Animation::GetAttachmentByID(int iID)
{
    for (Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment; pxAttachment;
         pxAttachment = pxAttachment->GetNextAttachment()) {
        if (iID == pxAttachment->m_iID)
            return pxAttachment;
        if (pxAttachment->GetAttachedAnimation()) {
            Asura_AnimationAttachment *pxChildAttachment =
                pxAttachment->GetAttachedAnimation()->GetAttachmentByID(iID);
            if (pxChildAttachment)
                return pxChildAttachment;
        }
    }
    return 0;
}

void Asura_Animation::UnlinkAllAnimations(bool bDeleteOnUnlink)
{
    while (m_pxFirstAttachment)
        m_pxFirstAttachment->UnlinkAttachment(bDeleteOnUnlink);
}

// Adds a group controller under the parent group (root group by default). Flag 4: hash is moved up until a free one
// is found.
Asura_AnimationController_Group *Asura_Animation::CreateControllerGroup(unsigned int uControllerHash,
                                                                        const unsigned int uInitialFlags,
                                                                        const unsigned int uPriority,
                                                                        Asura_AnimationBlend *pxBlend,
                                                                        Asura_AnimationController_Group *pxParentGroup)
{
    Asura_AnimationController_Group **ppxNewGroup = 0;
    if (!pxParentGroup)
        pxParentGroup = &m_xRootControllerGroup;
    if (uInitialFlags & 4) {
        do {
            if (uControllerHash)
                ppxNewGroup = m_xControllerGroupContainer.AddNode(uControllerHash);
            if (!ppxNewGroup)
                uControllerHash++;
        } while (!ppxNewGroup);
    } else {
        ppxNewGroup = m_xControllerGroupContainer.AddNode(uControllerHash);
    }
    if (!ppxNewGroup)
        return 0;
    Asura_AnimationController_Group *pxNewGroup =
        new Asura_AnimationController_Group(uControllerHash, uInitialFlags, uPriority);
    pxNewGroup->m_pxAsuraAnimation = this;
    *ppxNewGroup = pxNewGroup;
    pxParentGroup->AddChildController(*pxNewGroup, pxBlend);
    return pxNewGroup;
}

// Adds an animation controller under the parent group (root group by default). Flag 4: hash is moved up until a free
// one is found.
Asura_AnimationController_Animation *Asura_Animation::CreateControllerAnimation(
    unsigned int uControllerHash, const unsigned int uInitialFlags, const unsigned int uPriority,
    const unsigned int uAnimationHash, Asura_AnimationBlend *pxBlend, Asura_AnimationController_Group *pxParentGroup)
{
    Asura_AnimationController_Animation **ppxNewAnimation = 0;
    if (!pxParentGroup)
        pxParentGroup = &m_xRootControllerGroup;
    if (uInitialFlags & 4) {
        do {
            if (uControllerHash)
                ppxNewAnimation = m_xControllerAnimationContainer.AddNode(uControllerHash);
            if (!ppxNewAnimation)
                uControllerHash++;
        } while (!ppxNewAnimation);
    } else {
        ppxNewAnimation = m_xControllerAnimationContainer.AddNode(uControllerHash);
    }
    if (!ppxNewAnimation)
        return 0;
    Asura_AnimationController_Animation *pxNewAnimation =
        new Asura_AnimationController_Animation(uControllerHash, uInitialFlags, uPriority, uAnimationHash);
    pxNewAnimation->m_pxAsuraAnimation = this;
    *ppxNewAnimation = pxNewAnimation;
    pxParentGroup->AddChildController(*pxNewAnimation, pxBlend);
    return pxNewAnimation;
}

// Gives an animation controller another animation.
bool Asura_Animation::SetControllerAnimationID(const unsigned int uControllerHash, const unsigned int uAnimationHash)
{
    Asura_AnimationController_Animation *pxAnimation = GetControllerAnimationFromHash(uControllerHash);
    if (!pxAnimation)
        return false;
    pxAnimation->m_uAnimationHash = uAnimationHash;
    return true;
}

// Removes a group or animation controller from its parent group, destroying it.
bool Asura_Animation::DestroyController(const unsigned int uControllerHash)
{
    Asura_AnimationController_Group *pxGroup = GetControllerGroupFromHash(uControllerHash);
    if (!pxGroup) {
        Asura_AnimationController_Animation *pxAnimation = GetControllerAnimationFromHash(uControllerHash);
        if (!pxAnimation)
            return false;
        Asura_AnimationController_Group **ppxParentGroup =
            m_xControllerGroupContainer.GetDataByHash(pxAnimation->m_uParentControllerHash, true);
        Asura_AnimationController_Group *pxParentGroup = !ppxParentGroup ? &m_xRootControllerGroup : *ppxParentGroup;
        if (!pxParentGroup)
            return false;
        return pxParentGroup->DestroyChildController(pxAnimation);
    } else {
        Asura_AnimationController_Group **ppxParentGroup =
            m_xControllerGroupContainer.GetDataByHash(pxGroup->m_uParentControllerHash, true);
        Asura_AnimationController_Group *pxParentGroup = !ppxParentGroup ? &m_xRootControllerGroup : *ppxParentGroup;
        if (!pxParentGroup)
            return false;
        return pxParentGroup->DestroyChildController(pxGroup);
    }
}

void Asura_Animation::DestroyAllControllers()
{
    m_xRootControllerGroup.DestroyAllChildControllers();
}

// Bone's box in bone space: the collision mesh's box, else the section box if valid.
inline const Asura_Bounding_Box *Asura_Animation::GetBoneBB(int iBoneIdx) const
{
    if (!Skin)
        return 0;
    const Asura_Bounding_Box *pxBB = 0;
    if (Skin->SectionData && Skin->SectionData[iBoneIdx].m_pxCollisionMesh) {
        pxBB = &Skin->SectionData[iBoneIdx].m_pxCollisionMesh->GetBoundingBox();
    } else {
        const Asura_Hierarchy_SectionBoundingBox *pxSectionBB = &Skin->m_pxSectionBoundingBoxData[iBoneIdx];
        if (pxSectionBB->m_uValid)
            pxBB = &pxSectionBB->m_xBB;
    }
    return pxBB;
}

// Updates the bounding box and works out the bounding sphere. With section boxes in the skin and the flag set: from
// the bones' section boxes in world space (attachments then grow it). Otherwise from the blended box.
void Asura_Animation::UpdateBoundingBox(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    const Asura_Hierarchy_Tween &xTweenStore = m_xRootControllerGroup.m_xTweenStore;
    UpdateBoundingBox();
    if (!m_bCalculateBSUsingBones || !Skin->m_pxSectionBoundingBoxData) {
        m_fBSRadius = xTweenStore.m_xBoundingBox.CalculateRadius();
        m_xBSCentre = xTweenStore.m_xBoundingBox.CalculateCentre();
        m_xBSCentre = m_xBSCentre * xOrientation + xPosition;
    } else {
        const Asura_Matrix_3x3 *pxBoneOrientation;
        const Asura_Vector_3 *pxBonePosition;
        Asura_AnimationAttachment *pxAttachment = m_pxFirstAttachment;
        unsigned int uNumBones = Skin->NumberOfBones;
        unsigned int uNumBoneBBsUsed = 0;
        Asura_Bounding_Box xBB;
        UpdateBoneData(1, uNumBones - 1);
        UpdateBoneWorkspace(xTweenStore, xPosition, xOrientation);
        pxBoneOrientation = g_xBoneOrientationWorkspace;
        pxBonePosition = g_xBonePositionWorkspace;
        for (unsigned int uBone = 0; uBone < uNumBones; pxBoneOrientation++, pxBonePosition++, uBone++) {
            const Asura_Bounding_Box *pxBoneBB = GetBoneBB(uBone);
            if (pxBoneBB) {
                Asura_Bounding_Box xBoneBB;
                xBoneBB.FromOBB(*pxBoneBB, *pxBoneOrientation, false);
                xBoneBB.Displace(*pxBonePosition);
                if (!uNumBoneBBsUsed++)
                    xBB = xBoneBB;
                else
                    xBB.Set(xBoneBB);
            }
        }
        if (!uNumBoneBBsUsed) {
            m_fBSRadius = xTweenStore.m_xBoundingBox.CalculateRadius();
            m_xBSCentre = xTweenStore.m_xBoundingBox.CalculateCentre();
            m_xBSCentre = m_xBSCentre * xOrientation + xPosition;
        } else {
            m_fBSRadius = xBB.CalculateRadius();
            m_xBSCentre = xBB.CalculateCentre();
        }
        for (; pxAttachment; pxAttachment = pxAttachment->GetNextAttachment())
            pxAttachment->UpdateBoundingSphere(m_xBSCentre, m_fBSRadius);
    }
}

// Blends bones uFirstBone..uLastBone at most once per timer update. A posable animation poses its bones once the
// last bone is done.
#pragma auto_inline off
void Asura_Animation::UpdateBoneData(const unsigned int uFirstBone, const unsigned int uLastBone)
{
    if (Skin) {
        bool bUpdated;
        if (m_uFrameOfLastBoneUpdate != m_uNumTimerUpdates) {
            if ((m_xRootControllerGroup.m_uFlags & 1) && uLastBone >= uFirstBone)
                m_xRootControllerGroup.BlendBoneData(*Skin, uFirstBone, uLastBone, 1.0f, 0);
            bUpdated = true;
            m_uFrameOfLastBoneUpdate = m_uNumTimerUpdates;
        } else {
            bUpdated = false;
        }
        if (bUpdated && m_bPosable && (int)uLastBone == Skin->NumberOfBones - 1)
            static_cast<Asura_Animation_Posable *>(this)->UpdatePosableBones();
    }
}
#pragma auto_inline reset
