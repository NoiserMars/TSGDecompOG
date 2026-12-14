#ifndef ASURA_ANIMATIONATTACHMENT_H
#define ASURA_ANIMATIONATTACHMENT_H

// Animation attachments. Objects (another animation, a particle effect, a sticky object) linked to a marker or bone
// of a parent animation that follow it as it moves.
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Matrix_3x3, Asura_Quat

class Asura_Animation;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;
class Asura_Hierarchy_Bone_RestFrame;
class Asura_Hierarchy_Skin;
class Asura_Shadow;

//-----------------------------------------------------------------------------
// Purpose: Base attachment, linked to a parent animation at a marker.
//-----------------------------------------------------------------------------
// Caches the parent's pos and orientation once per frame; adds / removes render flags. Defaults do nothing.
class Asura_AnimationAttachment {
    friend class Asura_Animation;
public:
    Asura_AnimationAttachment();
    Asura_AnimationAttachment(const Asura_AnimationAttachment *pxAnimAttach);
    virtual ~Asura_AnimationAttachment() {}
    virtual bool LinkAttachment(Asura_Animation *pxParentAnimation, const char *pszMarkerName, bool bDeleteWhenUnlinked);
    virtual bool LinkAttachment(Asura_Animation *pxParentAnimation, unsigned int uMarkerHash, bool bDeleteWhenUnlinked);
    virtual void UnlinkAttachment();
    void UnlinkAttachment(bool bDeleteIfRequired);
    Asura_AnimationAttachment *GetNextAttachment() { return m_pxNextAttachment; }
    virtual bool LinkAttachment_BoneRelative(Asura_Animation *pxParentAnimation, const Asura_Vector_3 &xBoneRelativePos, const Asura_Quat &xBoneRelativeOri, int iBoneID, bool bDeleteWhenUnlinked) { return false; }
    virtual bool NeedsDeleting() const { return false; }
    virtual bool LOSTest(const Asura_Vector_3 &, const Asura_Matrix_3x3, const Asura_LOS_InputData *,
                         Asura_LOS_OutputData *) const { return false; }
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
    virtual Asura_Animation *GetAttachedAnimation() const { return 0; }
    virtual void Update(float fTime, bool bIgnoreTimerFrameStamp) {}
    virtual void SetAlpha(float fAlpha, bool bSetAttachments) {}
    virtual void SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments) {}
    virtual int GetBoneID() const;
    virtual bool UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData, const Asura_Hierarchy_Skin *pxSkin, bool bWorldRelative) const;
    virtual void Render(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, unsigned int uRenderFlags) {}
    virtual void RenderShadow(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, const unsigned int uRenderFlags) {}
    virtual void RenderShadow(Asura_Shadow &xShadow, const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, const unsigned int uRenderFlags) const {}
protected:
    virtual bool GetBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const { return false; }
    virtual void OnParentDeletion() {}
    void SetCachedPositionAndOrient(const Asura_Vector_3 &xPos, const Asura_Quat &xQuat, bool bWorldRelative) const;
    void ApplyAnimationMovementOffset(const Asura_Animation *pxAnim) const;
public:
    bool GetPosition(Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputOrient) const;
    bool GetParentRelativePosition(Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputOrient) const;
    bool GetWorldRelativePosition(Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputOrient) const;
    void SetWorldRelativeOrientation(const Asura_Quat &xOrient);
    void UpdateBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const;
    void Render(unsigned int uRenderFlags);
    void RenderShadow(const unsigned int uRenderFlags);
    void RenderShadow(Asura_Shadow &xShadow, const unsigned int uRenderFlags) const;
    void SetID(int iID);
    unsigned int GetRenderFlagsToAdd() const { return m_uRenderFlagsToAdd; }
    void SetRenderFlagsToAdd(const unsigned int uFlags) { m_uRenderFlagsToAdd = uFlags; }
    void AddRenderFlags(const unsigned int uFlags) { m_uRenderFlagsToAdd |= uFlags; }
    void RemoveRenderFlags(const unsigned int uFlags) { m_uRenderFlagsToAdd &= ~uFlags; }
    int GetID() const { return m_iID; }
    void SetDeleteAttachedObjectWithParent(bool bDelete) { m_uDeleteAttachedObjectWithParent = bDelete; }

protected:
    Asura_Animation *m_pxParentAnimation;                    // 0x04
    Asura_AnimationAttachment *m_pxNextAttachment;           // 0x08 the parent's next attachment
    int m_iMarkerPointIndex;                                 // 0x0C
    int m_iID;                                               // 0x10
protected:
    mutable Asura_Vector_3 m_xCachedPos;                     // 0x14
    mutable Asura_Quat m_xCachedOrient;                      // 0x20
    mutable unsigned int m_uCachedFrameStamp;                // 0x30
protected:
    unsigned int m_uDeleteWhenUnlinked:1, m_uDeleteAttachedObjectWithParent:1, m_uCanBeTestedForLOS:1,
        m_uWorldOrientOverride:1, m_uWorldPosOverride:1;
    mutable unsigned int m_uWorldRelative:1;                                                 // 0x34
    unsigned int m_uRenderFlagsToAdd;                        // 0x38
    unsigned int m_uRenderFlagsToRemove;                     // 0x3C
};

typedef char AsuraAnimationAttachmentSize[sizeof(Asura_AnimationAttachment) == 0x40 ? 1 : -1];

// Attached animation. Follows the parent; can be deleted with it.
class Asura_AnimationAttachment_Animation : public Asura_AnimationAttachment {
public:
    Asura_AnimationAttachment_Animation(Asura_Animation *pxAnimation, bool bDeleteAnimationWithParent);
    virtual ~Asura_AnimationAttachment_Animation();
    virtual bool LinkAttachment(Asura_Animation *pxParentAnimation, const char *pszMarkerName, bool bDeleteWhenUnlinked);
    virtual bool LinkAttachment(Asura_Animation *pxParentAnimation, unsigned int uMarkerHash, bool bDeleteWhenUnlinked);
    virtual void UnlinkAttachment();
    virtual void Update(float fTime, bool bIgnoreTimerFrameStamp);
    virtual void Render(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, unsigned int uRenderFlags);
    virtual void RenderShadow(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, const unsigned int uRenderFlags);
    virtual void RenderShadow(Asura_Shadow &xShadow, const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient,
                              const unsigned int uRenderFlags) const;
    virtual bool GetBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const;
    virtual void OnParentDeletion();
    virtual bool LOSTest(const Asura_Vector_3 &, const Asura_Matrix_3x3, const Asura_LOS_InputData *,
                         Asura_LOS_OutputData *) const;
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
    virtual Asura_Animation *GetAttachedAnimation() const { return m_pxAnimation; }
    virtual void SetAlpha(float fAlpha, bool bSetAttachments);
    virtual void SetSkin(unsigned int uSkinHash);
    virtual void SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments);
    virtual bool UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData, const Asura_Hierarchy_Skin *pxSkin,
                                      bool bWorldRelative) const;

protected:
    Asura_AnimationAttachment_Animation(const Asura_AnimationAttachment_Animation *pxOther);
    Asura_Animation *m_pxAnimation;                                                          // 0x40
    bool m_bShouldDeleteAnimation;                                                           // 0x44
    bool m_bUseMovementOffset;                                                               // 0x45
    float m_fUpdateTimeOverride;                                                             // 0x48
};
typedef char AsuraAnimationAttachmentAnimationSize[sizeof(Asura_AnimationAttachment_Animation) == 76 ? 1 : -1];

// Draws a corona (by handle) at its attach marker.
class Asura_AnimationAttachment_Corona : public Asura_AnimationAttachment {
public:
    Asura_AnimationAttachment_Corona(const Asura_AnimationAttachment_Corona *pxOther);
    Asura_AnimationAttachment_Corona(int iCoronaHandle, bool bDeleteCoronaWithParent);
    int &GetCoronaHandle() { return m_iCoronaHandle; }
    int GetCoronaHandle() const { return m_iCoronaHandle; }
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
protected:
    virtual void Render(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, unsigned int uRenderFlags);
    virtual void OnParentDeletion();

    int m_iCoronaHandle;                                                                     // 0x40
public:
    virtual ~Asura_AnimationAttachment_Corona() {}
};
typedef char AsuraAnimationAttachmentCoronaSize[sizeof(Asura_AnimationAttachment_Corona) == 68 ? 1 : -1];

// Attachment placed relative to one of the parent's bones instead of a marker.
class Asura_AnimationAttachment_BoneRelative : public Asura_AnimationAttachment {
public:
    virtual bool LinkAttachment_BoneRelative(Asura_Animation *pxParentAnimation, const Asura_Vector_3 &xBoneRelativePos,
                                             const Asura_Quat &xBoneRelativeOri, int iBoneID, bool bDeleteWhenUnlinked);
    virtual bool UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData, const Asura_Hierarchy_Skin *pxSkin,
                                      bool bWorldRelative) const;
    virtual const Asura_Vector_3 &GetBoneRelativePosition() const { return m_xBoneRelativePosition; }
    virtual const Asura_Quat &GetBoneRelativeOrientation() const { return m_xBoneRelativeOrientation; }
    virtual int GetBoneID() const { return m_iBoneID; }
    virtual void SetBoneRelativePosition(const Asura_Vector_3 &xPosition) { m_xBoneRelativePosition = xPosition; }
    virtual void SetBoneRelativeOrientation(const Asura_Quat &xOrient) { m_xBoneRelativeOrientation = xOrient; }

protected:
    Asura_AnimationAttachment_BoneRelative() {}
    Asura_AnimationAttachment_BoneRelative(const Asura_AnimationAttachment_BoneRelative *pxOther)
        : Asura_AnimationAttachment(pxOther)
    {
        m_iBoneID = pxOther->m_iBoneID;
        m_xBoneRelativeOrientation = pxOther->m_xBoneRelativeOrientation;
        m_xBoneRelativePosition = pxOther->m_xBoneRelativePosition;
    }
    int m_iBoneID;                                                                           // 0x40
    Asura_Vector_3 m_xBoneRelativePosition;                                                  // 0x44
    Asura_Quat m_xBoneRelativeOrientation;                                                   // 0x50
};
typedef char AsuraAnimationAttachmentBoneRelativeSize[sizeof(Asura_AnimationAttachment_BoneRelative) == 96 ? 1 : -1];

// Animation attached relative to one parent bone.
class Asura_AnimationAttachment_BoneRelativeAnimation : public Asura_AnimationAttachment_BoneRelative {
public:
    Asura_AnimationAttachment_BoneRelativeAnimation(Asura_Animation *pxAnimation, bool bDeleteAnimationWithParent,
                                                    bool bCanBeTestedForLOS);
    virtual ~Asura_AnimationAttachment_BoneRelativeAnimation();
    virtual bool LinkAttachment_BoneRelative(Asura_Animation *pxParentAnimation, const Asura_Vector_3 &xBoneRelativePos,
                                             const Asura_Quat &xBoneRelativeOri, int iBoneID, bool bDeleteWhenUnlinked);
    virtual void UnlinkAttachment();
    virtual bool LOSTest(const Asura_Vector_3 &, const Asura_Matrix_3x3, const Asura_LOS_InputData *,
                         Asura_LOS_OutputData *) const;
    virtual void Update(float fTime, bool bIgnoreTimerFrameStamp);
    virtual void Render(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, unsigned int uRenderFlags);
    virtual void RenderShadow(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient, const unsigned int uRenderFlags);
    virtual void RenderShadow(Asura_Shadow &xShadow, const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient,
                              const unsigned int uRenderFlags) const;
    virtual bool GetBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const;
    virtual void OnParentDeletion();
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
    virtual Asura_Animation *GetAttachedAnimation() const { return m_pxAnimation; }
    virtual void SetAlpha(float fAlpha, bool bSetAttachments);
    virtual void SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments);
    virtual bool UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData, const Asura_Hierarchy_Skin *pxSkin,
                                      bool bWorldRelative) const;

protected:
    Asura_AnimationAttachment_BoneRelativeAnimation(const Asura_AnimationAttachment_BoneRelativeAnimation *pxOther);
    Asura_Animation *m_pxAnimation;                                                          // 0x60
    bool m_bShouldDeleteAnimation;                                                           // 0x64
};
typedef char AsuraAnimationAttachmentBoneRelativeAnimationSize[sizeof(Asura_AnimationAttachment_BoneRelativeAnimation) == 104 ? 1 : -1];

// Attached particle effect, existing or made from a template. Can delete the effect with its parent; reports it
// needs deleting once the effect has finished.
class Asura_AnimationAttachment_PFX : public Asura_AnimationAttachment {
public:
    Asura_AnimationAttachment_PFX(unsigned int uEffectGuid, bool bDeleteEffectWithParent);
    Asura_AnimationAttachment_PFX(unsigned int uTemplateID, unsigned short usPFXFlags);
    virtual ~Asura_AnimationAttachment_PFX();
    virtual bool NeedsDeleting() const;
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
    virtual void Update(float fTime, bool bIgnoreTimerFrameStamp);
    void SetStartOnFirstUpdate(bool bStart) { m_uStartOnFirstUpdate = bStart; }

protected:
    Asura_AnimationAttachment_PFX(const Asura_AnimationAttachment_PFX *pxOther)
        : Asura_AnimationAttachment(pxOther), m_uEffectGuid(pxOther->m_uEffectGuid)
    {
        m_uStartOnFirstUpdate = 0;
        m_uDeleteWhenFinished = 1;
    }
    unsigned int m_uEffectGuid;                                                              // 0x40
    unsigned int m_uDeleteWhenFinished:1, m_uStartOnFirstUpdate:1;                           // 0x44
};
typedef char AsuraAnimationAttachmentPFXSize[sizeof(Asura_AnimationAttachment_PFX) == 72 ? 1 : -1];

// Particle effect attached relative to one parent bone.
class Asura_AnimationAttachment_BoneRelativePFX : public Asura_AnimationAttachment_BoneRelative {
public:
    Asura_AnimationAttachment_BoneRelativePFX(unsigned int uEffectGuid, bool bDeleteEffectWithParent);
    Asura_AnimationAttachment_BoneRelativePFX(unsigned int uTemplateID, unsigned short usPFXFlags);
    virtual ~Asura_AnimationAttachment_BoneRelativePFX();
    virtual bool NeedsDeleting() const;
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
    virtual void Update(float fTime, bool bIgnoreTimerFrameStamp);

protected:
    Asura_AnimationAttachment_BoneRelativePFX(const Asura_AnimationAttachment_BoneRelativePFX *pxOther)
        : Asura_AnimationAttachment_BoneRelative(pxOther)
    {
        m_uStartOnFirstUpdate = 0;
        m_uDeleteWhenFinished = 1;
        m_uEffectGuid = pxOther->m_uEffectGuid;
    }
    unsigned int m_uEffectGuid;                                                              // 0x60
public:
    unsigned int m_uDeleteWhenFinished:1, m_uStartOnFirstUpdate:1;                           // 0x64
};
typedef char AsuraAnimationAttachmentBoneRelativePFXSize[sizeof(Asura_AnimationAttachment_BoneRelativePFX) == 104 ? 1 : -1];

// Animation attachment stuck to one bone at a world-space pos. First update turns the pos into an offset in the
// bone's frame and keeps its rotation relative to the parent.
class Asura_AnimationAttachment_Sticky : public Asura_AnimationAttachment_Animation {
public:
    Asura_AnimationAttachment_Sticky(Asura_Animation *pxAnimation, const bool bDeleteAnimationWithParent,
                                     const unsigned int uFixedBoneID, const Asura_Vector_3 &xWorldSpacePosition);
    virtual void Update(float fTime, bool bIgnoreTimerFrameStamp);
    virtual bool UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData, const Asura_Hierarchy_Skin *pxSkin,
                                      bool bWorldRelative) const;

protected:
    union {
        unsigned int m_uFlags;                                                               // 0x4C
        struct {
            unsigned int m_uStickyBoneID : 16;
            unsigned int m_bHasRotation : 1;
            unsigned int m_bHasBoneOffset : 1;
        };
    };
    Asura_Vector_3 m_xBoneOffset;                                                            // 0x50 world position until the first update
    Asura_Quat m_xRotation;                                                                  // 0x5C
};
typedef char AsuraAnimationAttachmentStickySize[sizeof(Asura_AnimationAttachment_Sticky) == 108 ? 1 : -1];

#endif
