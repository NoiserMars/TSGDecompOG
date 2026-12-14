#ifndef ASURA_ANIMATION_H
#define ASURA_ANIMATION_H

// Hierarchy animation: a skinned model's controller groups and animations, attachments, colour and lighting, plus the
// primary-animation wrapper game code plays anims through. Definitions in Asura_Animation.cpp.
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat, Asura_RGBA
#include "Asura_TemplateHashTree.h"
#include "Asura_AnimationController_Group.h"
#include "Asura_TextureAnimation.h"   // Asura_TextureAnimationController
class Asura_Hierarchy_Skin;
class Asura_Hierarchy_Anim;
class Asura_AnimationAttachment;
class Asura_Lighting_Solution;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;
class Asura_AnimationBlend;
class Asura_Hierarchy_Sound;

// Plays animations on an Asura_Animation via one primary controller plus one-shot anims. Each playing anim has a
// handle: 0 = the primary controller, anything else = the controller's hash.
class Asura_Animation_PrimaryWrapper {
public:
    friend class Asura_Animation;
    Asura_Animation_PrimaryWrapper() : m_pxAnimation(0), m_uPrimaryControllerHash(0) {}
    float GetTimer(const int iHandle) const;
    unsigned int GetPrimaryAnimHashID() const;
    int StartAnim2(const unsigned int uAnimHash, const int iAnimFlags, const float fTweenDuration, const float fTimeDelay);
    bool GetLooped(const int iHandle) const;
    void SetEndTime(const float fEndTime, const int iHandle);
    float GetEndTime(const int iHandle) const;
    int PlayAnimToPos(const unsigned int uAnimHash, float fStartTimer, float fEndTimer, const int iAnimFlags, const float fTweenDuration);
private:
    static unsigned int ConvertAnimFlagsToControllerFlags(const int iAnimFlags);
    static Asura_AnimationBlend *ConvertAnimFlagsToBlend(const int iAnimFlags, const float fTweenDuration);
public:
    int AddOneShotAnim2(const unsigned int uAnimHash, const float fWeight, const int iAnimFlags, const float fTimeDelay);
    int PlayOneShotAnimToPos(const unsigned int uAnimHash, const float fWeight, float fStartTimer, float fEndTimer,
                             const int iAnimFlags);
    void RemoveOneShotAnim(const int iHandle);
    // Removes every one-shot animation (through the traversal callback below).
    void RemoveAllOneShotAnims();
private:
    static bool DestroyOneShotAnimation_Traverse(unsigned int uHash, Asura_AnimationController_Animation **ppxData,
                                                 void *pUserData);
public:
    void SetTimeDelay(const float fTimeDelay, const int iHandle);
    void SetAnimDurationBySpeed(const float fSpeed, const int iHandle);
    void SetTweenDuration(const float fTweenDuration, const int iHandle);
    int GetFlagsForAllAnimsLastFrame() const;
private:
    // Finds the controller animation a handle names (always inlined).
    inline const Asura_AnimationController_Animation *GetAnimationFromHandle(const int iHandle) const;
    inline Asura_AnimationController_Animation *GetAnimationFromHandle(const int iHandle);
    static unsigned int s_uUniqueAnimationHash;   // starts at 1
    Asura_Animation *m_pxAnimation;               // 0x00
    unsigned int m_uPrimaryControllerHash;        // 0x04
};
//-----------------------------------------------------------------------------
// Purpose: A skinned model's animation state.
//-----------------------------------------------------------------------------
// Owns the controller groups and controller animations (a hash tree each) and the root controller group. Also holds
// the attachment list, colour and alpha, texture animation, cached pos and orientation, ground and lighting info and
// the bounding sphere.
class Asura_Animation {
public:
    Asura_Animation(unsigned int uHashSkin);
    Asura_Animation(const Asura_Animation *pxAnim);
    Asura_Animation(const char *szSkinName);
    void SetAnimTexID(int iAnimTexID) { m_iAnimTexID = iAnimTexID; }
    int GetAnimTexID() const { return m_iAnimTexID; }
    virtual ~Asura_Animation();
    virtual void Copy(const Asura_Animation *pxSrcAnim, bool bCopySkin, bool bCopyOneShotAnims, bool bCopyAttachments);
    void SetSkin(unsigned int, bool);
    void SetSkin(const char *pcSkinName);
    void Update(const Asura_Vector_3 &p, const Asura_Matrix_3x3 &o, float time, unsigned int uRenderFlags);
    Asura_AnimationController_Animation *CreateControllerAnimation(const unsigned int uControllerHash,
                                                                   const unsigned int uInitialFlags,
                                                                   const unsigned int uPriority,
                                                                   const unsigned int uAnimationHash,
                                                                   Asura_AnimationBlend *pxBlend,
                                                                   Asura_AnimationController_Group *pxParentGroup);
    Asura_AnimationController_Group *CreateControllerGroup(const unsigned int uControllerHash,
                                                           const unsigned int uInitialFlags,
                                                           const unsigned int uPriority, Asura_AnimationBlend *pxBlend,
                                                           Asura_AnimationController_Group *pxParentGroup);
    bool DestroyController(const unsigned int uControllerHash);
    void DestroyAllControllers();
    bool SetControllerAnimationID(const unsigned int uControllerHash, const unsigned int uAnimationHash);
    int GetFlagsForAllAnimsLastFrame() const;
    Asura_AnimationAttachment *GetAttachmentByID(int iID);
    Asura_AnimationAttachment *GetAttachmentFromMarkerIndex(int iMarkerIndex);
    // The skin's name hash, or 0 without a skin.
    unsigned int GetSkinHashID() const;
    void SetAlpha(const float fAlpha, bool bSetAttachments);
    short GetGroundMaterialID() const;
    bool GetMarkerLocation(int iMarkerIndex, Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace) const;
    bool GetMarkerLocation(const char *pcMarkerName, Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace, int iAttachID) const;
    bool GetMarkerLocationFromHash(unsigned int uMarkerHash, Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace, int iAttachID) const;
    bool GetBoneLocation(int iBoneIndex, Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputMatrix, bool bWorldSpace) const;
    float GetGroundYPosition(float *pfHeightAboveGround, float fMaxHeight) const;
    void UpdateBoundingBox(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    void UpdateBoneData(const unsigned int uFirstBone, const unsigned int uLastBone);
    void UpdateLighting(unsigned int uRenderFlags) const;
    bool IsInModuleVisibleToCurCam(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient) const;
    const Asura_Vector_3 &GetBoundingSphereCentre() const { return m_xBSCentre; }
    float GetBoundingSphereRadius() const { return m_fBSRadius; }
    bool LOSTest(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient, const Asura_LOS_InputData *pxInput,
                 Asura_LOS_OutputData *pxOutput) const;
    void SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments);
    bool LinkAnimation_BoneRelativeObjectSpace(Asura_Animation *pxChildAnimation, const Asura_Vector_3 &xObjectSpacePos, const Asura_Quat &xObjectSpaceOri, int iBoneID, bool bDeleteWithParent, int iID);
    bool LinkAnimation(Asura_Animation *pxChildAnimation, const char *pcMarkerName, bool bDeleteWithParent, int iID);
    bool LinkAnimation(Asura_Animation *pxChildAnimation, unsigned int uMarkerHash, bool bDeleteWithParent, int iID);
    bool UnlinkAnimation(Asura_Animation *pxChildAnimation);
    bool GetBoneRelativePositionAndOrientation(const Asura_Vector_3 &xObjectSpacePos, const Asura_Quat &xObjectSpaceOri, int iBoneID, Asura_Vector_3 &xBoneRelativePos, Asura_Quat &xBoneRelativeOri) const;
    void UnlinkAllAnimations(bool bDeleteOnUnlink);
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }
    const Asura_Quat &GetOrientQuat() const { return m_xOrient; }
    // The entity GUID of the top animation in the parent chain.
    unsigned int GetRootParentEntityGUID() const
    {
        if (m_pxParent)
            return m_pxParent->GetRootParentEntityGUID();
        return ParentEntityGuid;
    }
    // With a skin, at most once per timer update: the active root group blends the bounding box.
    void UpdateBoundingBox()
    {
        if (Skin && m_uFrameOfLastBoundingBoxUpdate != m_uNumTimerUpdates) {
            if (m_xRootControllerGroup.m_uFlags & 1)
                m_xRootControllerGroup.BlendBoundingBox(*Skin, 1.0f, 0);
            m_uFrameOfLastBoundingBoxUpdate = m_uNumTimerUpdates;
        }
    }
    // The root group's movement offset since the last update; brings the bounding box up to date first.
    bool GetMovementOffset(Asura_Vector_3 *pxOutputPos, Asura_Quat *pxOutputQuat) const
    {
        const_cast<Asura_Animation *>(this)->UpdateBoundingBox();
        return m_xRootControllerGroup.GetMovementOffset(pxOutputPos, pxOutputQuat);
    }
    // The root group's velocity; brings the bounding box up to date first.
    bool GetVelocity(Asura_Vector_3 &xVelocity)
    {
        UpdateBoundingBox();
        return m_xRootControllerGroup.GetVelocity(xVelocity);
    }
    bool GetVelocity(Asura_Vector_3 *pxVelocity) const
    {
        const_cast<Asura_Animation *>(this)->UpdateBoundingBox();
        return m_xRootControllerGroup.GetVelocity(*pxVelocity);
    }
    // The root controller group's tween store.
    Asura_Hierarchy_Tween *GetTweenStore() { return &m_xRootControllerGroup.m_xTweenStore; }
    Asura_Hierarchy_Skin *GetSkin() { return Skin; }
    void IncrementUpdateTimerFrameStamp() { m_uNumTimerUpdates++; }
    Asura_AnimationAttachment *GetFirstAttachment() { return m_pxFirstAttachment; }
    void UpdateAttachmentLocations() const;
    void UpdateTimers(float time, bool bIgnoreTimerFrameStamp);
    void RenderShadow(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, unsigned int uRenderFlags);
    void Render(const Asura_Vector_3 &p, const Asura_Matrix_3x3 &o, unsigned int uRenderFlags);
    void PlaySoundsForLastFrame() const;
    void Initialise();
    static bool GetFlagsForLastFrame_Traverse(unsigned int uHash, Asura_AnimationController_Animation *const *ppxData,
                                              void *pvCulmulativeFlags);
    static void PlaySoundsForLastFrame_Traverse(unsigned int uHash, Asura_AnimationController_Animation *const *ppxData);
    const Asura_Hierarchy_Sound *GetSoundPropertiesFromAnimSoundID(int iAnimSoundID) const;
    // Marks the dynamic lighting for recalculation.
    void ResetDynamicLighting();
    const Asura_Bounding_Box *GetBoneBB(int iBoneIdx) const;
    // Stores the new position; the height above the ground stays valid only while the position barely moves.
    void UpdateStoredPosition(const Asura_Vector_3 &p)
    {
        if (m_bHeightAboveGroundValid && !p.ApproximatelyEquals(m_xPosition, 0.0001f))
            m_bHeightAboveGroundValid = false;
        m_xPosition = p;
    }
    void PlaySound(int iSoundID, const Asura_Hierarchy_Anim &xAnimation, const Asura_Vector_3 &xPosition) const;
    bool GetOffsetFromCompassPoint(Asura_Vector_3 &xOffset) const;
    void UpdateBoneWorkspace(const Asura_Hierarchy_Tween &xTweenStore, const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation) const;
    static void IntersectingModuleCallback(const unsigned int uIdx);
    // Finds a controller group by hash, searching the parent trees too.
    Asura_AnimationController_Group *GetControllerGroupFromHash(unsigned int uHash)
    {
        Asura_AnimationController_Group **data = m_xControllerGroupContainer.GetDataByHash(uHash, true);
        return !data ? 0 : *data;
    }
    // Finds a controller animation by hash, searching the parent trees too.
    Asura_AnimationController_Animation *GetControllerAnimationFromHash(unsigned int uHash)
    {
        Asura_AnimationController_Animation **data = m_xControllerAnimationContainer.GetDataByHash(uHash, true);
        return !data ? 0 : *data;
    }
    // Calls pfnFunc for every controller animation.
    void TraverseControllerAnimations(bool (*pfnFunc)(unsigned int, Asura_AnimationController_Animation **, void *),
                                      void *pUserData)
    {
        m_xControllerAnimationContainer.Traverse(pfnFunc, pUserData);
    }

    Asura_Animation_PrimaryWrapper m_xPrimaryWrapper;                                   // 0x04
    bool TimersUpdatedBeforeRender;                                                     // 0x0C
    bool m_bPosable;                                                                    // 0x0D
    Asura_Hierarchy_Skin *Skin;                                                         // 0x10
protected:
    friend class Asura_AnimationController_Group;
    friend class Asura_AnimationAttachment;
    friend class Asura_AnimationAttachment_BoneRelative;
    unsigned int FrameNumberStamp;                                                      // 0x14
    unsigned int m_uSoundFrameStamp;                                                    // 0x18
    Asura_TemplateHashTree<Asura_AnimationController_Group *> m_xControllerGroupContainer;          // 0x1C
public:
    Asura_TemplateHashTree<Asura_AnimationController_Animation *> m_xControllerAnimationContainer;  // 0x34
    Asura_AnimationController_Group m_xRootControllerGroup;                             // 0x4C
    // 0xE0 timer update count; the bone and bounding-box updates compare their frame words against it to run at most
    // once per timer update.
    unsigned int m_uNumTimerUpdates;
    unsigned int m_uFrameOfLastBoundingBoxUpdate;                                       // 0xE4
    unsigned int m_uFrameOfLastBoneUpdate;                                              // 0xE8
protected:
    Asura_AnimationAttachment *m_pxFirstAttachment;                                     // 0xEC
public:
    unsigned int ParentEntityGuid;                                                      // 0xF0 starts as 999
    Asura_RGBA m_xRGBA;                                                                 // 0xF4
    float GetAlpha() const { return m_xRGBA.m_fA; }
    int m_iAnimTexID;                                                                   // 0x104 starts as -1
    // 0x108 the palette override. Simp_SpecialFX keeps the animation's line ID and project flags here.
    void *m_pPaletteOverride;
    // 0x10C called by the destructor with &m_pPaletteOverride when both are set.
    void (*m_pfnPaletteDeallocateCallback)(void **);
    Asura_TextureAnimationController m_xTextureAnimController;                          // 0x110
    Asura_Vector_3 m_xPosition;                                                         // 0x120
    Asura_Quat m_xOrient;                                                               // 0x12C
protected:
    float m_fHeightAboveGround;                                                         // 0x13C
public:
    short m_sGroundMaterialID;                                                          // 0x140 starts as -1
protected:
    union {
        unsigned short m_usAllBitFlags;                                                 // 0x142
        struct {
            unsigned short m_bHeightAboveGroundValid : 1;
            unsigned short m_bNeverHasShadow : 1;
            unsigned short m_bNeverUseFrustumTest : 1;
            unsigned short m_bJustLightOnce : 1;
            unsigned short m_bCalculateBSUsingBones : 1;
        };
    };
public:
    Asura_Animation *m_pxParent;                                                        // 0x144
    unsigned short m_ausIntersectingModules[8];                                         // 0x148
    Asura_Vector_3 m_xCachedPos;                                                        // 0x158
    unsigned int m_uNextFrameForFullTest;                                               // 0x164
    Asura_Lighting_Solution *m_pxLightingSolution;                                      // 0x168
    Asura_Vector_3 m_xBSCentre;                                                         // 0x16C bounding-sphere centre
protected:
    float m_fBSRadius;                                                                  // 0x178 bounding-sphere radius

public:
    static void (*s_pfnProjectInitialiseCallback)(Asura_Animation *);
};
typedef char AnimationRetailSize[sizeof(Asura_Animation) == 380 ? 1 : -1];
// Handle 0 names the primary controller; any other handle is the controller's hash.
inline const Asura_AnimationController_Animation *Asura_Animation_PrimaryWrapper::GetAnimationFromHandle(const int iHandle) const
{
    if (iHandle == 0)
        return m_pxAnimation->GetControllerAnimationFromHash(m_uPrimaryControllerHash);
    return m_pxAnimation->GetControllerAnimationFromHash(iHandle);
}
inline Asura_AnimationController_Animation *Asura_Animation_PrimaryWrapper::GetAnimationFromHandle(const int iHandle)
{
    if (iHandle == 0)
        return m_pxAnimation->GetControllerAnimationFromHash(m_uPrimaryControllerHash);
    return m_pxAnimation->GetControllerAnimationFromHash(iHandle);
}
// Layout checks
#define ASURA_ANIMATION_OFFSET(field, offset) \
    typedef char AnimationOffset_##field[(unsigned)&((Asura_Animation *)0)->field == offset ? 1 : -1]
ASURA_ANIMATION_OFFSET(m_xRootControllerGroup, 76);
ASURA_ANIMATION_OFFSET(m_uNumTimerUpdates, 224);
ASURA_ANIMATION_OFFSET(m_uFrameOfLastBoundingBoxUpdate, 228);
ASURA_ANIMATION_OFFSET(ParentEntityGuid, 240);
ASURA_ANIMATION_OFFSET(m_iAnimTexID, 260);
ASURA_ANIMATION_OFFSET(m_pPaletteOverride, 264);
ASURA_ANIMATION_OFFSET(m_pfnPaletteDeallocateCallback, 268);
ASURA_ANIMATION_OFFSET(m_xTextureAnimController, 272);
ASURA_ANIMATION_OFFSET(m_sGroundMaterialID, 320);
ASURA_ANIMATION_OFFSET(m_pxParent, 324);
ASURA_ANIMATION_OFFSET(m_ausIntersectingModules, 328);
ASURA_ANIMATION_OFFSET(m_uNextFrameForFullTest, 356);
ASURA_ANIMATION_OFFSET(m_pxLightingSolution, 360);
#undef ASURA_ANIMATION_OFFSET
#endif
