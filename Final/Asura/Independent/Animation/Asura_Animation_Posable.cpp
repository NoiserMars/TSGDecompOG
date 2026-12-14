// Posable animation: spine and head bones are turned on top of the playing anim by a hip and a head orientation, so a
// character can lean and look towards a target.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Hash.h"
#include "Asura_Animation_Posable.h"
#include "Asura_Maths.h"
#include "Asura_Quat_Rotation.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// A posable animation starts with no hip or head turn.
Asura_Animation_Posable::Asura_Animation_Posable(unsigned int uHashSkin)
    : Asura_Animation(uHashSkin)
{
    m_bPosable = true;
    ResetAllOrientations();
}

// The same, from the skin's name.
Asura_Animation_Posable::Asura_Animation_Posable(const char *pcSkinName)
    : Asura_Animation(Asura_GetHashID(pcSkinName))
{
    m_bPosable = true;
    ResetAllOrientations();
}

Asura_Animation_Posable::~Asura_Animation_Posable()
{
}

void Asura_Animation_Posable::ResetAllOrientations()
{
    m_xHipOrient.x = m_xHipOrient.y = m_xHipOrient.z = 0.0f;
    m_xHeadOrient.x = m_xHeadOrient.y = m_xHeadOrient.z = 0.0f;
}

// Spine (posable table bones 2..4, the last optional) turned by a share of the hip yaw / pitch; head (entry 6) by the
// full head yaw / pitch. Each rotation is put in the bone's local frame by undoing the orientations of the bones
// below it.
void Asura_Animation_Posable::UpdatePosableBones()
{
    const int *piPosableBoneIndexArray = GetPosableBoneIndexArray();
    if (!piPosableBoneIndexArray)
        return;

    float fHipOrientX = GetHipOrient().x;
    float fHipOrientY = GetHipOrient().y;
    float fHeadOrientX = GetHeadOrient().x;
    float fHeadOrientY = GetHeadOrient().y;

    int iSpine2Idx = piPosableBoneIndexArray[4];
    int iEnd = iSpine2Idx == -1 ? 3 : 4;

    Asura_Hierarchy_Tween *pxTween = GetTweenStore();

    Asura_Quat xNeckQuat;
    Asura_Quat xSpine1Quat;
    Asura_Quat xTurretQuat;
    Asura_Quat xPelvisQuat;
    Asura_Quat xBip01Quat;
    pxTween->GetBoneData(piPosableBoneIndexArray[5]).GetOrientation(xNeckQuat);
    pxTween->GetBoneData(piPosableBoneIndexArray[5]).GetOrientation(xSpine1Quat);
    pxTween->GetBoneData(piPosableBoneIndexArray[5]).GetOrientation(xTurretQuat);
    pxTween->GetBoneData(piPosableBoneIndexArray[5]).GetOrientation(xPelvisQuat);
    pxTween->GetBoneData(piPosableBoneIndexArray[5]).GetOrientation(xBip01Quat);

    Asura_Quat xSpine2Quat;
    if (iSpine2Idx == -1)
        xSpine2Quat = Asura_Maths::IdentityQuat;
    else
        pxTween->GetBoneData(iSpine2Idx).GetOrientation(xSpine2Quat);

    for (int iBone = 2; iBone <= iEnd; iBone++) {
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = pxTween->GetBoneData(piPosableBoneIndexArray[iBone]);
        Asura_Quat q;
        xBoneData.GetOrientation(q);

        if (iBone == 2) {
            Asura_Quat xTempQuat;
            xTempQuat = Asura_Quat_Invert(q);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xPelvisQuat);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xBip01Quat);

            Asura_Quat xHipYaw;
            Asura_Vector_3 xBoneAxis(0.0f, 1.0f, 0.0f);
            xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
            xHipYaw.FromRotation(fHipOrientY * 0.1f, xBoneAxis);
            q = q * xHipYaw;

            Asura_Quat xHipPitch;
            xBoneAxis = Asura_Vector_3(1.0f, 0.0f, 0.0f);
            xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
            xHipPitch.FromRotation(fHipOrientX * 0.1f, xBoneAxis);
            q = q * xHipPitch;
        } else if (iBone == 3) {
            Asura_Quat xTempQuat;
            xTempQuat = Asura_Quat_Invert(q);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xTurretQuat);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xPelvisQuat);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xBip01Quat);

            Asura_Quat xHipYaw;
            Asura_Vector_3 xBoneAxis(0.0f, 1.0f, 0.0f);
            xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
            xHipYaw.FromRotation(fHipOrientY * 0.3f, xBoneAxis);
            q = q * xHipYaw;

            Asura_Quat xHipPitch;
            xBoneAxis = Asura_Vector_3(1.0f, 0.0f, 0.0f);
            xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
            xHipPitch.FromRotation(fHipOrientX * 0.3f, xBoneAxis);
            q = q * xHipPitch;
        } else if (iBone == 4) {
            Asura_Quat xTempQuat;
            xTempQuat = Asura_Quat_Invert(q);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xSpine1Quat);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xTurretQuat);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xPelvisQuat);
            xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xBip01Quat);

            Asura_Quat xHipYaw;
            Asura_Vector_3 xBoneAxis(0.0f, 1.0f, 0.0f);
            xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
            xHipYaw.FromRotation(fHipOrientY * 0.6f, xBoneAxis);
            q = q * xHipYaw;

            Asura_Quat xHipPitch;
            xBoneAxis = Asura_Vector_3(1.0f, 0.0f, 0.0f);
            xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
            xHipPitch.FromRotation(fHipOrientX * 0.6f, xBoneAxis);
            q = q * xHipPitch;
        }

        xBoneData.SetOrientation(q);
    }

    int iHeadIdx = piPosableBoneIndexArray[6];
    Asura_Quat q;
    pxTween->GetBoneData(iHeadIdx).GetOrientation(q);

    Asura_Quat xTempQuat;
    xTempQuat = Asura_Quat_Invert(q);
    xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xNeckQuat);
    xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xSpine2Quat);
    xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xSpine1Quat);
    xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xTurretQuat);
    xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xPelvisQuat);
    xTempQuat = Asura_Quat_MultiplyByInverse(xTempQuat, xBip01Quat);

    Asura_Quat xHeadYaw;
    Asura_Vector_3 xBoneAxis(0.0f, 1.0f, 0.0f);
    xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
    xHeadYaw.FromRotation(fHeadOrientY, xBoneAxis);
    q = q * xHeadYaw;

    Asura_Quat xHeadPitch;
    xBoneAxis = Asura_Vector_3(1.0f, 0.0f, 0.0f);
    xTempQuat.RotateVector(xBoneAxis, xBoneAxis);
    xHeadPitch.FromRotation(fHeadOrientX, xBoneAxis);
    q = q * xHeadPitch;

    pxTween->GetBoneData(iHeadIdx).SetOrientation(q);
}

// q1 times the conjugate of q2.
Asura_Quat Asura_Animation_Posable::Asura_Quat_MultiplyByInverse(const Asura_Quat &q1, const Asura_Quat &q2)
{
    Asura_Vector_3 v1(q1.x, q1.y, q1.z);
    Asura_Vector_3 v2(-q2.x, -q2.y, -q2.z);
    Asura_Vector_3 temp = v1 * q2.w + v2 * q1.w + (v1 ^ v2);

    return Asura_Quat(temp.x, temp.y, temp.z, q1.w * q2.w - v1 * v2);
}

// Copies the animation, plus the hip and head orientations if the source is posable too.
void Asura_Animation_Posable::Copy(const Asura_Animation *pxSrcAnim, bool bCopySkin, bool bCopyOneShotAnims,
                                   bool bCopyAttachments)
{
    Asura_Animation::Copy(pxSrcAnim, bCopySkin, bCopyOneShotAnims, bCopyAttachments);

    if (pxSrcAnim->m_bPosable) {
        const Asura_Animation_Posable *pxSrcAnimPosable = (const Asura_Animation_Posable *)pxSrcAnim;
        m_xHipOrient = pxSrcAnimPosable->m_xHipOrient;
        m_xHeadOrient = pxSrcAnimPosable->m_xHeadOrient;
    }
}
