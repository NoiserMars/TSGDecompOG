// Posable animation. Turns the hip and head bones of a family skeleton to the hip and head orientations. Skins
// with fewer than 9 bones aren't posed; skins with fewer than 10 bones use Maggie's tables.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the implicit destructor's operator delete (free)
#include "Simp_Animation_Posable.h"
#include "Asura_Hierarchy_Skin.h"              // Skin->NumberOfBones
#include "Asura_Quat_Rotation.h"               // Asura_Quat::FromRotation, Asura_Quat::operator*

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Bone index plus the share of the hip/head orientation it takes. A table ends with a weight of -1.0f (its bone
// index is the skeleton's bone count).
struct PosingData {
    int iBone;
    float fWeight;
};

// Posing tables for the full skeleton and for Maggie's. The bool says whether a bone's orientation gets multiplied
// into the parent chain of a later posed bone.
static const bool abSIMP_BONES_NEEDTOMULTIPLY[16] = {
    true, true, false, false, true, true, false, false, true, true, false, false, false, false, false, false
};
static const PosingData s_axPosingData[] = {
    { 4, 0.5f },
    { 5, 0.5f },
    { 9, 1.0f },
    { 16, -1.0f }
};
static const bool abSIMP_BONES_MAGGIE_NEEDTOMULTIPLY[9] = {
    true, false, false, false, true, false, false, false, false
};
static const PosingData s_axMaggiePosingData[] = {
    { 4, 1.0f },
    { 9, -1.0f }
};

// Each posing entry turns its bone about the vertical axis by the yaw (hip yaw for hip bones, none for head bones),
// then about the yawed pitch axis. Each rotation is put in the bone's local frame by undoing the multiplied parents'
// orientations.
void Simp_Animation_Posable::UpdatePosableBones()
{
    if (Skin->NumberOfBones < 9)
        return;

    const PosingData *pxPosingData = s_axPosingData;
    int iFirstHeadBone = 8;
    const bool *pbBonesToMultiply = abSIMP_BONES_NEEDTOMULTIPLY;

    if (Skin->NumberOfBones < 10) {
        pxPosingData = s_axMaggiePosingData;
        iFirstHeadBone = 0;
        pbBonesToMultiply = abSIMP_BONES_MAGGIE_NEEDTOMULTIPLY;
    }

    float fHipOrientX = GetHipOrient().x;
    float fHipOrientY = GetHipOrient().y;
    float fHeadOrientX = GetHeadOrient().x;
    float fHeadOrientY = GetHeadOrient().y;

    Asura_Hierarchy_Tween *pxTween = GetTweenStore();

    Asura_Quat xTempQuat;
    Asura_Vector_3 xRotationAxis;

    while (pxPosingData->fWeight != -1.0f) {
        int iBoneIndex = pxPosingData->iBone;
        float fBoneWeight = pxPosingData->fWeight;
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = pxTween->GetBoneData(iBoneIndex);

        Asura_Vector_3 xPitchAxis(1.0f, 0.0f, 0.0f);
        Asura_Euler_3 xYawEuler(0.0f, iBoneIndex <= iFirstHeadBone ? fHipOrientY : 0.0f, 0.0f);
        Asura_Matrix_3x3 xYawMatrix;
        xYawEuler.ToMatrix(xYawMatrix);
        xPitchAxis = xPitchAxis * xYawMatrix;

        float fOrientX = iBoneIndex <= iFirstHeadBone ? fHipOrientX : fHeadOrientX;
        float fOrientY = iBoneIndex <= iFirstHeadBone ? fHipOrientY : fHeadOrientY;

        for (unsigned int uRotation = 0; uRotation < 2; uRotation++) {
            xRotationAxis = uRotation == 0 ? Asura_Vector_3(0.0f, 1.0f, 0.0f) : xPitchAxis;

            Asura_Quat xOri;
            xBoneData.GetOrientation(xOri);

            float fAngle = fBoneWeight * (uRotation == 0 ? fOrientY : fOrientX);
            if (fAngle != 0.0f) {
                xTempQuat = Asura_Quat_Invert(xOri);
                for (int i = iBoneIndex - 1; i >= 0; i--) {
                    if (pbBonesToMultiply[i]) {
                        Asura_Quat xParentOri;
                        pxTween->GetBoneData(i).GetOrientation(xParentOri);
                        xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xParentOri);
                    }
                }

                Asura_Quat xRotation;
                xTempQuat.RotateVector(xRotationAxis, xRotationAxis);
                xRotation.FromRotation(fAngle, xRotationAxis);
                xOri = xOri * xRotation;
            }

            xBoneData.SetOrientation(xOri);
        }
        pxPosingData++;
    }
}
