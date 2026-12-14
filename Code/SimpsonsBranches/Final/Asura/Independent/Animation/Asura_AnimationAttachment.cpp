// Animation attachments, linked to a marker (or bone) of a parent animation. Position and orientation are cached once
// per bone update; drawn with the parent. Kinds: particle effect, corona, another animation, animation or effect
// relative to a bone, animation stuck to one bone at a world position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Maths.h"
#include "Asura_Hash.h"
#include "Asura_Corona_System.h"
#include "Asura_PFX_Effect.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_AnimationAttachment::Asura_AnimationAttachment()
{
    m_pxNextAttachment = 0;
    m_iMarkerPointIndex = -1;
    m_pxParentAnimation = 0;
    m_iID = 0;
    m_uCachedFrameStamp = (unsigned int)-2;
    m_uDeleteWhenUnlinked = 0;
    m_uDeleteAttachedObjectWithParent = 0;
    m_uCanBeTestedForLOS = 0;
    m_uWorldOrientOverride = 0;
    m_uWorldPosOverride = 0;
    m_uWorldRelative = 0;
    m_uRenderFlagsToAdd = 0;
    m_uRenderFlagsToRemove = 0;
}

// Clone copy: marker, flags, ID and orientation. Not linked yet, not LOS-testable.
Asura_AnimationAttachment::Asura_AnimationAttachment(const Asura_AnimationAttachment *pxAnimAttach)
{
    m_pxNextAttachment = 0;
    m_iMarkerPointIndex = pxAnimAttach->m_iMarkerPointIndex;
    m_uDeleteWhenUnlinked = pxAnimAttach->m_uDeleteWhenUnlinked;
    m_uDeleteAttachedObjectWithParent = pxAnimAttach->m_uDeleteAttachedObjectWithParent;
    m_uWorldOrientOverride = pxAnimAttach->m_uWorldOrientOverride;
    m_uWorldPosOverride = pxAnimAttach->m_uWorldPosOverride;
    m_uWorldRelative = pxAnimAttach->m_uWorldRelative;
    m_pxParentAnimation = 0;
    m_iID = pxAnimAttach->m_iID;
    m_uCachedFrameStamp = (unsigned int)-2;
    m_xCachedOrient = pxAnimAttach->m_xCachedOrient;
    m_uCanBeTestedForLOS = 0;
    m_uRenderFlagsToAdd = pxAnimAttach->m_uRenderFlagsToAdd;
    m_uRenderFlagsToRemove = pxAnimAttach->m_uRenderFlagsToRemove;
}

bool Asura_AnimationAttachment::LinkAttachment(Asura_Animation *pxParentAnimation, const char *pszMarkerName,
                                               bool bDeleteWhenUnlinked)
{
    return LinkAttachment(pxParentAnimation, Asura_GetHashID(pszMarkerName), bDeleteWhenUnlinked);
}

// Links to the parent's marker; if the parent lacks it, the animations attached to the parent are searched. If it
// can't be linked and should be deleted when unlinked, it's deleted.
bool Asura_AnimationAttachment::LinkAttachment(Asura_Animation *pxParentAnimation, unsigned int uMarkerHash,
                                               bool bDeleteWhenUnlinked)
{
    int iIndex = -1;
    const Asura_Hierarchy_Skin *pxSkin = pxParentAnimation->Skin;
    if (pxSkin) {
        if (pxSkin->GetMarkerPointIndex(uMarkerHash, iIndex)) {
            m_pxParentAnimation = pxParentAnimation;
            m_iMarkerPointIndex = iIndex;
            m_pxNextAttachment = pxParentAnimation->m_pxFirstAttachment;
            m_uDeleteWhenUnlinked = bDeleteWhenUnlinked;
            pxParentAnimation->m_pxFirstAttachment = this;
            return true;
        }
        for (Asura_AnimationAttachment *pxAttachment = pxParentAnimation->m_pxFirstAttachment; pxAttachment;
             pxAttachment = pxAttachment->m_pxNextAttachment) {
            if (pxAttachment->GetAttachedAnimation() && pxAttachment->GetAttachedAnimation() != pxParentAnimation) {
                if (LinkAttachment(pxAttachment->GetAttachedAnimation(), uMarkerHash, false)) {
                    m_uDeleteWhenUnlinked = bDeleteWhenUnlinked;
                    return true;
                }
            }
        }
    }
    if (bDeleteWhenUnlinked)
        delete this;
    return false;
}

// Unlinks from the parent (deleting the attachment if it should be deleted when unlinked).
void Asura_AnimationAttachment::UnlinkAttachment()
{
    if (m_pxParentAnimation) {
        Asura_AnimationAttachment **ppxAttachment = &m_pxParentAnimation->m_pxFirstAttachment;
        while (*ppxAttachment && *ppxAttachment != this)
            ppxAttachment = &(*ppxAttachment)->m_pxNextAttachment;
        if (*ppxAttachment) {
            *ppxAttachment = (*ppxAttachment)->m_pxNextAttachment;
            m_pxParentAnimation = 0;
            m_pxNextAttachment = 0;
            if (m_uDeleteWhenUnlinked)
                delete this;
        }
    }
}

void Asura_AnimationAttachment::UnlinkAttachment(bool bDeleteIfRequired)
{
    if (bDeleteIfRequired)
        m_uDeleteWhenUnlinked = 1;
    UnlinkAttachment();
}

void Asura_AnimationAttachment::SetID(int iID)
{
    m_iID = iID;
}

// A copy linked to the new parent, with copies of the attachments after it.
Asura_AnimationAttachment *Asura_AnimationAttachment::Clone(Asura_Animation *pxParent)
{
    Asura_AnimationAttachment *pxClone = new Asura_AnimationAttachment(this);
    pxClone->m_pxParentAnimation = pxParent;
    if (m_pxNextAttachment)
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    return pxClone;
}

// Cached pos and orientation, updated from the parent's bones first. Relative to the parent unless the attachment is
// world-relative or has a world position.
bool Asura_AnimationAttachment::GetPosition(Asura_Vector_3 *pxOutputPosition, Asura_Matrix_3x3 *pxOutputOrient) const
{
    if (!m_pxParentAnimation)
        return false;
    if (m_uCachedFrameStamp != m_pxParentAnimation->m_uFrameOfLastBoneUpdate) {
        m_pxParentAnimation->UpdateAttachmentLocations();
        if (m_uCachedFrameStamp != m_pxParentAnimation->m_uFrameOfLastBoneUpdate)
            return false;
    }
    if (m_uWorldRelative || m_uWorldPosOverride)
        return GetWorldRelativePosition(pxOutputPosition, pxOutputOrient);
    return GetParentRelativePosition(pxOutputPosition, pxOutputOrient);
}

// The position and orientation in the parent's frame.
bool Asura_AnimationAttachment::GetParentRelativePosition(Asura_Vector_3 *pxOutputPosition,
                                                          Asura_Matrix_3x3 *pxOutputOrient) const
{
    Asura_Animation *pxParent = m_pxParentAnimation;
    if (!pxParent)
        return false;
    if (m_uCachedFrameStamp != pxParent->m_uFrameOfLastBoneUpdate) {
        pxParent->UpdateAttachmentLocations();
        pxParent = m_pxParentAnimation;
        if (m_uCachedFrameStamp != pxParent->m_uFrameOfLastBoneUpdate)
            return false;
    }
    Asura_Quat xParentInverseOrient = pxParent->m_xOrient;
    xParentInverseOrient.x = -xParentInverseOrient.x;
    xParentInverseOrient.y = -xParentInverseOrient.y;
    xParentInverseOrient.z = -xParentInverseOrient.z;
    if (pxOutputPosition) {
        if (m_uWorldRelative || m_uWorldPosOverride) {
            *pxOutputPosition = m_xCachedPos - pxParent->m_xPosition;
            xParentInverseOrient.RotateVector(*pxOutputPosition, *pxOutputPosition);
        } else {
            *pxOutputPosition = m_xCachedPos;
        }
    }
    if (pxOutputOrient) {
        if (m_uWorldRelative || m_uWorldOrientOverride || m_uWorldPosOverride)
        {
            Asura_Quat xParentRelOrient = xParentInverseOrient * m_xCachedOrient;
            xParentRelOrient.ToMatrix(*pxOutputOrient);
        }
        else
            m_xCachedOrient.ToMatrix(*pxOutputOrient);
    }
    return true;
}

// The position and orientation in the world.
bool Asura_AnimationAttachment::GetWorldRelativePosition(Asura_Vector_3 *pxOutputPosition,
                                                         Asura_Matrix_3x3 *pxOutputOrient) const
{
    Asura_Animation *pxParent = m_pxParentAnimation;
    if (!pxParent)
        return false;
    if (m_uCachedFrameStamp != pxParent->m_uFrameOfLastBoneUpdate) {
        pxParent->UpdateAttachmentLocations();
        pxParent = m_pxParentAnimation;
        if (m_uCachedFrameStamp != pxParent->m_uFrameOfLastBoneUpdate)
            return false;
    }
    if (pxOutputPosition) {
        if (m_uWorldRelative || m_uWorldPosOverride) {
            *pxOutputPosition = m_xCachedPos;
        } else {
            pxParent->m_xOrient.RotateVector(m_xCachedPos, *pxOutputPosition);
            *pxOutputPosition += m_pxParentAnimation->m_xPosition;
        }
    }
    if (pxOutputOrient) {
        if (m_uWorldRelative || m_uWorldOrientOverride || m_uWorldPosOverride)
            m_xCachedOrient.ToMatrix(*pxOutputOrient);
        else
        {
            Asura_Quat xWorldRelOrient = m_pxParentAnimation->m_xOrient * m_xCachedOrient;
            xWorldRelOrient.ToMatrix(*pxOutputOrient);
        }
    }
    return true;
}

// Holds a world orientation until it is set again.
void Asura_AnimationAttachment::SetWorldRelativeOrientation(const Asura_Quat &xOrient)
{
    m_uCachedFrameStamp = (unsigned int)-2;
    m_xCachedOrient = xOrient;
    m_uWorldOrientOverride = 1;
}

inline Asura_Quat::Asura_Quat(const Asura_Matrix_3x3 &xMatrix)
{
    FromMatrix(xMatrix);
}

// Caches a position and orientation for this frame, keeping a position or orientation held in the world.
inline void Asura_AnimationAttachment::SetCachedPositionAndOrient(const Asura_Vector_3 &xPos, const Asura_Quat &xQuat,
                                                                  bool bWorldRelative) const
{
    if (!m_uWorldPosOverride)
        m_xCachedPos = xPos;
    if (!m_uWorldOrientOverride)
        m_xCachedOrient = xQuat;
    m_uCachedFrameStamp = m_pxParentAnimation->m_uFrameOfLastBoneUpdate;
    m_uWorldRelative = bWorldRelative;
}

// Marker pos / orientation, through its bone if it has one (attachment then world-relative if asked). A position or
// orientation held in the world is kept.
bool Asura_AnimationAttachment::UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData,
                                                     const Asura_Hierarchy_Skin *pxSkin, bool bWorldRelative) const
{
    if (m_iMarkerPointIndex >= 0 && m_iMarkerPointIndex < pxSkin->NumberOfMarkerPoints) {
        Asura_Vector_3 xAttachmentPos;
        Asura_Quat xAttachmentOrient;
        const Asura_Hierarchy_Marker_Point *pxMarker = &pxSkin->MarkerPoint[m_iMarkerPointIndex];
        if (pxMarker->BoneIndex == -1) {
            bWorldRelative = false;
            xAttachmentPos = pxMarker->Position;
        } else {
            xAttachmentPos = pxMarker->Position;
            pxBoneData[pxMarker->BoneIndex].Quat.RotateVector(xAttachmentPos, xAttachmentPos);
            xAttachmentPos += pxBoneData[pxMarker->BoneIndex].Position;
        }
        if (!m_uWorldOrientOverride) {
            Asura_Quat xMarkerQuat;
            xMarkerQuat.FromMatrix(pxMarker->Matrix);
            if (pxMarker->BoneIndex == -1)
                xAttachmentOrient = xMarkerQuat;
            else
                xAttachmentOrient = pxBoneData[pxMarker->BoneIndex].Quat * xMarkerQuat;
        }
        SetCachedPositionAndOrient(xAttachmentPos, xAttachmentOrient, bWorldRelative);
        return true;
    }
    return false;
}

// Moves the cached position on by an animation's movement offset (in the cached frame); turns the cached orientation
// by its rotation unless the orientation is held in the world.
inline void Asura_AnimationAttachment::ApplyAnimationMovementOffset(const Asura_Animation *pxAnim) const
{
    Asura_Vector_3 xOffset;
    Asura_Quat xOffsetOri;
    if (pxAnim->GetMovementOffset(&xOffset, &xOffsetOri)) {
        Asura_Vector_3 xRotated;
        m_xCachedOrient.RotateVector(xOffset, xRotated);
        m_xCachedPos += xRotated;
        if (!m_uWorldOrientOverride)
            m_xCachedOrient = m_xCachedOrient * xOffsetOri;
    }
}

// Grows the sphere to hold this attachment's own bounding sphere.
void Asura_AnimationAttachment::UpdateBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const
{
    Asura_Vector_3 xNewCentre;
    float fNewRadius;
    if (GetBoundingSphere(xNewCentre, fNewRadius)) {
        Asura_Vector_3 xDifference = xNewCentre - xCentre;
        float fCentreDifference = xDifference.Magnitude();
        float fMaximumRadius = fCentreDifference + fNewRadius;
        if (fMaximumRadius > fRadius) {
            xCentre += xDifference * 0.5f;
            fRadius = (fRadius + fMaximumRadius) / 2.0f;
        }
    }
}

// Bone of the marker the attachment is linked to (-1 if none).
int Asura_AnimationAttachment::GetBoneID() const
{
    const Asura_Hierarchy_Skin *pxSkin = m_pxParentAnimation->Skin;
    if (pxSkin && m_iMarkerPointIndex >= 0 && m_iMarkerPointIndex < pxSkin->NumberOfMarkerPoints)
        return pxSkin->MarkerPoint[m_iMarkerPointIndex].BoneIndex;
    return -1;
}

// Draws the attachment where it is in the world, with its own render flags.
void Asura_AnimationAttachment::Render(unsigned int uRenderFlags)
{
    Asura_Vector_3 xPos;
    Asura_Matrix_3x3 xMat;
    if (GetWorldRelativePosition(&xPos, &xMat))
        Render(xPos, xMat, m_uRenderFlagsToAdd | (uRenderFlags & ~m_uRenderFlagsToRemove));
}

// Draws the attachment's shadow where it is in the world, with its own render flags.
void Asura_AnimationAttachment::RenderShadow(const unsigned int uRenderFlags)
{
    Asura_Vector_3 xPosition;
    Asura_Matrix_3x3 xOrient;
    if (GetWorldRelativePosition(&xPosition, &xOrient))
        RenderShadow(xPosition, xOrient, m_uRenderFlagsToAdd | (uRenderFlags & ~m_uRenderFlagsToRemove));
}

void Asura_AnimationAttachment::RenderShadow(Asura_Shadow &xShadow, const unsigned int uRenderFlags) const
{
    Asura_Vector_3 xPosition;
    Asura_Matrix_3x3 xOrient;
    if (GetWorldRelativePosition(&xPosition, &xOrient))
        RenderShadow(xShadow, xPosition, xOrient, m_uRenderFlagsToAdd | (uRenderFlags & ~m_uRenderFlagsToRemove));
}

// Attached animation isn't deleted with the attachment unless asked (a clone owns its copy). Uses its movement offset,
// no time override.
Asura_AnimationAttachment_Animation::Asura_AnimationAttachment_Animation(Asura_Animation *pxAnimation,
                                                                         bool bDeleteAnimationWithParent)
{
    m_uDeleteAttachedObjectWithParent = bDeleteAnimationWithParent;
    m_bShouldDeleteAnimation = false;
    m_bUseMovementOffset = true;
    m_pxAnimation = pxAnimation;
    m_fUpdateTimeOverride = -1.0f;
    m_uCanBeTestedForLOS = 1;
}

Asura_AnimationAttachment_Animation::~Asura_AnimationAttachment_Animation()
{
    if (m_bShouldDeleteAnimation)
        delete m_pxAnimation;
}

bool Asura_AnimationAttachment_Animation::LinkAttachment(Asura_Animation *pxParentAnimation, const char *pszMarkerName,
                                                         bool bDeleteWhenUnlinked)
{
    return LinkAttachment(pxParentAnimation, Asura_GetHashID(pszMarkerName), bDeleteWhenUnlinked);
}

// The attached animation takes the parent as its own parent.
bool Asura_AnimationAttachment_Animation::LinkAttachment(Asura_Animation *pxParentAnimation, unsigned int uMarkerHash,
                                                         bool bDeleteWhenUnlinked)
{
    if (Asura_AnimationAttachment::LinkAttachment(pxParentAnimation, uMarkerHash, bDeleteWhenUnlinked)) {
        m_pxAnimation->m_pxParent = m_pxParentAnimation;
        return true;
    }
    return false;
}

void Asura_AnimationAttachment_Animation::UnlinkAttachment()
{
    if (m_pxAnimation)
        m_pxAnimation->m_pxParent = 0;
    Asura_AnimationAttachment::UnlinkAttachment();
}

// A pending time override is used once.
void Asura_AnimationAttachment_Animation::Update(float fTime, bool bIgnoreTimerFrameStamp)
{
    if (m_fUpdateTimeOverride >= 0.0f) {
        fTime = m_fUpdateTimeOverride;
        m_fUpdateTimeOverride = -1.0f;
    }
    m_pxAnimation->UpdateTimers(fTime, bIgnoreTimerFrameStamp);
}

void Asura_AnimationAttachment_Animation::Render(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient,
                                                 unsigned int uRenderFlags)
{
    m_pxAnimation->Render(xPos, xOrient, uRenderFlags);
}

void Asura_AnimationAttachment_Animation::RenderShadow(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient,
                                                       const unsigned int uRenderFlags)
{
    m_pxAnimation->RenderShadow(xPos, xOrient, uRenderFlags);
}

void Asura_AnimationAttachment_Animation::RenderShadow(Asura_Shadow &xShadow, const Asura_Vector_3 &xPos,
                                                       const Asura_Matrix_3x3 &xOrient,
                                                       const unsigned int uRenderFlags) const
{
}

bool Asura_AnimationAttachment_Animation::GetBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const
{
    xCentre = m_pxAnimation->GetBoundingSphereCentre();
    fRadius = m_pxAnimation->GetBoundingSphereRadius();
    return true;
}

// The attached animation is deleted with the parent when asked.
void Asura_AnimationAttachment_Animation::OnParentDeletion()
{
    if (m_uDeleteAttachedObjectWithParent && m_pxAnimation) {
        m_pxAnimation->m_pxParent = 0;
        delete m_pxAnimation;
        m_pxAnimation = 0;
    }
}

bool Asura_AnimationAttachment_Animation::LOSTest(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 xOrient,
                                                  const Asura_LOS_InputData *pxInput,
                                                  Asura_LOS_OutputData *pxOutput) const
{
    return m_pxAnimation->LOSTest(xPos, xOrient, pxInput, pxOutput);
}

// Clone copy, with its own copy of the animation.
inline Asura_AnimationAttachment_Animation::Asura_AnimationAttachment_Animation(
    const Asura_AnimationAttachment_Animation *pxOther)
    : Asura_AnimationAttachment(pxOther), m_pxAnimation(new Asura_Animation(pxOther->m_pxAnimation)),
      m_bShouldDeleteAnimation(true), m_bUseMovementOffset(true), m_fUpdateTimeOverride(-1.0f)
{
    m_uCanBeTestedForLOS = 1;
}

// A copy with its own copy of the animation, linked to the new parent.
Asura_AnimationAttachment *Asura_AnimationAttachment_Animation::Clone(Asura_Animation *pxParent)
{
    Asura_AnimationAttachment_Animation *pxClone = new Asura_AnimationAttachment_Animation(this);
    pxClone->m_pxParentAnimation = pxParent;
    pxClone->m_pxAnimation->m_pxParent = pxParent;
    if (m_pxNextAttachment)
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    return pxClone;
}

void Asura_AnimationAttachment_Animation::SetAlpha(float fAlpha, bool bSetAttachments)
{
    m_pxAnimation->SetAlpha(fAlpha, bSetAttachments);
}

void Asura_AnimationAttachment_Animation::SetSkin(unsigned int uSkinHash)
{
    m_pxAnimation->SetSkin(uSkinHash, false);
}

void Asura_AnimationAttachment_Animation::SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments)
{
    m_pxAnimation->SetRGB(fR, fG, fB, bPropogateToAttachments);
}

// The marker position, moved on by the attached animation's movement offset when it uses it.
bool Asura_AnimationAttachment_Animation::UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData,
                                                               const Asura_Hierarchy_Skin *pxSkin,
                                                               bool bWorldRelative) const
{
    if (Asura_AnimationAttachment::UpdateCachedPosition(pxBoneData, pxSkin, bWorldRelative)) {
        if (m_bUseMovementOffset)
            ApplyAnimationMovementOffset(m_pxAnimation);
        return false;
    }
    return false;
}

Asura_AnimationAttachment_Corona::Asura_AnimationAttachment_Corona(int iCoronaHandle, bool bDeleteCoronaWithParent)
{
    m_uDeleteAttachedObjectWithParent = bDeleteCoronaWithParent;
    m_iCoronaHandle = iCoronaHandle;
}

// Moves the corona to the attachment and points it along the attachment's forward axis.
void Asura_AnimationAttachment_Corona::Render(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient,
                                              unsigned int uRenderFlags)
{
    Asura_Corona_System::s_xHandler.SetPosition(m_iCoronaHandle, xPos);
    Asura_Vector_3 xDir;
    xDir.x = xOrient.e13;
    xDir.y = xOrient.e23;
    xDir.z = xOrient.e33;
    Asura_Corona_System::s_xHandler.SetDirection(m_iCoronaHandle, xDir);
}

void Asura_AnimationAttachment_Corona::OnParentDeletion()
{
    if (m_uDeleteAttachedObjectWithParent)
        Asura_Corona_System::s_xHandler.DestroyCorona(m_iCoronaHandle);
}

// Clone copy, with its own copy of the corona.
inline Asura_AnimationAttachment_Corona::Asura_AnimationAttachment_Corona(const Asura_AnimationAttachment_Corona *pxOther)
    : Asura_AnimationAttachment(pxOther),
      m_iCoronaHandle(Asura_Corona_System::s_xHandler.CopyCorona(pxOther->m_iCoronaHandle))
{
    m_uDeleteAttachedObjectWithParent = 1;
}

// A copy with its own copy of the corona.
Asura_AnimationAttachment *Asura_AnimationAttachment_Corona::Clone(Asura_Animation *pxParent)
{
    Asura_AnimationAttachment_Corona *pxClone = new Asura_AnimationAttachment_Corona(this);
    pxClone->m_pxParentAnimation = pxParent;
    if (m_pxNextAttachment)
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    return pxClone;
}

// Links at a position and orientation relative to one of the parent's bones.
bool Asura_AnimationAttachment_BoneRelative::LinkAttachment_BoneRelative(Asura_Animation *pxParentAnimation,
                                                                         const Asura_Vector_3 &xBoneRelativePos,
                                                                         const Asura_Quat &xBoneRelativeOri,
                                                                         int iBoneID, bool bDeleteWhenUnlinked)
{
    m_xBoneRelativePosition = xBoneRelativePos;
    m_xBoneRelativeOrientation = xBoneRelativeOri;
    m_iBoneID = iBoneID;
    m_pxParentAnimation = pxParentAnimation;
    m_pxNextAttachment = pxParentAnimation->m_pxFirstAttachment;
    m_uDeleteWhenUnlinked = bDeleteWhenUnlinked;
    pxParentAnimation->m_pxFirstAttachment = this;
    return true;
}

// Bone pos / orientation with the relative offset and rotation applied.
bool Asura_AnimationAttachment_BoneRelative::UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData,
                                                                  const Asura_Hierarchy_Skin *pxSkin,
                                                                  bool bWorldRelative) const
{
    Asura_Vector_3 xAttachmentPos = m_xBoneRelativePosition;
    Asura_Quat xAttachmentOrient;
    pxBoneData[m_iBoneID].Quat.RotateVector(xAttachmentPos, xAttachmentPos);
    xAttachmentPos += pxBoneData[m_iBoneID].Position;
    xAttachmentOrient = pxBoneData[m_iBoneID].Quat * m_xBoneRelativeOrientation;
    SetCachedPositionAndOrient(xAttachmentPos, xAttachmentOrient, bWorldRelative);
    return true;
}

Asura_AnimationAttachment_BoneRelativeAnimation::Asura_AnimationAttachment_BoneRelativeAnimation(
    Asura_Animation *pxAnimation, bool bDeleteAnimationWithParent, bool bCanBeTestedForLOS)
{
    m_uDeleteAttachedObjectWithParent = bDeleteAnimationWithParent;
    m_bShouldDeleteAnimation = false;
    m_pxAnimation = pxAnimation;
    m_uCanBeTestedForLOS = bCanBeTestedForLOS;
}

Asura_AnimationAttachment_BoneRelativeAnimation::~Asura_AnimationAttachment_BoneRelativeAnimation()
{
    if (m_bShouldDeleteAnimation)
        delete m_pxAnimation;
}

bool Asura_AnimationAttachment_BoneRelativeAnimation::LinkAttachment_BoneRelative(
    Asura_Animation *pxParentAnimation, const Asura_Vector_3 &xBoneRelativePos, const Asura_Quat &xBoneRelativeOri,
    int iBoneID, bool bDeleteWhenUnlinked)
{
    Asura_AnimationAttachment_BoneRelative::LinkAttachment_BoneRelative(pxParentAnimation, xBoneRelativePos,
                                                                        xBoneRelativeOri, iBoneID,
                                                                        bDeleteWhenUnlinked);
    m_pxAnimation->m_pxParent = pxParentAnimation;
    return true;
}

void Asura_AnimationAttachment_BoneRelativeAnimation::UnlinkAttachment()
{
    if (m_pxAnimation)
        m_pxAnimation->m_pxParent = 0;
    Asura_AnimationAttachment::UnlinkAttachment();
}

bool Asura_AnimationAttachment_BoneRelativeAnimation::LOSTest(const Asura_Vector_3 &xPos,
                                                              const Asura_Matrix_3x3 xOrient,
                                                              const Asura_LOS_InputData *pxInput,
                                                              Asura_LOS_OutputData *pxOutput) const
{
    return m_pxAnimation->LOSTest(xPos, xOrient, pxInput, pxOutput);
}

void Asura_AnimationAttachment_BoneRelativeAnimation::Update(float fTime, bool bIgnoreTimerFrameStamp)
{
    m_pxAnimation->UpdateTimers(fTime, bIgnoreTimerFrameStamp);
}

void Asura_AnimationAttachment_BoneRelativeAnimation::Render(const Asura_Vector_3 &xPos,
                                                             const Asura_Matrix_3x3 &xOrient,
                                                             unsigned int uRenderFlags)
{
    m_pxAnimation->Render(xPos, xOrient, uRenderFlags);
}

void Asura_AnimationAttachment_BoneRelativeAnimation::RenderShadow(const Asura_Vector_3 &xPos,
                                                                   const Asura_Matrix_3x3 &xOrient,
                                                                   const unsigned int uRenderFlags)
{
    m_pxAnimation->RenderShadow(xPos, xOrient, uRenderFlags);
}

void Asura_AnimationAttachment_BoneRelativeAnimation::RenderShadow(Asura_Shadow &xShadow,
                                                                   const Asura_Vector_3 &xPos,
                                                                   const Asura_Matrix_3x3 &xOrient,
                                                                   const unsigned int uRenderFlags) const
{
}

bool Asura_AnimationAttachment_BoneRelativeAnimation::GetBoundingSphere(Asura_Vector_3 &xCentre, float &fRadius) const
{
    xCentre = m_pxAnimation->GetBoundingSphereCentre();
    fRadius = m_pxAnimation->GetBoundingSphereRadius();
    return true;
}

void Asura_AnimationAttachment_BoneRelativeAnimation::OnParentDeletion()
{
    if (m_uDeleteAttachedObjectWithParent && m_pxAnimation) {
        m_pxAnimation->m_pxParent = 0;
        delete m_pxAnimation;
        m_pxAnimation = 0;
    }
}

inline Asura_AnimationAttachment_BoneRelativeAnimation::Asura_AnimationAttachment_BoneRelativeAnimation(
    const Asura_AnimationAttachment_BoneRelativeAnimation *pxOther)
    : Asura_AnimationAttachment_BoneRelative(pxOther), m_pxAnimation(new Asura_Animation(pxOther->m_pxAnimation)),
      m_bShouldDeleteAnimation(true)
{
}

Asura_AnimationAttachment *Asura_AnimationAttachment_BoneRelativeAnimation::Clone(Asura_Animation *pxParent)
{
    Asura_AnimationAttachment_BoneRelativeAnimation *pxClone = new Asura_AnimationAttachment_BoneRelativeAnimation(this);
    pxClone->m_pxParentAnimation = pxParent;
    pxClone->m_pxAnimation->m_pxParent = pxParent;
    if (m_pxNextAttachment)
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    return pxClone;
}

void Asura_AnimationAttachment_BoneRelativeAnimation::SetAlpha(float fAlpha, bool bSetAttachments)
{
    m_pxAnimation->SetAlpha(fAlpha, bSetAttachments);
}

void Asura_AnimationAttachment_BoneRelativeAnimation::SetRGB(float fR, float fG, float fB, bool bPropogateToAttachments)
{
    m_pxAnimation->SetRGB(fR, fG, fB, bPropogateToAttachments);
}

// The bone-relative position, moved on by the attached animation's movement offset.
bool Asura_AnimationAttachment_BoneRelativeAnimation::UpdateCachedPosition(
    const Asura_Hierarchy_Bone_RestFrame *pxBoneData, const Asura_Hierarchy_Skin *pxSkin, bool bWorldRelative) const
{
    Asura_AnimationAttachment_BoneRelative::UpdateCachedPosition(pxBoneData, pxSkin, bWorldRelative);
    ApplyAnimationMovementOffset(m_pxAnimation);
    return false;
}

Asura_AnimationAttachment_PFX::Asura_AnimationAttachment_PFX(unsigned int uEffectGuid, bool bDeleteEffectWithParent)
{
    m_uEffectGuid = uEffectGuid;
    m_uStartOnFirstUpdate = 0;
    m_uDeleteWhenFinished = 1;
    m_uDeleteAttachedObjectWithParent = bDeleteEffectWithParent;
}

// Makes the effect from its template; starts on the first update, goes with the parent.
Asura_AnimationAttachment_PFX::Asura_AnimationAttachment_PFX(unsigned int uTemplateID, unsigned short usPFXFlags)
{
    m_uEffectGuid = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                                    uTemplateID, 0, usPFXFlags | 0x20f);
    m_uDeleteWhenFinished = 1;
    m_uStartOnFirstUpdate = 1;
    m_uDeleteAttachedObjectWithParent = 1;
}

// An effect that goes with the parent is told to finish.
Asura_AnimationAttachment_PFX::~Asura_AnimationAttachment_PFX()
{
    if (m_uDeleteAttachedObjectWithParent) {
        Asura_PFX_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid);
        if (pxEffect)
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
    }
}

Asura_AnimationAttachment *Asura_AnimationAttachment_PFX::Clone(Asura_Animation *pxParent)
{
    Asura_AnimationAttachment_PFX *pxClone = new Asura_AnimationAttachment_PFX(this);
    pxClone->m_pxParentAnimation = pxParent;
    if (m_pxNextAttachment)
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    return pxClone;
}

// Moves the effect to the attachment, starting it on the first update when asked.
void Asura_AnimationAttachment_PFX::Update(float fTime, bool bIgnoreTimerFrameStamp)
{
    Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uEffectGuid);
    if (pxEffect) {
        Asura_Vector_3 xPos = Asura_Maths::ZeroVector3;
        Asura_Matrix_3x3 xOri = Asura_Maths::IdentityMatrix3x3;
        if (GetWorldRelativePosition(&xPos, &xOri)) {
            pxEffect->SetPosition(xPos, xOri, false);
            if (m_uStartOnFirstUpdate) {
                pxEffect->Start();
                m_uStartOnFirstUpdate = 0;
            }
        }
    }
}

bool Asura_AnimationAttachment_PFX::NeedsDeleting() const
{
    return !m_uDeleteWhenFinished ? false : Asura_PFX_System::s_xHandler.GetEntityEffect(m_uEffectGuid) == 0;
}

Asura_AnimationAttachment_BoneRelativePFX::Asura_AnimationAttachment_BoneRelativePFX(unsigned int uEffectGuid,
                                                                                     bool bDeleteEffectWithParent)
{
    m_uEffectGuid = uEffectGuid;
    m_uStartOnFirstUpdate = 0;
    m_uDeleteWhenFinished = 1;
    m_uDeleteAttachedObjectWithParent = bDeleteEffectWithParent;
}

Asura_AnimationAttachment_BoneRelativePFX::Asura_AnimationAttachment_BoneRelativePFX(unsigned int uTemplateID,
                                                                                     unsigned short usPFXFlags)
{
    m_uEffectGuid = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                                    uTemplateID, 0, usPFXFlags | 0x20f);
    m_uDeleteWhenFinished = 1;
    m_uStartOnFirstUpdate = 1;
    m_uDeleteAttachedObjectWithParent = 1;
}

Asura_AnimationAttachment_BoneRelativePFX::~Asura_AnimationAttachment_BoneRelativePFX()
{
    if (m_uDeleteAttachedObjectWithParent) {
        Asura_PFX_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid);
        if (pxEffect)
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
    }
}

Asura_AnimationAttachment *Asura_AnimationAttachment_BoneRelativePFX::Clone(Asura_Animation *pxParent)
{
    Asura_AnimationAttachment_BoneRelativePFX *pxClone = new Asura_AnimationAttachment_BoneRelativePFX(this);
    pxClone->m_pxParentAnimation = pxParent;
    if (m_pxNextAttachment)
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    return pxClone;
}

void Asura_AnimationAttachment_BoneRelativePFX::Update(float fTime, bool bIgnoreTimerFrameStamp)
{
    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid);
    if (pxEffect) {
        Asura_Vector_3 xPos = Asura_Maths::ZeroVector3;
        Asura_Matrix_3x3 xOri = Asura_Maths::IdentityMatrix3x3;
        if (GetWorldRelativePosition(&xPos, &xOri)) {
            pxEffect->SetPosition(xPos, xOri, false);
            if (m_uStartOnFirstUpdate) {
                pxEffect->Start();
                m_uStartOnFirstUpdate = 0;
            }
        }
    }
}

bool Asura_AnimationAttachment_BoneRelativePFX::NeedsDeleting() const
{
    return !m_uDeleteWhenFinished ? false : Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid) == 0;
}

// The attached animation holds the world position until it has been put in the bone's frame.
Asura_AnimationAttachment_Sticky::Asura_AnimationAttachment_Sticky(Asura_Animation *pxAnimation,
                                                                   const bool bDeleteAnimationWithParent,
                                                                   const unsigned int uFixedBoneID,
                                                                   const Asura_Vector_3 &xWorldSpacePosition)
    : Asura_AnimationAttachment_Animation(pxAnimation, bDeleteAnimationWithParent), m_uFlags(0),
      m_xBoneOffset(xWorldSpacePosition)
{
    m_uStickyBoneID = uFixedBoneID;
}

// First update: world position becomes an offset in the bone's frame, and the rotation relative to the parent is kept.
void Asura_AnimationAttachment_Sticky::Update(float fTime, bool bIgnoreTimerFrameStamp)
{
    if (!m_bHasBoneOffset) {
        Asura_Vector_3 xBonePosition;
        Asura_Matrix_3x3 xBoneOrientation;
        if (m_pxAnimation->GetBoneLocation(m_uStickyBoneID, &xBonePosition, &xBoneOrientation, true)) {
            xBoneOrientation.Transpose();
            m_xBoneOffset -= xBonePosition;
            m_xBoneOffset = m_xBoneOffset * xBoneOrientation;
            m_bHasBoneOffset = 1;
        }
    }
    Asura_AnimationAttachment_Animation::Update(fTime, bIgnoreTimerFrameStamp);
    if (!m_bHasRotation) {
        Asura_Quat xParentQuat = m_pxParentAnimation->m_xOrient;
        xParentQuat.x = -xParentQuat.x;
        xParentQuat.y = -xParentQuat.y;
        xParentQuat.z = -xParentQuat.z;
        m_xRotation = m_pxAnimation->m_xOrient * xParentQuat;
        m_bHasRotation = 1;
    }
}

// Follows the stuck bone once its offset and rotation are known. In the world the position is mirrored through the
// parent's marker (or the parent); otherwise rotated into the parent's frame relative to the marker. Until then it's
// placed like any animation attachment.
bool Asura_AnimationAttachment_Sticky::UpdateCachedPosition(const Asura_Hierarchy_Bone_RestFrame *pxBoneData,
                                                            const Asura_Hierarchy_Skin *pxSkin,
                                                            bool bWorldRelative) const
{
    bool bWorld = bWorldRelative || m_pxAnimation->m_xRootControllerGroup.m_xTweenStore.m_bPositionDataInWorldspace;
    Asura_Matrix_3x3 xBoneOrientation;
    Asura_Vector_3 xBonePosition;
    if (m_bHasRotation && m_bHasBoneOffset &&
        m_pxAnimation->GetBoneLocation(m_uStickyBoneID, &xBonePosition, &xBoneOrientation, bWorld)) {
        Asura_Matrix_3x3 xOrientation;
        Asura_Vector_3 xPosition;
        Asura_Vector_3 xBoneOffset = m_xBoneOffset * xBoneOrientation;
        if (bWorld) {
            xPosition = xBonePosition + xBoneOffset;
            if (m_iMarkerPointIndex >= 0) {
                Asura_Vector_3 xMarkerPosition;
                if (m_pxParentAnimation->GetMarkerLocation(m_iMarkerPointIndex, &xMarkerPosition, &xOrientation,
                                                           true))
                    xPosition = xMarkerPosition * 2.0f - xPosition;
                else
                    xPosition = m_pxParentAnimation->m_xPosition * 2.0f - xPosition;
            } else {
                xPosition = m_pxParentAnimation->m_xPosition * 2.0f - xPosition;
            }
        } else {
            xBonePosition += xBoneOffset;
            m_xRotation.RotateVector(xBonePosition, xPosition);
            if (m_iMarkerPointIndex >= 0) {
                Asura_Vector_3 xMarkerPosition;
                if (m_pxParentAnimation->GetMarkerLocation(m_iMarkerPointIndex, &xMarkerPosition, 0, false)) {
                    m_xRotation.ToMatrix(xOrientation);
                    xPosition = xMarkerPosition - xPosition;
                } else {
                    m_xRotation.ToMatrix(xOrientation);
                    xPosition = -xPosition;
                }
            } else {
                m_xRotation.ToMatrix(xOrientation);
                xPosition = -xPosition;
            }
        }
        SetCachedPositionAndOrient(xPosition, Asura_Quat(xOrientation), bWorld);
        return true;
    }
    return Asura_AnimationAttachment_Animation::UpdateCachedPosition(pxBoneData, pxSkin, bWorld);
}
