// Controllers playing one hierarchy animation. Play state; parametric timer between a start and end time (looped,
// reversed, or stopping at a target time); start delay; blending of the anim's bones, bounding box, vel, angular vel
// and movement offset into a tween store.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_AnimationController_Group.h"
#include "Asura_AnimationBlend.h"
#include "Asura_Animation.h"
#include "Asura_Animation_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_Tween.h"
#include "Asura_Comp_Quat_Fast.h"
#include "Asura_Maths.h"
#include "Asura_Vector_3.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Quat_Rotation.h"
#include "MSL_math.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

namespace Asura_Maths {
    static inline unsigned int Min(unsigned int a, unsigned int b) { return a < b ? a : b; }
}

inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

inline int Asura_Hierarchy_Anim::GetNumberOfKeyFrames(const unsigned int uBone) const
{
    if (HasCompressedKeyFrames())
        return m_pxCompressedBoneData[uBone].m_usNumberOfKeyFrames;
    return BoneAnims[uBone].NumberOfKeyFrames;
}

inline void Asura_Hierarchy_Anim::GetKeyFrameQuat(Asura_Quat &xQuat, const unsigned int uBone,
                                                  const unsigned int uFrameNumber) const
{
    if (HasCompressedKeyFrames())
        m_pxCompressedQuatKeyFrames[m_pxCompressedBoneData[uBone].m_usFirstKeyFrameIndex + uFrameNumber].ToQuat(xQuat);
    else
        xQuat = BoneAnims[uBone].KeyFrames[uFrameNumber].Quat;
}

// A bone with one offset keeps it for every key frame.
inline const Asura_Vector_3 &Asura_Hierarchy_Anim::GetKeyFramePosition(const unsigned int uBone,
                                                                      const unsigned int uFrameNumber) const
{
    if (HasCompressedKeyFrames()) {
        const Asura_Hierarchy_Bone &xBone = m_pxCompressedBoneData[uBone];
        if (xBone.m_usNumberOfBoneOffsets == 1)
            return m_pxCompressedBoneOffsets[xBone.m_usFirstBoneOffsetIndex];
        return m_pxCompressedBoneOffsets[uFrameNumber + xBone.m_usFirstBoneOffsetIndex];
    }
    if (BoneAnims[uBone].ConstantOffset)
        return *BoneAnims[uBone].Positions;
    return BoneAnims[uBone].Positions[uFrameNumber];
}

// Normalised linear interpolation of two quaternions, taking the shorter way round.
inline void Asura_Quat::NLerp(const Asura_Quat &input1, const Asura_Quat &input2, float l)
{
    float fSign = input1.Dot(input2) >= 0.0f ? 1.0f : -1.0f;
    *this = input1 * (1.0f - l) + input2 * (l * fSign);
    Normalise();
}

// Moves towards xOther by fT, per component.
inline void Asura_Vector_3::Lerp(const Asura_Vector_3 &xOther, const float fT)
{
    float fInverseT = 1.0f - fT;
    x = x * fInverseT + xOther.x * fT;
    y = y * fInverseT + xOther.y * fT;
    z = z * fInverseT + xOther.z * fT;
}

// Spherical interpolation from this quaternion towards xInput2.
inline void Asura_Quat::Slerp(const Asura_Quat &xInput2, float fDist)
{
    Asura_Quat xTempQuat = *this;
    Slerp(xTempQuat, xInput2, fDist);
}

// First write this update: gives the bone its rest pose (no offset in a delta store).
inline void Asura_Hierarchy_Tween::EnsureBonePositionValid(const unsigned int uBone, const Asura_Hierarchy_Skin &xSkin)
{
    if (!IsBoneDataValid(uBone)) {
        if (m_bIsDelta) {
            Asura_Hierarchy_TweenStore_BoneData &xBoneData = m_pxBoneData[uBone];
            xBoneData.m_xPosition.Zero();
            xBoneData.m_xOrientation.Identity();
        } else {
            m_pxBoneData[uBone] = xSkin.BoneRestPose[uBone];
        }
        SetBonePositionValid(uBone);
    }
}

inline void Asura_Hierarchy_Tween::SetBonePositionValid(const unsigned int uBone)
{
    m_auBonePositionDataValid[uBone >> 5] |= 1 << (uBone & 31);
}

inline void Asura_Hierarchy_TweenStore_BoneData::SetScaledOrientation(const Asura_Quat &xOrientation, const float fWeight)
{
    m_xOrientation = xOrientation.ScaleRotation(fWeight);
}

// Turns the bone by the rotation scaled by the weight.
inline void Asura_Hierarchy_TweenStore_BoneData::AddBoneData(const Asura_Quat &xOrientation, const float fWeight)
{
    m_xOrientation = fWeight >= 1.0f ? m_xOrientation * xOrientation : m_xOrientation * xOrientation.ScaleRotation(fWeight);
}

inline void Asura_Hierarchy_Tween::AddBoneData(const unsigned int uBone, const Asura_Quat &xQuat, const float fWeight)
{
    if (IsBoneDataValid(uBone)) {
        m_pxBoneData[uBone].AddBoneData(xQuat, fWeight);
    } else {
        m_pxBoneData[uBone].SetScaledOrientation(xQuat, fWeight);
    }
}

// Moves the bone by the offset scaled by the weight.
inline void Asura_Hierarchy_Tween::AddBoneData(const unsigned int uBone, const Asura_Vector_3 &xPosition,
                                               const float fWeight)
{
    if (IsBoneDataValid(uBone)) {
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = m_pxBoneData[uBone];
        xBoneData.m_xPosition += fWeight >= 1.0f ? xPosition : xPosition * fWeight;
    } else {
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = m_pxBoneData[uBone];
        xBoneData.m_xPosition = xPosition * fWeight;
    }
}

// Adds the box scaled by the weight.
inline void Asura_Hierarchy_Tween::AddBoundingBox(const Asura_Bounding_Box &xBB, const float fWeight)
{
    if (fWeight >= 1.0f) {
        for (int i = 0; i < 6; i++)
            m_xBoundingBox.m_fElement[i] += xBB.m_fElement[i];
    } else {
        for (int i = 0; i < 6; i++)
            m_xBoundingBox.m_fElement[i] += fWeight * xBB.m_fElement[i];
    }
}

// Slerps the bone towards the orientation by the weight.
inline void Asura_Hierarchy_TweenStore_BoneData::BlendBoneData(const Asura_Quat &xOrientation, const float fWeight)
{
    if (fWeight >= 1.0f)
        m_xOrientation = xOrientation;
    else
        m_xOrientation.Slerp(xOrientation, fWeight);
}

inline void Asura_Hierarchy_Tween::BlendBoneData(const unsigned int uBone, const Asura_Quat &xQuat, const float fWeight)
{
    if (IsBoneDataValid(uBone)) {
        m_pxBoneData[uBone].BlendBoneData(xQuat, fWeight);
    } else {
        m_pxBoneData[uBone].SetScaledOrientation(xQuat, fWeight);
    }
}

// Moves the bone towards the position by the weight.
inline void Asura_Hierarchy_Tween::BlendBoneData(const unsigned int uBone, const Asura_Vector_3 &xPosition,
                                                 const float fWeight)
{
    if (IsBoneDataValid(uBone)) {
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = m_pxBoneData[uBone];
        if (fWeight >= 1.0f)
            xBoneData.m_xPosition = xPosition;
        else
            xBoneData.m_xPosition.Lerp(xPosition, fWeight);
    } else {
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = m_pxBoneData[uBone];
        xBoneData.m_xPosition = xPosition * fWeight;
    }
}

inline Asura_Quat Asura_Quat::ScaleRotation(float fScale) const
{
    Asura_Quat xResult;
    xResult.NLerp(Asura_Maths::IdentityQuat, *this, fScale);
    return xResult;
}

// Moves the box towards the given one by the weight.
inline void Asura_Hierarchy_Tween::BlendBoundingBox(const Asura_Bounding_Box &xBB, const float fWeight)
{
    if (fWeight >= 1.0f) {
        m_xBoundingBox = xBB;
    } else {
        for (int i = 0; i < 6; i++)
            m_xBoundingBox.m_fElement[i] = BlendClamped(m_xBoundingBox.m_fElement[i], xBB.m_fElement[i], fWeight);
    }
}

// Interpolates the velocity towards zero; false when the store has none.
inline bool Asura_Hierarchy_Tween::BlendEmptyVelocity(const float fWeight)
{
    if (m_bHasVelocity) {
        if (fWeight >= 1.0f) {
            m_xVelocity = Asura_Maths::ZeroVector3;
            return true;
        }
        m_xVelocity.Lerp(Asura_Maths::ZeroVector3, fWeight);
        return true;
    }
    return false;
}

// Interpolates the movement offset towards no movement; false when the store has none.
inline bool Asura_Hierarchy_Tween::BlendEmptyMovementOffset(const float fWeight)
{
    if (m_bHasMovementOffset) {
        if (fWeight >= 1.0f) {
            m_xMovementOffsetPosition = Asura_Maths::ZeroVector3;
            m_xMovementOffsetQuat = Asura_Maths::IdentityQuat;
            return true;
        }
        m_xMovementOffsetPosition.Lerp(Asura_Maths::ZeroVector3, fWeight);
        m_xMovementOffsetQuat.Slerp(Asura_Maths::IdentityQuat, fWeight);
        return true;
    }
    return false;
}

// Takes a rest frame's position and orientation.
inline Asura_Hierarchy_TweenStore_BoneData &
Asura_Hierarchy_TweenStore_BoneData::operator=(const Asura_Hierarchy_Bone_RestFrame &xRestFrame)
{
    m_xPosition = xRestFrame.Position;
    m_xOrientation = xRestFrame.Quat;
    return *this;
}

inline void Asura_Hierarchy_TweenStore_BoneData::GetPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = m_xPosition;
}

inline void Asura_Hierarchy_TweenStore_BoneData::GetOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    m_xOrientation.ToMatrix(xOrientation);
}

inline bool Asura_AnimationController_Animation::IsDelta() const
{
    return m_pxAnimation && m_pxAnimation->IsDeltaAnimation;
}

// Looks the animation up, resets the timers to the start (end when reversed). False if not loaded.
bool Asura_AnimationController_Animation::InitialiseAnimation()
{
    if (!m_uAnimationHash) {
        m_fDuration = 0.0f;
        m_fOneOverDuration = 0.0f;
    } else {
        m_pxAnimation = Asura_Animation_System::s_xHandler.GetAnimByHash(m_uAnimationHash);
        if (!m_pxAnimation)
            return false;
        m_fDuration = m_pxAnimation->Duration;
        m_fOneOverDuration = m_fDuration > 0.0f ? 1.0f / m_fDuration : 0.0f;
    }
    m_fTimeDelay = 0.0f;
    m_fParametricStartTime = 0.0f;
    m_fParametricEndTime = 1.0f;
    m_fParametricTimer = 0.0f;
    m_fParametricTargetTime = 0.0f;
    m_bHasParametricTargetTime = false;
    m_fTimeUntilFinished = m_fDuration;
    m_fAnimPlayed = !IsReversed() ? 0.0f : 1.0f;
    m_fOldAnimPlayed = m_fAnimPlayed;
    return true;
}

// Requests a state change for the next timer update; false if not allowed from the current state.
bool Asura_AnimationController_Animation::ChangeState(const State eNewState)
{
    switch (eNewState) {
    case PAUSED:
        switch (m_eNewState) {
        case INVALID:
            if (m_eCurrentState == PLAYING) {
                m_eNewState = eNewState;
                return true;
            }
            return false;
        case PAUSED:
        case PLAYING:
            m_eNewState = eNewState;
            return true;
        }
        return false;
    case PLAYING:
        switch (m_eNewState) {
        case INVALID:
            if (m_eCurrentState == PAUSED || m_eCurrentState == FINISHED) {
                m_eNewState = eNewState;
                return true;
            }
            return false;
        case PAUSED:
        case PLAYING:
        case FINISHED:
            m_eNewState = eNewState;
            return true;
        }
        return false;
    case FINISHED:
        switch (m_eNewState) {
        case INVALID:
            m_eNewState = eNewState;
            return true;
        case PAUSED:
        case PLAYING:
        case FINISHED:
            m_eNewState = eNewState;
            return true;
        }
        return false;
    }
    return false;
}

// Part of the animation played (parametric timer in its window, stopped at a target time, reversed if needed) and the
// time left until it finishes.
void Asura_AnimationController_Animation::UpdateAnimPlayed()
{
    float fTimer = Asura_Maths::ClampToRange(m_fParametricTimer, m_fParametricStartTime, m_fParametricEndTime);
    if (m_bHasParametricTargetTime && fTimer > m_fParametricTargetTime)
        fTimer = m_fParametricTargetTime;
    if (!IsReversed()) {
        m_fOldAnimPlayed = m_fAnimPlayed;
        m_fAnimPlayed = fTimer;
    } else {
        m_fOldAnimPlayed = m_fAnimPlayed;
        m_fAnimPlayed = 1.0f - fTimer;
    }
    if (m_bHasParametricTargetTime) {
        if (m_fParametricStartTime == 0.0f && m_fParametricEndTime == 1.0f) {
            m_fTimeUntilFinished = m_fDuration * (m_fParametricTargetTime - m_fAnimPlayed);
        } else {
            float fTimeLeft;
            if (m_fParametricTargetTime < m_fParametricEndTime) {
                fTimeLeft = m_fParametricTargetTime - m_fAnimPlayed;
            } else {
                fTimeLeft = m_fParametricEndTime - m_fAnimPlayed;
                float fLoops = (float)(int)m_fParametricTargetTime;
                if (fLoops > 1.0f)
                    fTimeLeft += (fLoops - 1.0f) * (m_fParametricEndTime - m_fParametricStartTime);
                float fTarget = m_fParametricTargetTime - fLoops;
                fTimeLeft += Asura_Maths::ClampToRange(fTarget - m_fParametricStartTime, 0.0f,
                                                       m_fParametricEndTime - m_fParametricStartTime);
            }
            m_fTimeUntilFinished = fTimeLeft * m_fDuration;
        }
        if (m_fTimeUntilFinished < 0.0f)
            m_fTimeUntilFinished = 0.0f;
    } else {
        m_fTimeUntilFinished = !IsLooped() ? m_fDuration * (1.0f - m_fAnimPlayed) : 1.0e30f;
    }
}

// Anim's bounding box, or the skin's rest box turned by the root bone's orientation and moved to its position.
bool Asura_AnimationController_Animation::CalculateBoundingBox(const Asura_Hierarchy_Skin &xSkin,
                                                               const Asura_Hierarchy_Tween &xTweenStore,
                                                               Asura_Bounding_Box &xBB) const
{
    const Asura_Bounding_Box *pxAnimBB = !m_pxAnimation ? 0 : m_pxAnimation->GetBB();
    if (!pxAnimBB) {
        Asura_Bounding_Box xTempBB1 = xSkin.m_xBB;
        Asura_Matrix_3x3 xRootOrientation;
        xTweenStore.m_pxBoneData[0].GetOrientation(xRootOrientation);
        Asura_Vector_3 xRootPosition;
        xTweenStore.m_pxBoneData[0].GetPosition(xRootPosition);
        Asura_Bounding_Box xTempBB2;
        xTempBB1.Displace(-xSkin.BoneRestPosition[0]);
        xTempBB2.FromOBB(xTempBB1, xSkin.BoneRestOrientation[0], false);
        xBB.FromOBB(xTempBB2, xRootOrientation, false);
        xBB.Displace(xRootPosition);
    } else {
        xBB = *pxAnimBB;
    }
    return true;
}

// One bone at the current time, relative to its parent: scaled to the skin's bone length, made absolute for shared
// delta animations, mirrored if needed. No animation: the skin's rest pose.
bool Asura_AnimationController_Animation::CalculateBoneRelativeData(const Asura_Hierarchy_Skin &xSkin,
                                                                    const unsigned int uBone,
                                                                    Asura_Hierarchy_Bone_RestFrame &xOutput) const
{
    bool bMirrored = (m_uFlags & 0x40000) != 0;
    unsigned int uSourceBone = bMirrored ? xSkin.GetMirroredBone(uBone) : uBone;
    if (!m_pxAnimation) {
        xOutput = xSkin.BoneRestPose[uSourceBone];
        if (bMirrored)
            xSkin.ApplyMirroring(uSourceBone, false, xOutput.Quat, xOutput.Position);
        return true;
    }
    if (!m_pxAnimation->GetNumberOfKeyFrames(uSourceBone))
        return false;
    if (m_fAnimPlayed == 0.0f) {
        m_pxAnimation->GetKeyFrameQuat(xOutput.Quat, uSourceBone, 0);
        xOutput.Position = m_pxAnimation->GetKeyFramePosition(uSourceBone, 0);
    } else {
        m_pxAnimation->GetRelativeBonePosition(uSourceBone, m_fAnimPlayed, &xOutput.Position, &xOutput.Quat);
    }
    if (m_pxAnimation->BoneLengths) {
        float fLength = m_pxAnimation->BoneLengths[uSourceBone];
        if (fLength > 0.01f)
            xOutput.Position *= xSkin.BoneRestPose[uSourceBone].Position.Magnitude() / fLength;
    }
    if (m_pxAnimation->m_bSharedAnimDeltaPos) {
        if (m_pxAnimation->m_bSharedAnimDeltaOrient) {
            xOutput.Quat = xSkin.BoneRestPose[uSourceBone].Quat * xOutput.Quat;
            xSkin.BoneRestPose[uSourceBone].Quat.RotateVector(xOutput.Position, xOutput.Position);
        }
        xOutput.Position += xSkin.BoneRestPose[uSourceBone].Position;
    }
    if (bMirrored)
        xSkin.ApplyMirroring(uSourceBone, m_pxAnimation->IsDeltaAnimation, xOutput.Quat, xOutput.Position);
    return true;
}

Asura_AnimationController_Animation::Asura_AnimationController_Animation(const unsigned int uControllerHash,
                                                                         const unsigned int uFlags,
                                                                         const unsigned int uPriority,
                                                                         const unsigned int uAnimationHash)
    : Asura_AnimationController(uControllerHash, uFlags, uPriority), m_uAnimationHash(uAnimationHash),
      m_pxAnimation(0), m_eCurrentState(PAUSED), m_eNewState(INVALID), m_fDuration(0.0f), m_fOneOverDuration(0.0f),
      m_fTimeDelay(0.0f), m_fParametricStartTime(0.0f), m_fParametricEndTime(1.0f), m_fParametricTimer(0.0f),
      m_fParametricTargetTime(0.0f), m_bHasParametricTargetTime(false), m_fAnimPlayed(0.0f), m_fOldAnimPlayed(0.0f),
      m_fTimeUntilFinished(0.0f)
{
    InitialiseAnimation();
}

// Leaves the animation's controller tree.
Asura_AnimationController_Animation::~Asura_AnimationController_Animation()
{
    m_pxAsuraAnimation->m_xControllerAnimationContainer.DeleteNodeByHash(m_uControllerHash);
}

#pragma dont_inline on
// Blends root bone and bounding box (plus the anim's vel, angular vel and movement offset) into the tween store;
// added for delta animations, interpolated otherwise.
unsigned Asura_AnimationController_Animation::BlendBoundingBox(const Asura_Hierarchy_Skin &xSkin, float fWeight,
                                                               Asura_Hierarchy_Tween *pxToTweenStore)
{
    bool bDontTweenRootOrientation = (m_uFlags & 0x200000) != 0;
    bool bDontTweenRootPosition = (m_uFlags & 0x100000) != 0;
    bool bReversed = (m_uFlags & 0x20000) != 0;
    bool bMirrored = (m_uFlags & 0x40000) != 0;
    Asura_Hierarchy_Bone_RestFrame xTempRestFrame;
    Asura_Bounding_Box xBB;
    pxToTweenStore->PreFetchBoneData(0);
    if (IsDelta()) {
        if (CalculateBoneRelativeData(xSkin, 0, xTempRestFrame)) {
            pxToTweenStore->EnsureBonePositionValid(0, xSkin);
            if (bDontTweenRootOrientation)
                pxToTweenStore->AddBoneData(0, xTempRestFrame.Quat, 1.0f);
            else
                pxToTweenStore->AddBoneData(0, xTempRestFrame.Quat, fWeight);
            if (bDontTweenRootPosition)
                pxToTweenStore->AddBoneData(0, xTempRestFrame.Position, 1.0f);
            else
                pxToTweenStore->AddBoneData(0, xTempRestFrame.Position, fWeight);
            CalculateBoundingBox(xSkin, *pxToTweenStore, xBB);
            pxToTweenStore->AddBoundingBox(xBB, fWeight);
            pxToTweenStore->SetBonePositionValid(0);
            if (m_pxAnimation) {
                if (m_uFlags & 0x400000) {
                    Asura_Vector_3 xVelocity;
                    if (m_pxAnimation->GetVelocity(&xSkin, m_fAnimPlayed, m_fDuration, &xVelocity, bMirrored, bReversed))
                        pxToTweenStore->AddVelocity(xVelocity, fWeight);
                }
                if (m_uFlags & 0x800000) {
                    Asura_Vector_3 xAxis;
                    float fAngle;
                    if (m_pxAnimation->GetAngularVelocity(m_fAnimPlayed, m_fDuration, &xAxis, &fAngle, bMirrored,
                                                          bReversed))
                        pxToTweenStore->AddAngularVelocity(xAxis, fAngle, fWeight);
                }
                if (m_uFlags & 0x1000000) {
                    Asura_Vector_3 xPosition;
                    Asura_Quat xQuat;
                    if (m_pxAnimation->GetMovementOffset(&xSkin, m_fAnimPlayed, &xPosition, &xQuat, bMirrored))
                        pxToTweenStore->AddMovementOffset(xPosition, xQuat, fWeight);
                }
            }
        }
    } else if (CalculateBoneRelativeData(xSkin, 0, xTempRestFrame)) {
        if (fWeight < 1.0f && (!bDontTweenRootOrientation || !bDontTweenRootPosition))
            pxToTweenStore->EnsureBonePositionValid(0, xSkin);
        if (bDontTweenRootOrientation)
            pxToTweenStore->BlendBoneData(0, xTempRestFrame.Quat, 1.0f);
        else
            pxToTweenStore->BlendBoneData(0, xTempRestFrame.Quat, fWeight);
        if (bDontTweenRootPosition)
            pxToTweenStore->BlendBoneData(0, xTempRestFrame.Position, 1.0f);
        else
            pxToTweenStore->BlendBoneData(0, xTempRestFrame.Position, fWeight);
        CalculateBoundingBox(xSkin, *pxToTweenStore, xBB);
        pxToTweenStore->BlendBoundingBox(xBB, fWeight);
        pxToTweenStore->SetBonePositionValid(0);
        if (m_pxAnimation) {
            if (!(m_uFlags & 0x400000)) {
                pxToTweenStore->BlendEmptyVelocity(fWeight);
            } else {
                Asura_Vector_3 xVelocity;
                if (m_pxAnimation->GetVelocity(&xSkin, GetAdjustedAnimPlayed(), m_fDuration, &xVelocity, bMirrored,
                                               bReversed))
                    pxToTweenStore->BlendVelocity(xVelocity, fWeight);
                else
                    pxToTweenStore->BlendEmptyVelocity(fWeight);
            }
            if (!(m_uFlags & 0x800000)) {
                pxToTweenStore->BlendEmptyAngularVelocity(fWeight);
            } else {
                Asura_Vector_3 xAxis;
                float fAngle;
                if (m_pxAnimation->GetAngularVelocity(GetAdjustedAnimPlayed(), m_fDuration, &xAxis, &fAngle, bMirrored,
                                                      bReversed))
                    pxToTweenStore->BlendAngularVelocity(xAxis, fAngle, fWeight);
                else
                    pxToTweenStore->BlendEmptyAngularVelocity(fWeight);
            }
            if (!(m_uFlags & 0x1000000)) {
                pxToTweenStore->BlendEmptyMovementOffset(fWeight);
            } else {
                Asura_Vector_3 xPosition;
                Asura_Quat xQuat;
                if (m_pxAnimation->GetMovementOffset(&xSkin, m_fAnimPlayed, &xPosition, &xQuat, bMirrored))
                    pxToTweenStore->BlendMovementOffset(xPosition, xQuat, fWeight);
                else
                    pxToTweenStore->BlendEmptyMovementOffset(fWeight);
            }
        }
    }
    return 1;
}

// Blends bones uFirstBone..uLastBone (at most the animation's last bone) into the tween store.
unsigned Asura_AnimationController_Animation::BlendBoneData(const Asura_Hierarchy_Skin &xSkin, unsigned uFirstBone,
                                                            unsigned uLastBone, float fWeight,
                                                            Asura_Hierarchy_Tween *pxToTweenStore)
{
    bool bDontTweenRootOrientation = (m_uFlags & 0x200000) != 0;
    bool bDontTweenRootPosition = (m_uFlags & 0x100000) != 0;
    Asura_Hierarchy_Bone_RestFrame xTempRestFrame;
    unsigned int uLastValidBone = uLastBone;
    if (m_pxAnimation)
        uLastValidBone = Asura_Maths::Min(uLastBone, m_pxAnimation->NumberOfBones - 1);
    if (IsDelta()) {
        pxToTweenStore->PreFetchBoneData(uFirstBone);
        for (unsigned int uBone = uFirstBone; uBone <= uLastValidBone; uBone++) {
            if (uBone < uLastValidBone)
                pxToTweenStore->PreFetchBoneData(uBone + 1);
            if (CalculateBoneRelativeData(xSkin, uBone, xTempRestFrame)) {
                pxToTweenStore->EnsureBonePositionValid(uBone, xSkin);
                if (uBone == 0 && bDontTweenRootOrientation)
                    pxToTweenStore->AddBoneData(uBone, xTempRestFrame.Quat, 1.0f);
                else
                    pxToTweenStore->AddBoneData(uBone, xTempRestFrame.Quat, fWeight);
                if (bDontTweenRootPosition && uBone == 0)
                    pxToTweenStore->AddBoneData(uBone, xTempRestFrame.Position, 1.0f);
                else
                    pxToTweenStore->AddBoneData(uBone, xTempRestFrame.Position, fWeight);
                pxToTweenStore->SetBonePositionValid(uBone);
            }
        }
    } else {
        pxToTweenStore->PreFetchBoneData(uFirstBone);
        for (unsigned int uBone = uFirstBone; uBone <= uLastValidBone; uBone++) {
            if (uBone < uLastValidBone)
                pxToTweenStore->PreFetchBoneData(uBone + 1);
            if (CalculateBoneRelativeData(xSkin, uBone, xTempRestFrame)) {
                if (fWeight < 1.0f && (uBone != 0 || !bDontTweenRootOrientation || !bDontTweenRootPosition))
                    pxToTweenStore->EnsureBonePositionValid(uBone, xSkin);
                if (bDontTweenRootOrientation && uBone == 0)
                    pxToTweenStore->BlendBoneData(uBone, xTempRestFrame.Quat, 1.0f);
                else
                    pxToTweenStore->BlendBoneData(uBone, xTempRestFrame.Quat, fWeight);
                if (bDontTweenRootPosition && uBone == 0)
                    pxToTweenStore->BlendBoneData(uBone, xTempRestFrame.Position, 1.0f);
                else
                    pxToTweenStore->BlendBoneData(uBone, xTempRestFrame.Position, fWeight);
                pxToTweenStore->SetBonePositionValid(uBone);
            }
        }
    }
    return 1;
}
#pragma dont_inline reset

// Play / pause / stop requests. Messages 3 and 4 finish a controller that may be stopped (4 also the one before it);
// message 5 syncs the timer to another controller animation.
bool Asura_AnimationController_Animation::HandleMessage(unsigned uType, void *pvUserData)
{
    switch (uType) {
    case 0:
        Play();
        return true;
    case 1:
        Pause();
        return true;
    case 2:
        Stop();
        return true;
    case 3:
        if (!(m_uFlags & 0xA))
            return false;
        m_uFlags |= 2;
        Stop();
        return true;
    case 4:
        if (!(m_uFlags & 0xA))
            return false;
        m_uFlags |= 2;
        Stop();
        if (m_pxBlendToPreviousController && m_pxBlendToPreviousController->m_pxPreviousController)
            m_pxBlendToPreviousController->m_pxPreviousController->HandleMessage(4, 0);
        return true;
    case 5: {
        Asura_AnimationController_Animation *pxSyncTo =
            m_pxAsuraAnimation->GetControllerAnimationFromHash(*(unsigned int *)pvUserData);
        if (pxSyncTo) {
            SetParametricTimer(pxSyncTo->GetParametricTimer(), true);
            HandleMessage(1, 0);
        } else if (IsPaused()) {
            HandleMessage(0, 0);
        }
        return true;
    }
    }
    return false;
}

// Applies a requested state change, runs the delay and the parametric timer (loop, stop at the end or at the target
// time), updates the part played.
void Asura_AnimationController_Animation::UpdateTimers(float fTimeStep, bool bIgnoreTimerFrameStamp)
{
    if (m_eNewState != INVALID) {
        switch (m_eNewState) {
        case PAUSED:
        case FINISHED:
            m_eCurrentState = m_eNewState;
            m_eNewState = INVALID;
            break;
        case PLAYING:
            m_eCurrentState = m_eNewState;
            m_eNewState = INVALID;
            break;
        default:
            m_eNewState = INVALID;
            return;
        }
    }
    if (IsPlaying()) {
        float fModifiedTimeStep = fTimeStep;
        if (m_fTimeDelay > 0.0f) {
            if (m_fTimeDelay < fModifiedTimeStep) {
                fModifiedTimeStep -= m_fTimeDelay;
                m_fTimeDelay = 0.0f;
            } else {
                m_fTimeDelay -= fModifiedTimeStep;
                fModifiedTimeStep = 0.0f;
            }
        }
        if (m_fTimeDelay <= 0.0f) {
            float fParametricTimeStep = fModifiedTimeStep * m_fOneOverDuration;
            m_fParametricTimer += fParametricTimeStep;
            if (m_fParametricTimer >= m_fParametricEndTime) {
                if (IsLooped() || m_bHasParametricTargetTime) {
                    float fParametricLength = m_fParametricEndTime - m_fParametricStartTime;
                    if (fParametricLength) {
                        float fLoops =
                            (float)(int)((m_fParametricTimer - m_fParametricStartTime) / fParametricLength);
                        m_fParametricTimer -= fLoops * fParametricLength;
                        m_fParametricTimer = Asura_Maths::ClampToRange(m_fParametricTimer, m_fParametricStartTime,
                                                                       m_fParametricEndTime);
                        if (m_bHasParametricTargetTime)
                            m_fParametricTargetTime -= fLoops;
                    } else {
                        if (m_bHasParametricTargetTime)
                            m_fParametricTimer = m_fParametricTargetTime;
                        else
                            m_fParametricTimer = m_fParametricStartTime;
                    }
                } else {
                    ChangeState(FINISHED);
                    m_fParametricTimer = m_fParametricEndTime;
                }
            }
            if (m_bHasParametricTargetTime && m_fParametricTimer >= m_fParametricTargetTime) {
                m_fParametricTimer = (float)fmod(m_fParametricTargetTime, 1.0);
                if (m_fParametricTimer < 0.0f)
                    m_fParametricTimer += 1.0f;
                ChangeState(FINISHED);
            }
        }
    }
    UpdateAnimPlayed();
}

// A negative delay starts the animation that far in instead of waiting.
void Asura_AnimationController_Animation::SetTimeDelay(const float fTimeDelay)
{
    if (fTimeDelay < 0.0f) {
        float fParametricTimeDelay = -fTimeDelay * m_fOneOverDuration;
        if (m_bHasParametricTargetTime) {
            float fWindowModulus = m_fParametricEndTime - m_fParametricStartTime;
            if (fWindowModulus) {
                m_fParametricTimer += fParametricTimeDelay;
                if (m_fParametricTimer >= m_fParametricEndTime) {
                    float fLoops = (float)(int)((m_fParametricTimer - m_fParametricStartTime) / fWindowModulus);
                    m_fParametricTimer -= fLoops * fWindowModulus;
                    m_fParametricTimer =
                        Asura_Maths::ClampToRange(m_fParametricTimer, m_fParametricStartTime, m_fParametricEndTime);
                    m_fParametricTargetTime -= fLoops;
                }
                if (m_fParametricTimer >= m_fParametricTargetTime) {
                    m_fParametricTimer = (float)fmod(m_fParametricTargetTime, 1.0);
                    if (m_fParametricTimer < 0.0f)
                        m_fParametricTimer += 1.0f;
                }
            }
        } else if (IsLooped()) {
            m_fParametricTimer = m_fParametricStartTime +
                                 (float)fmod(fParametricTimeDelay, m_fParametricEndTime - m_fParametricStartTime);
        } else if (fParametricTimeDelay < m_fParametricStartTime) {
            m_fParametricTimer = m_fParametricStartTime;
        } else if (fParametricTimeDelay > m_fParametricEndTime) {
            m_fParametricTimer = m_fParametricEndTime;
        } else {
            m_fParametricTimer = fParametricTimeDelay;
        }
        m_fTimeDelay = 0.0f;
        UpdateAnimPlayed();
    } else {
        m_fTimeDelay = fTimeDelay;
    }
}

void Asura_AnimationController_Animation::SetDuration(const float fDuration)
{
    if (fDuration <= 0.0f)
        return;
    m_fDuration = fDuration;
    m_fOneOverDuration = 1.0f / fDuration;
}

// The duration that plays the animation's movement at the given speed on this skin.
void Asura_AnimationController_Animation::SetDurationFromSpeed(const Asura_Hierarchy_Skin *pxSkin, const float fSpeed)
{
    if (m_pxAnimation && fSpeed != 0.0f && m_pxAnimation->Speed != 0.0f) {
        float fDuration = m_pxAnimation->Duration * m_pxAnimation->Speed * m_pxAnimation->GetMovementScale(pxSkin) / fSpeed;
        SetDuration(fDuration);
    }
}

void Asura_AnimationController_Animation::SetParametricStartTime(const float fTime)
{
    if (fTime > m_fParametricEndTime)
        return;
    m_fParametricStartTime = fTime;
}

void Asura_AnimationController_Animation::SetParametricEndTime(const float fTime)
{
    if (fTime < m_fParametricStartTime)
        return;
    m_fParametricEndTime = fTime;
}

// Moves the timer (0..1). bPlayToTime keeps the old part played so the frame's flags and sounds cover the jump.
void Asura_AnimationController_Animation::SetParametricTimer(const float fTime, const bool bPlayToTime)
{
    if (fTime < 0.0f)
        return;
    if (fTime > 1.0f)
        return;
    m_fParametricTimer = fTime;
    UpdateAnimPlayed();
    if (!bPlayToTime)
        m_fOldAnimPlayed = m_fAnimPlayed;
}

void Asura_AnimationController_Animation::SetParametricTargetTime(const float fTime)
{
    m_fParametricTargetTime = fTime;
    m_bHasParametricTargetTime = true;
}

// The flags of every interval of the animation passed since the last update.
int Asura_AnimationController_Animation::GetFlagsForLastFrame() const
{
    if (!m_pxAnimation)
        return 0;
    const Asura_Animation_Flag_Interval *pxInterval = m_pxAnimation->AnimationFlags;
    int iResult = 0;
    if (m_fOldAnimPlayed == m_fAnimPlayed) {
        for (int i = 0; i < m_pxAnimation->NumberOfAnimationFlags; i++, pxInterval++) {
            float fIntervalStart = pxInterval->StartTime;
            float fIntervalEnd = pxInterval->EndTime;
            int iIntervalFlag = pxInterval->Flag;
            if (m_fAnimPlayed >= fIntervalStart && m_fAnimPlayed <= fIntervalEnd && fIntervalStart != fIntervalEnd)
                iResult |= iIntervalFlag;
        }
    } else if (IsReversed()) {
        for (int i = 0; i < m_pxAnimation->NumberOfAnimationFlags; i++, pxInterval++) {
            float fIntervalStart = pxInterval->StartTime;
            float fIntervalEnd = pxInterval->EndTime;
            int iIntervalFlag = pxInterval->Flag;
            if (fIntervalStart != fIntervalEnd || fIntervalStart != m_fAnimPlayed || m_eNewState == FINISHED) {
                if (m_fAnimPlayed > m_fOldAnimPlayed) {
                    if (IntervalIntersects(m_fOldAnimPlayed, m_fParametricStartTime, fIntervalStart, fIntervalEnd) ||
                        IntervalIntersects(m_fParametricEndTime, m_fAnimPlayed, fIntervalStart, fIntervalEnd))
                        iResult |= iIntervalFlag;
                } else if (IntervalIntersects(m_fAnimPlayed, m_fOldAnimPlayed, fIntervalStart, fIntervalEnd)) {
                    iResult |= iIntervalFlag;
                }
            }
        }
    } else {
        for (int i = 0; i < m_pxAnimation->NumberOfAnimationFlags; i++, pxInterval++) {
            float fIntervalStart = pxInterval->StartTime;
            float fIntervalEnd = pxInterval->EndTime;
            int iIntervalFlag = pxInterval->Flag;
            if (fIntervalStart != fIntervalEnd || fIntervalStart != m_fAnimPlayed || m_eNewState == FINISHED) {
                if (m_fAnimPlayed < m_fOldAnimPlayed) {
                    if (IntervalIntersects(m_fOldAnimPlayed, m_fParametricEndTime, fIntervalStart, fIntervalEnd) ||
                        IntervalIntersects(m_fParametricStartTime, m_fAnimPlayed, fIntervalStart, fIntervalEnd))
                        iResult |= iIntervalFlag;
                } else if (IntervalIntersects(m_fOldAnimPlayed, m_fAnimPlayed, fIntervalStart, fIntervalEnd)) {
                    iResult |= iIntervalFlag;
                }
            }
        }
    }
    return iResult;
}

// Plays the anim's sounds passed since the last update, at the root bone (or the animation's position).
void Asura_AnimationController_Animation::PlaySoundsForLastFrame() const
{
    if (!m_pxAnimation)
        return;
    Asura_Vector_3 xPosition;
    if (!m_pxAsuraAnimation->GetBoneLocation(0, &xPosition, 0, true))
        xPosition = m_pxAsuraAnimation->GetPosition();
    const Asura_Animation_Sound *pxSound = m_pxAnimation->m_pxAnimationSounds;
    if (m_fOldAnimPlayed == m_fAnimPlayed)
        return;
    if (IsReversed()) {
        for (int i = 0; i < m_pxAnimation->m_iNumberOfAnimationSounds; i++, pxSound++) {
            float fTime = pxSound->m_fTime;
            int iSoundID = pxSound->m_iAnimSoundID;
            if (m_fAnimPlayed > m_fOldAnimPlayed) {
                if ((fTime >= m_fParametricStartTime && fTime <= m_fOldAnimPlayed) ||
                    (fTime > m_fAnimPlayed && fTime <= m_fParametricEndTime))
                    m_pxAsuraAnimation->PlaySound(iSoundID, *m_pxAnimation, xPosition);
            } else if ((fTime > m_fAnimPlayed && fTime <= m_fOldAnimPlayed) ||
                       (fTime == m_fAnimPlayed && fTime == m_fParametricEndTime && !IsLooped())) {
                m_pxAsuraAnimation->PlaySound(iSoundID, *m_pxAnimation, xPosition);
            }
        }
    } else {
        for (int i = 0; i < m_pxAnimation->m_iNumberOfAnimationSounds; i++, pxSound++) {
            float fTime = pxSound->m_fTime;
            int iSoundID = pxSound->m_iAnimSoundID;
            if (m_fAnimPlayed < m_fOldAnimPlayed) {
                if ((fTime >= m_fOldAnimPlayed && fTime <= m_fParametricEndTime) ||
                    (fTime >= m_fParametricStartTime && fTime < m_fAnimPlayed))
                    m_pxAsuraAnimation->PlaySound(iSoundID, *m_pxAnimation, xPosition);
            } else if ((fTime >= m_fOldAnimPlayed && fTime < m_fAnimPlayed) ||
                       (fTime == m_fAnimPlayed && fTime == m_fParametricEndTime && !IsLooped())) {
                m_pxAsuraAnimation->PlaySound(iSoundID, *m_pxAnimation, xPosition);
            }
        }
    }
}

// Part played wrapped into 0..1 for looped animations, else clamped.
float Asura_AnimationController_Animation::GetAdjustedAnimPlayed() const
{
    if (IsLooped()) {
        float fAnimPlayed = (float)fmod(m_fAnimPlayed, 1.0);
        if (fAnimPlayed < 0.0f)
            return 1.0f + fAnimPlayed;
        return fAnimPlayed;
    }
    return Asura_Maths::ClampToRange(m_fAnimPlayed, 0.0f, 1.0f);
}

// Same controller (plus a copy of its blend) made in another animation, with this one's state and timers.
void Asura_AnimationController_Animation::Duplicate(Asura_Animation *pxDestAnimation) const
{
    Asura_AnimationController_Animation *pxNewAnimController = pxDestAnimation->CreateControllerAnimation(
        m_uControllerHash, m_uFlags, m_uPriority, m_uAnimationHash,
        m_pxBlendToPreviousController ? m_pxBlendToPreviousController->Duplicate() : 0,
        pxDestAnimation->GetControllerGroupFromHash(m_uParentControllerHash));
    pxNewAnimController->m_eCurrentState = m_eCurrentState;
    pxNewAnimController->m_eNewState = m_eNewState;
    pxNewAnimController->m_fDuration = m_fDuration;
    pxNewAnimController->m_fOneOverDuration = m_fOneOverDuration;
    pxNewAnimController->m_fTimeDelay = m_fTimeDelay;
    pxNewAnimController->m_fParametricStartTime = m_fParametricStartTime;
    pxNewAnimController->m_fParametricEndTime = m_fParametricEndTime;
    pxNewAnimController->m_fParametricTimer = m_fParametricTimer;
    pxNewAnimController->m_fParametricTargetTime = m_fParametricTargetTime;
    pxNewAnimController->m_bHasParametricTargetTime = m_bHasParametricTargetTime;
    pxNewAnimController->m_fAnimPlayed = m_fAnimPlayed;
    pxNewAnimController->m_fOldAnimPlayed = m_fOldAnimPlayed;
    pxNewAnimController->m_fTimeUntilFinished = m_fTimeUntilFinished;
}
