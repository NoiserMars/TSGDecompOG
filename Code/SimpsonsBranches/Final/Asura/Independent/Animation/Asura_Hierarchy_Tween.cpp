// Hierarchy tweens: one sample per bone (pos and orientation) with a valid bit per bone, plus the bounding box (bone
// 0's bit). Add accumulates a weighted sample into another tween (pos scaled and added, orientation turned by the
// sample's rotation scaled from identity). Blend interpolates towards it (linear pos, slerped orientation). Both copy
// the sample when the target has none yet.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Hierarchy_Tween.h"
#include "Asura_Hierarchy.h"
#include "Asura_Maths.h"
#include "Asura_Vector_3.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Quat_Rotation.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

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
    x = x * (1.0f - fT) + xOther.x * fT;
    y = y * (1.0f - fT) + xOther.y * fT;
    z = z * (1.0f - fT) + xOther.z * fT;
}

// Spherical interpolation from this quaternion towards xInput2.
inline void Asura_Quat::Slerp(const Asura_Quat &xInput2, float fDist)
{
    Asura_Quat xTempQuat = *this;
    Slerp(xTempQuat, xInput2, fDist);
}

// Adds a bone sample scaled by the weight, or interpolates towards it.
inline void Asura_Hierarchy_TweenStore_BoneData::AddBoneData(const Asura_Hierarchy_TweenStore_BoneData &xBoneData,
                                                             const float fWeight)
{
    m_xPosition += xBoneData.m_xPosition * fWeight;
    m_xOrientation = m_xOrientation * xBoneData.m_xOrientation.ScaleRotation(fWeight);
}

inline Asura_Quat Asura_Quat::ScaleRotation(float fScale) const
{
    Asura_Quat xResult;
    xResult.NLerp(Asura_Maths::IdentityQuat, *this, fScale);
    return xResult;
}


inline void Asura_Hierarchy_TweenStore_BoneData::BlendBoneData(const Asura_Hierarchy_TweenStore_BoneData &xBoneData,
                                                               const float fWeight)
{
    m_xPosition.Lerp(xBoneData.m_xPosition, fWeight);
    m_xOrientation.Slerp(xBoneData.m_xOrientation, fWeight);
}

// Weighted blend of one value, keeping the ends exact.
static inline float BlendClamped(float fFrom, float fTo, float fWeight)
{
    if (fWeight <= 0.0f)
        return fFrom;
    if (fWeight >= 1.0f)
        return fTo;
    return fFrom * (1.0f - fWeight) + fTo * fWeight;
}

// Marks no bone valid. If the bone count changes, a new store is made and the tween reset (flags, box, vel, angular
// vel, movement offset, orientation).
void Asura_Hierarchy_Tween::SetNumberOfBones(const unsigned int uNumberOfBones)
{
    m_auBonePositionDataValid[0] = 0;
    m_auBonePositionDataValid[1] = 0;

    if (uNumberOfBones != m_uNumberOfBones) {
        delete[] m_pxBoneData;
        m_pxBoneData = 0;

        m_uFlags = 0;
        m_xBoundingBox.Zero();
        m_xVelocity.Zero();
        m_xAngularVelocityAxis = Asura_Vector_3(0.0f, 0.0f, 1.0f);
        m_fAngularVelocityAngle = 0.0f;
        m_xMovementOffsetPosition.Zero();
        m_xMovementOffsetQuat.Identity();

        m_pxBoneData = new Asura_Hierarchy_TweenStore_BoneData[uNumberOfBones];
        m_uNumberOfBones = uNumberOfBones;
    }
}

void Asura_Hierarchy_Tween::DeleteTweenStore()
{
    delete[] m_pxBoneData;
    m_pxBoneData = 0;
    m_uFlags = 0;
}

// Makes a store the source's size; copies the source's flags, values and every bone.
void Asura_Hierarchy_Tween::Copy(const Asura_Hierarchy_Tween *pxTween)
{
    delete[] m_pxBoneData;
    m_pxBoneData = new Asura_Hierarchy_TweenStore_BoneData[pxTween->m_uNumberOfBones];

    m_uFlags = pxTween->m_uFlags;
    m_xBoundingBox = pxTween->m_xBoundingBox;
    m_xVelocity = pxTween->m_xVelocity;
    m_xAngularVelocityAxis = pxTween->m_xAngularVelocityAxis;
    m_fAngularVelocityAngle = pxTween->m_fAngularVelocityAngle;
    m_xMovementOffsetPosition = pxTween->m_xMovementOffsetPosition;
    m_xMovementOffsetQuat = pxTween->m_xMovementOffsetQuat;

    for (unsigned int u = 0; u < m_uNumberOfBones; u++)
        m_pxBoneData[u] = pxTween->m_pxBoneData[u];
}

// Adds bones uFirstBone..uLastBone into xTween (copied where xTween has none).
void Asura_Hierarchy_Tween::AddBoneData(const unsigned int uFirstBone, const unsigned int uLastBone, const float fWeight,
                                        Asura_Hierarchy_Tween &xTween) const
{
    const Asura_Hierarchy_TweenStore_BoneData *pxSource = &m_pxBoneData[uFirstBone];
    Asura_Hierarchy_TweenStore_BoneData *pxTarget = &xTween.m_pxBoneData[uFirstBone];
    for (unsigned int uBone = uFirstBone; uBone <= uLastBone; uBone++, pxSource++, pxTarget++) {
        if (m_auBonePositionDataValid[uBone >> 5] & (1 << (uBone & 31))) {
            if (xTween.m_auBonePositionDataValid[uBone >> 5] & (1 << (uBone & 31))) {
                pxTarget->AddBoneData(*pxSource, fWeight);
            } else {
                *pxTarget = *pxSource;
                xTween.m_auBonePositionDataValid[uBone >> 5] |= 1 << (uBone & 31);
            }
        }
    }
}

// Same, interpolating.
void Asura_Hierarchy_Tween::BlendBoneData(const unsigned int uFirstBone, const unsigned int uLastBone, const float fWeight,
                                          Asura_Hierarchy_Tween &xTween) const
{
    const Asura_Hierarchy_TweenStore_BoneData *pxSource = &m_pxBoneData[uFirstBone];
    Asura_Hierarchy_TweenStore_BoneData *pxTarget = &xTween.m_pxBoneData[uFirstBone];
    for (unsigned int uBone = uFirstBone; uBone <= uLastBone; uBone++, pxSource++, pxTarget++) {
        if (m_auBonePositionDataValid[uBone >> 5] & (1 << (uBone & 31))) {
            if (xTween.m_auBonePositionDataValid[uBone >> 5] & (1 << (uBone & 31))) {
                pxTarget->BlendBoneData(*pxSource, fWeight);
            } else {
                *pxTarget = *pxSource;
                xTween.m_auBonePositionDataValid[uBone >> 5] |= 1 << (uBone & 31);
            }
        }
    }
}

// With bone 0's sample: adds the box in proportion plus bone 0 (or copies both).
void Asura_Hierarchy_Tween::AddBoundingBox(const float fWeight, Asura_Hierarchy_Tween &xTween) const
{
    if (m_auBonePositionDataValid[0] & 1) {
        const Asura_Hierarchy_TweenStore_BoneData *pxSource = m_pxBoneData;
        Asura_Hierarchy_TweenStore_BoneData *pxTarget = xTween.m_pxBoneData;
        if (xTween.m_auBonePositionDataValid[0] & 1) {
            for (unsigned int u = 0; u < 6; u++)
                xTween.m_xBoundingBox.m_fElement[u] += fWeight * m_xBoundingBox.m_fElement[u];
            pxTarget->AddBoneData(*pxSource, fWeight);
        } else {
            xTween.m_xBoundingBox = m_xBoundingBox;
            *pxTarget = *pxSource;
            xTween.m_auBonePositionDataValid[0] |= 1;
        }
    }
}

// Same, interpolating; weight clamped per element.
void Asura_Hierarchy_Tween::BlendBoundingBox(const float fWeight, Asura_Hierarchy_Tween &xTween) const
{
    if (m_auBonePositionDataValid[0] & 1) {
        const Asura_Hierarchy_TweenStore_BoneData *pxSource = m_pxBoneData;
        Asura_Hierarchy_TweenStore_BoneData *pxTarget = xTween.m_pxBoneData;
        if (xTween.m_auBonePositionDataValid[0] & 1) {
            for (unsigned int u = 0; u < 6; u++)
                xTween.m_xBoundingBox.m_fElement[u] =
                    BlendClamped(xTween.m_xBoundingBox.m_fElement[u], m_xBoundingBox.m_fElement[u], fWeight);
            pxTarget->BlendBoneData(*pxSource, fWeight);
        } else {
            xTween.m_xBoundingBox = m_xBoundingBox;
            *pxTarget = *pxSource;
            xTween.m_auBonePositionDataValid[0] |= 1;
        }
    }
}

// Bones without a sample take the skin's rest pose.
void Asura_Hierarchy_Tween::FillBoneDataWithRestPose(const unsigned int uFirstBone, const unsigned int uLastBone,
                                                     const Asura_Hierarchy_Skin &xSkin)
{
    const Asura_Hierarchy_Bone_RestFrame *pxRestFrame = &xSkin.BoneRestPose[uFirstBone];
    Asura_Hierarchy_TweenStore_BoneData *pxTarget = &m_pxBoneData[uFirstBone];
    for (unsigned int uBone = uFirstBone; uBone <= uLastBone; uBone++, pxRestFrame++, pxTarget++) {
        if (!(m_auBonePositionDataValid[uBone >> 5] & (1 << (uBone & 31)))) {
            pxTarget->SetPosition(pxRestFrame->Position);
            pxTarget->SetOrientation(pxRestFrame->Quat);
            m_auBonePositionDataValid[uBone >> 5] |= 1 << (uBone & 31);
        }
    }
}

// No bone 0 sample: takes the skin's box and bone 0's rest pose.
void Asura_Hierarchy_Tween::FillBoundingBoxWithRestPose(const Asura_Hierarchy_Skin &xSkin)
{
    if (!(m_auBonePositionDataValid[0] & 1)) {
        const Asura_Hierarchy_Bone_RestFrame *pxRestFrame = xSkin.BoneRestPose;
        Asura_Hierarchy_TweenStore_BoneData *pxTarget = m_pxBoneData;
        m_xBoundingBox = xSkin.m_xBB;
        pxTarget->SetPosition(pxRestFrame->Position);
        pxTarget->SetOrientation(pxRestFrame->Quat);
        m_auBonePositionDataValid[0] |= 1;
    }
}
