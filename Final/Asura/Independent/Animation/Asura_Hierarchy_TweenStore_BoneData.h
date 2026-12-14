#ifndef ASURA_HIERARCHY_TWEENSTORE_BONEDATA_H
#define ASURA_HIERARCHY_TWEENSTORE_BONEDATA_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat
class Asura_Hierarchy_Bone_RestFrame;

// Tween store entry for one bone: position + orientation. Set, read, added to or blended with a weight.
class Asura_Hierarchy_TweenStore_BoneData {
    friend class Asura_Hierarchy_Tween;
public:
    Asura_Hierarchy_TweenStore_BoneData() {}
    // Copies position and orientation member by member.
    Asura_Hierarchy_TweenStore_BoneData &operator=(const Asura_Hierarchy_TweenStore_BoneData &xOther)
    {
        m_xPosition = xOther.m_xPosition;
        m_xOrientation = xOther.m_xOrientation;
        return *this;
    }
    Asura_Hierarchy_TweenStore_BoneData &operator=(const Asura_Hierarchy_Bone_RestFrame &xRestFrame);
    // Defined in Asura_Hierarchy_Tween.cpp.
    void AddBoneData(const Asura_Hierarchy_TweenStore_BoneData &xBoneData, const float fWeight);
    void AddBoneData(const Asura_Vector_3 &xPosition, const float fWeight);
    void AddBoneData(const Asura_Quat &xOrientation, const float fWeight);
    void SetScaledOrientation(const Asura_Quat &xOrientation, const float fWeight);
    void BlendBoneData(const Asura_Hierarchy_TweenStore_BoneData &xBoneData, const float fWeight);
    void BlendBoneData(const Asura_Quat &xOrientation, const float fWeight);
    void SetPosition(const Asura_Vector_3 &xPosition) { m_xPosition = xPosition; }
    void SetOrientation(const Asura_Matrix_3x3 &xOrientation);
    void SetOrientation(const Asura_Quat &xQuat) { m_xOrientation = xQuat; }
    void GetPosition(Asura_Vector_3 &xPosition) const;
    void GetOrientation(Asura_Matrix_3x3 &xOrientation) const;
    void GetOrientation(Asura_Quat &xQuat) const { xQuat = m_xOrientation; }

private:
    Asura_Vector_3 m_xPosition;                             // 0x0
    Asura_Quat m_xOrientation;                              // 0xC
};
typedef char HierarchyTweenStoreBoneDataSize[sizeof(Asura_Hierarchy_TweenStore_BoneData) == 28 ? 1 : -1];
#endif
