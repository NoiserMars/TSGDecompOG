#ifndef ASURA_HIERARCHY_TWEEN_H
#define ASURA_HIERARCHY_TWEEN_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat, Asura_Bounding_Box
#include "Asura_Hierarchy_TweenStore_BoneData.h"
class Asura_Hierarchy_Skin;
//-----------------------------------------------------------------------------
// Purpose: Tween store, one pose of a hierarchy.
//-----------------------------------------------------------------------------
// Per-bone position and orientation (each with a valid bit), bounding box, velocity, angular velocity, movement
// offset. Poses get added or blended into another store with a weight, or filled from a skin's rest pose.
class Asura_Hierarchy_Tween {
public:
    union {
        unsigned int m_uFlags;                              // 0x0
        struct {
            unsigned int m_uNumberOfBones : 16;
            unsigned int m_bPositionDataValid : 1;
            unsigned int m_bPositionDataInWorldspace : 1;
            unsigned int m_bTweenStartDataValid : 1;
            unsigned int m_bIsDelta : 1;
            unsigned int m_bHasVelocity : 1;
            unsigned int m_bHasAngularVelocity : 1;
            unsigned int m_bHasMovementOffset : 1;
        };
    };
    unsigned int m_auBonePositionDataValid[2];              // 0x4 one valid bit per bone
    Asura_Bounding_Box m_xBoundingBox;                      // 0xC
    Asura_Vector_3 m_xVelocity;                             // 0x24
    Asura_Vector_3 m_xAngularVelocityAxis;                  // 0x30
    float m_fAngularVelocityAngle;                          // 0x3C
    Asura_Vector_3 m_xMovementOffsetPosition;               // 0x40
    Asura_Quat m_xMovementOffsetQuat;                       // 0x4C
    Asura_Hierarchy_TweenStore_BoneData *m_pxBoneData;      // 0x5C the per-bone poses

    // Empty store: no bones; zero box, velocity and movement offset; angular velocity about z, angle 0.
    Asura_Hierarchy_Tween()
    {
        m_uFlags = 0;
        m_xBoundingBox.Zero();
        m_xVelocity.Zero();
        m_xAngularVelocityAxis = Asura_Vector_3(0.0f, 0.0f, 1.0f);
        m_fAngularVelocityAngle = 0.0f;
        m_xMovementOffsetPosition.Zero();
        m_xMovementOffsetQuat.Identity();
        m_pxBoneData = 0;
    }
    ~Asura_Hierarchy_Tween() { DeleteTweenStore(); }

    Asura_Hierarchy_TweenStore_BoneData &GetBoneData(const unsigned int uBone) { return m_pxBoneData[uBone]; }

    void SetNumberOfBones(const unsigned int uNumberOfBones);
    void PreFetchBoneData(const unsigned int uBone) {}
    void EnsureBonePositionValid(const unsigned int uBone, const Asura_Hierarchy_Skin &xSkin);
    void SetBonePositionValid(const unsigned int uBone);
    void AddBoneData(const unsigned int uBone, const Asura_Quat &xQuat, const float fWeight);
    void AddBoneData(const unsigned int uBone, const Asura_Vector_3 &xPosition, const float fWeight);
    void AddBoundingBox(const Asura_Bounding_Box &xBB, const float fWeight);
    void BlendBoneData(const unsigned int uBone, const Asura_Quat &xQuat, const float fWeight);
    void BlendBoneData(const unsigned int uBone, const Asura_Vector_3 &xPosition, const float fWeight);
    void BlendBoundingBox(const Asura_Bounding_Box &xBB, const float fWeight);
    unsigned int GetNumberOfBones() const { return m_uNumberOfBones; }
    void SetPositionDataValid(bool bValid) { m_bPositionDataValid = bValid; }
    void SetPositionDataInWorldspace(bool bInWorldspace) { m_bPositionDataInWorldspace = bInWorldspace; }
    void DeleteTweenStore();
    void Copy(const Asura_Hierarchy_Tween *pxTween);
    void AddBoneData(const unsigned int uFirstBone, const unsigned int uLastBone, const float fWeight,
                     Asura_Hierarchy_Tween &xTween) const;
    void BlendBoneData(const unsigned int uFirstBone, const unsigned int uLastBone, const float fWeight,
                       Asura_Hierarchy_Tween &xTween) const;
    void AddBoundingBox(const float fWeight, Asura_Hierarchy_Tween &xTween) const;
    void BlendBoundingBox(const float fWeight, Asura_Hierarchy_Tween &xTween) const;
    void FillBoneDataWithRestPose(const unsigned int uFirstBone, const unsigned int uLastBone,
                                  const Asura_Hierarchy_Skin &xSkin);
    void FillBoundingBoxWithRestPose(const Asura_Hierarchy_Skin &xSkin);
    void AddVelocity(const Asura_Vector_3 &xVelocity, const float fWeight);
    bool BlendEmptyVelocity(const float fWeight);
    void BlendVelocity(const Asura_Vector_3 &xVelocity, const float fWeight);
    void AddAngularVelocity(const Asura_Vector_3 &xAxis, const float fAngle, const float fWeight);
    bool BlendEmptyAngularVelocity(const float fWeight);
    void BlendAngularVelocity(const Asura_Vector_3 &xAxis, const float fAngle, const float fWeight);
    void AddMovementOffset(const Asura_Vector_3 &xPosition, const Asura_Quat &xQuat, const float fWeight);
    bool BlendEmptyMovementOffset(const float fWeight);
    void BlendMovementOffset(const Asura_Vector_3 &xPosition, const Asura_Quat &xQuat, const float fWeight);
    void AddVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const;
    void AddAngularVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const;
    void AddMovementOffset(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const;
    void BlendVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const;
    void BlendAngularVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const;
    void BlendMovementOffset(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const;
    // Velocity, if the store has one.
    bool GetVelocity(Asura_Vector_3 &xVelocity) const
    {
        if (m_bHasVelocity) {
            xVelocity = m_xVelocity;
            return true;
        }
        return false;
    }
    // Clears the velocity, angular velocity and movement offset flags.
    void ResetVelocityFlags()
    {
        m_bHasVelocity = false;
        m_bHasAngularVelocity = false;
        m_bHasMovementOffset = false;
    }
    // Weighted blend of one value; keeps the ends exact.
    static float BlendClamped(float fFrom, float fTo, float fWeight)
    {
        if (fWeight <= 0.0f)
            return fFrom;
        if (fWeight >= 1.0f)
            return fTo;
        float fInverseWeight = 1.0f - fWeight;
        return fFrom * fInverseWeight + fTo * fWeight;
    }
    // Tests the bone's valid bit (word uBone / 32, bit uBone % 32).
    bool IsBoneDataValid(const unsigned int uBone) const
    {
        return (m_auBonePositionDataValid[uBone >> 5] & (1 << (uBone & 31))) != 0;
    }
};
typedef char HierarchyTweenSize[sizeof(Asura_Hierarchy_Tween) == 96 ? 1 : -1];

// Adds a velocity scaled by the weight below 1. Store without one takes the scaled velocity.
inline void Asura_Hierarchy_Tween::AddVelocity(const Asura_Vector_3 &xVelocity, const float fWeight)
{
    if (m_bHasVelocity) {
        if (fWeight >= 1.0f)
            m_xVelocity += xVelocity;
        else
            m_xVelocity += xVelocity * fWeight;
    } else {
        m_xVelocity = xVelocity * fWeight;
        m_bHasVelocity = true;
    }
}

inline void Asura_Hierarchy_Tween::AddVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const
{
    if (m_bHasVelocity)
        xIntoTweenStore.AddVelocity(m_xVelocity, fWeight);
}

// Adds an angular velocity. Axis added (scaled below weight 1), angle blended; a store without one takes both
// scaled. Axis normalised afterwards.
inline void Asura_Hierarchy_Tween::AddAngularVelocity(const Asura_Vector_3 &xAxis, const float fAngle,
                                                      const float fWeight)
{
    if (m_bHasAngularVelocity) {
        if (fWeight >= 1.0f) {
            m_xAngularVelocityAxis += xAxis;
            m_fAngularVelocityAngle = fAngle;
        } else {
            m_xAngularVelocityAxis += xAxis * fWeight;
            m_fAngularVelocityAngle = BlendClamped(m_fAngularVelocityAngle, fAngle, fWeight);
        }
    } else {
        m_xAngularVelocityAxis = xAxis * fWeight;
        m_fAngularVelocityAngle = fAngle * fWeight;
        m_bHasAngularVelocity = true;
    }
    m_xAngularVelocityAxis.Normalise();
}

inline void Asura_Hierarchy_Tween::AddAngularVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const
{
    if (m_bHasAngularVelocity)
        xIntoTweenStore.AddAngularVelocity(m_xAngularVelocityAxis, m_fAngularVelocityAngle, fWeight);
}

// Adds a movement offset: position added, rotation applied after this one's, both scaled by the weight below 1.
// Without one, the scaled offset is taken.
inline void Asura_Hierarchy_Tween::AddMovementOffset(const Asura_Vector_3 &xPosition, const Asura_Quat &xOrientation,
                                                     const float fWeight)
{
    if (m_bHasMovementOffset) {
        if (fWeight >= 1.0f) {
            m_xMovementOffsetPosition += xPosition;
            m_xMovementOffsetQuat = m_xMovementOffsetQuat * xOrientation;
        } else {
            m_xMovementOffsetPosition += xPosition * fWeight;
            m_xMovementOffsetQuat = m_xMovementOffsetQuat * xOrientation.ScaleRotation(fWeight);
        }
    } else {
        m_xMovementOffsetPosition = xPosition * fWeight;
        m_xMovementOffsetQuat = xOrientation.ScaleRotation(fWeight);
        m_bHasMovementOffset = true;
    }
}

inline void Asura_Hierarchy_Tween::AddMovementOffset(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const
{
    if (m_bHasMovementOffset)
        xIntoTweenStore.AddMovementOffset(m_xMovementOffsetPosition, m_xMovementOffsetQuat, fWeight);
}

// Interpolates velocity towards another; store without one takes it scaled.
inline void Asura_Hierarchy_Tween::BlendVelocity(const Asura_Vector_3 &xVelocity, const float fWeight)
{
    if (m_bHasVelocity) {
        if (fWeight >= 1.0f)
            m_xVelocity = xVelocity;
        else
            m_xVelocity.Lerp(xVelocity, fWeight);
    } else {
        m_xVelocity = xVelocity * fWeight;
        m_bHasVelocity = true;
    }
}

inline void Asura_Hierarchy_Tween::BlendVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const
{
    if (m_bHasVelocity)
        xIntoTweenStore.BlendVelocity(m_xVelocity, fWeight);
    else
        xIntoTweenStore.BlendEmptyVelocity(fWeight);
}

// Interpolates the angular velocity's angle towards zero; false if the store has none.
inline bool Asura_Hierarchy_Tween::BlendEmptyAngularVelocity(const float fWeight)
{
    if (m_bHasAngularVelocity) {
        if (fWeight >= 1.0f) {
            m_fAngularVelocityAngle = 0.0f;
            return true;
        }
        m_fAngularVelocityAngle = BlendClamped(m_fAngularVelocityAngle, 0.0f, fWeight);
        return true;
    }
    return false;
}

// Interpolates angular velocity towards another (axis linearly, angle clamped). Store without one takes both
// scaled; axis normalised afterwards.
inline void Asura_Hierarchy_Tween::BlendAngularVelocity(const Asura_Vector_3 &xAxis, const float fAngle,
                                                        const float fWeight)
{
    if (m_bHasAngularVelocity) {
        if (fWeight >= 1.0f) {
            m_xAngularVelocityAxis = xAxis;
            m_fAngularVelocityAngle = fAngle;
        } else {
            m_xAngularVelocityAxis.Lerp(xAxis, fWeight);
            m_fAngularVelocityAngle = BlendClamped(m_fAngularVelocityAngle, fAngle, fWeight);
        }
    } else {
        m_xAngularVelocityAxis = xAxis * fWeight;
        m_fAngularVelocityAngle = fAngle * fWeight;
        m_bHasAngularVelocity = true;
    }
    m_xAngularVelocityAxis.Normalise();
}

inline void Asura_Hierarchy_Tween::BlendAngularVelocity(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const
{
    if (m_bHasAngularVelocity)
        xIntoTweenStore.BlendAngularVelocity(m_xAngularVelocityAxis, m_fAngularVelocityAngle, fWeight);
    else
        xIntoTweenStore.BlendEmptyAngularVelocity(fWeight);
}

// Interpolates the target's movement offset towards this one (towards no movement if this has none). Position
// linear, rotation by slerp.
inline void Asura_Hierarchy_Tween::BlendMovementOffset(const Asura_Vector_3 &xPosition, const Asura_Quat &xQuat,
                                                       const float fWeight)
{
    if (m_bHasMovementOffset) {
        if (fWeight >= 1.0f) {
            m_xMovementOffsetPosition = xPosition;
            m_xMovementOffsetQuat = xQuat;
        } else {
            m_xMovementOffsetPosition.Lerp(xPosition, fWeight);
            m_xMovementOffsetQuat.Slerp(xQuat, fWeight);
        }
    } else {
        m_xMovementOffsetPosition = xPosition * fWeight;
        m_xMovementOffsetQuat = xQuat.ScaleRotation(fWeight);
        m_bHasMovementOffset = true;
    }
}

inline void Asura_Hierarchy_Tween::BlendMovementOffset(const float fWeight, Asura_Hierarchy_Tween &xIntoTweenStore) const
{
    if (m_bHasMovementOffset)
        xIntoTweenStore.BlendMovementOffset(m_xMovementOffsetPosition, m_xMovementOffsetQuat, fWeight);
    else
        xIntoTweenStore.BlendEmptyMovementOffset(fWeight);
}
#endif
