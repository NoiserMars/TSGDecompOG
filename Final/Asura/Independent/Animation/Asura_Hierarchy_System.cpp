// Hierarchy system. Builds world-space bone positions / orientations from an animation's tween store, samples
// animations (relative bone positions, movement offset, vel, angular vel) and renders animated hierarchies and skins
// through the render callbacks.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_Tween.h"
#include "Asura_Animation.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_SortedRender.h"
#include "Asura_Comp_Quat_Fast.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_Quat_Rotation.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Hierarchy_System::s_bJustRenderForCurCam;
bool Asura_Hierarchy_System::s_bNoCulling;
bool Asura_Hierarchy_System::s_bBoneUpdatesEnabled = true;
Asura_Hierarchy_Skin *Asura_Hierarchy_System::s_pxSkin;
Asura_Hierarchy_Tween *Asura_Hierarchy_System::s_pxTweenStorage;
bool Asura_Hierarchy_System::s_bBonesInWorldspace;
const Asura_Matrix_3x3 *Asura_Hierarchy_System::s_pxOri;
const Asura_Vector_3 *Asura_Hierarchy_System::s_pxPos;
Asura_Vector_3 Asura_Hierarchy_System::s_axBonePos[45];
Asura_Matrix_3x3 Asura_Hierarchy_System::s_axBoneOri[45];
void (*Asura_Hierarchy_System::s_pfnSkinRenderFunction)(const Asura_Animation *, unsigned int, unsigned int,
                                                        const Asura_Vector_3 &, float);
void (*Asura_Hierarchy_System::s_pfnHierarchyRenderFunction)(const Asura_Animation *, unsigned int, unsigned int,
                                                             const Asura_Vector_3 &, float);

inline void Asura_Hierarchy_TweenStore_BoneData::GetPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = m_xPosition;
}

inline void Asura_Hierarchy_TweenStore_BoneData::GetOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    m_xOrientation.ToMatrix(xOrientation);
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

// Compressed key frame times: fractions of the animation, 16 bits.
inline float Asura_Hierarchy_Anim::GetKeyFrameTime(const unsigned int uBone, const unsigned int uFrameNumber) const
{
    if (HasCompressedKeyFrames())
        return (float)m_pxCompressedTimeKeyFrames[m_pxCompressedBoneData[uBone].m_usFirstKeyFrameIndex + uFrameNumber] /
               65535.0f;
    return BoneAnims[uBone].KeyFrames[uFrameNumber].Time;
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

// Tween store bone poses -> world space: copied if the store is already in world space, else each bone chained onto
// its parent.
bool Asura_Hierarchy_System::BonesToWorldspaceFromTweenStorage()
{
    if (!s_pxSkin)
        return false;
    Asura_Hierarchy_Tween *pxTweenStorage = s_pxTweenStorage;
    if (!pxTweenStorage)
        return false;
    int iNumBones = s_pxSkin->NumberOfBones;
    if (!pxTweenStorage->m_pxBoneData)
        return false;

    Asura_Vector_3 *pxPosOut = s_axBonePos;
    Asura_Matrix_3x3 *pxOriOut = s_axBoneOri;

    if (pxTweenStorage->m_bPositionDataInWorldspace) {
        for (int iBone = 0; iBone < iNumBones; iBone++) {
            const Asura_Hierarchy_TweenStore_BoneData &xBoneData = pxTweenStorage->GetBoneData(iBone);
            xBoneData.GetPosition(*pxPosOut++);
            xBoneData.GetOrientation(*pxOriOut++);
        }
        s_bBonesInWorldspace = true;
    } else {
        const int *piParent = s_pxSkin->ParentBone;
        for (int iBone = 0; iBone < iNumBones; iBone++) {
            Asura_Vector_3 xPos;
            Asura_Matrix_3x3 xOriMat;
            const Asura_Hierarchy_TweenStore_BoneData &xBoneData = pxTweenStorage->GetBoneData(iBone);
            xBoneData.GetOrientation(xOriMat);
            xBoneData.GetPosition(xPos);
            if (iBone) {
                int iParentIndex = piParent[iBone];
                pxPosOut[iBone] = xPos * pxOriOut[iParentIndex] + pxPosOut[iParentIndex];
                pxOriOut[iBone] = pxOriOut[iParentIndex] * xOriMat;
            } else {
                pxPosOut[iBone] = xPos;
                pxOriOut[iBone] = xOriMat;
            }
        }
        s_bBonesInWorldspace = false;
    }
    return true;
}

// Bone pos / orientation at a time (0 to 1); binary search for the key frames either side, then blend.
void Asura_Hierarchy_Anim::GetRelativeBonePosition(int iBone, float fTimer, Asura_Vector_3 *pxOutputPos,
                                                   Asura_Quat *pxOutputQuat) const
{
    int iNumberOfKeyFrames = GetNumberOfKeyFrames(iBone);
    if (iNumberOfKeyFrames == 1) {
        if (pxOutputQuat) {
            if (BoneAnims)
                *pxOutputQuat = BoneAnims[iBone].KeyFrames->Quat;
            else
                GetKeyFrameQuat(*pxOutputQuat, iBone, 0);
        }
        if (pxOutputPos)
            *pxOutputPos = GetKeyFramePosition(iBone, 0);
        return;
    }

    float fLowTime = 0.0f;
    float fHighTime = 1.0f;
    int iLow = 0;
    int iHigh = iNumberOfKeyFrames - 1;
    for (;;) {
        int iMid = (iLow + iHigh) >> 1;
        if (iMid == iLow)
            break;
        float fKeyTime = GetKeyFrameTime(iBone, iMid);
        if (fKeyTime > fTimer) {
            fHighTime = fKeyTime;
            iHigh = iMid;
        } else {
            fLowTime = fKeyTime;
            iLow = iMid;
        }
    }
    float fLerp = Asura_Maths::ClampToRange((fTimer - fLowTime) / (fHighTime - fLowTime), 0.0f, 1.0f);

    if (pxOutputQuat) {
        Asura_Quat xQuatA;
        Asura_Quat xQuatB;
        GetKeyFrameQuat(xQuatA, iBone, iLow);
        GetKeyFrameQuat(xQuatB, iBone, iHigh);
        pxOutputQuat->Slerp(xQuatA, xQuatB, fLerp);
    }
    if (pxOutputPos) {
        const Asura_Vector_3 &xPosA = GetKeyFramePosition(iBone, iLow);
        const Asura_Vector_3 &xPosB = GetKeyFramePosition(iBone, iHigh);
        *pxOutputPos = xPosA * (1.0f - fLerp) + xPosB * fLerp;
    }
}

// The movement offset at a time, scaled for the skin and mirrored if asked.
bool Asura_Hierarchy_Anim::GetMovementOffset(const Asura_Hierarchy_Skin *pxSkin, float fTimer,
                                             Asura_Vector_3 *pxOutputPos, Asura_Quat *pxOutputQuat,
                                             bool bMirrored) const
{
    if (!m_bHasMovementData)
        return false;
    GetRelativeBonePosition(NumberOfBones, fTimer, pxOutputPos, pxOutputQuat);
    if (pxOutputPos && pxSkin)
        *pxOutputPos *= GetMovementScale(pxSkin);
    if (bMirrored) {
        if (pxOutputPos)
            pxOutputPos->x = -pxOutputPos->x;
        if (pxOutputQuat) {
            pxOutputQuat->y = -pxOutputQuat->y;
            pxOutputQuat->z = -pxOutputQuat->z;
        }
    }
    return true;
}

// Movement velocity at a time: movement between the key frames either side over their time apart.
bool Asura_Hierarchy_Anim::GetVelocity(const Asura_Hierarchy_Skin *pxSkin, float fTimer, float fDuration,
                                       Asura_Vector_3 *pxOutput, bool bMirrored, bool bReversed) const
{
    if (!m_bHasMovementData)
        return false;
    if (!pxOutput)
        return false;
    if (!fDuration)
        return false;
    if (fTimer < 0.0f)
        fTimer = 0.0f;
    if (fTimer > 1.0f)
        fTimer = 1.0f;

    int iBone = GetMovementBoneIndex();
    int iNumberOfKeyFrames = GetNumberOfKeyFrames(iBone);
    if (iNumberOfKeyFrames == 1) {
        pxOutput->x = pxOutput->y = pxOutput->z = 0.0f;
        return true;
    }

    float fTimeA = GetKeyFrameTime(iBone, 0);
    float fTimeB = GetKeyFrameTime(iBone, 1);
    int iKeyFrameA = 0;
    int iKeyFrameB = 1;
    for (int i = 0; i < iNumberOfKeyFrames - 2; i++) {
        if (fTimeB > fTimer)
            break;
        fTimeA = fTimeB;
        iKeyFrameA++;
        iKeyFrameB++;
        fTimeB = GetKeyFrameTime(iBone, iKeyFrameB);
    }

    const Asura_Vector_3 &xPosA = GetKeyFramePosition(iBone, iKeyFrameA);
    const Asura_Vector_3 &xPosB = GetKeyFramePosition(iBone, iKeyFrameB);
    float fTimeTaken = fDuration * (fTimeB - fTimeA);
    *pxOutput = (xPosB - xPosA) / fTimeTaken;
    if (pxSkin)
        *pxOutput *= GetMovementScale(pxSkin);
    if (bReversed)
        *pxOutput = *pxOutput * -1.0f;
    if (bMirrored)
        pxOutput->x = -pxOutput->x;
    return true;
}

// Angular velocity at a time: rotation between the key frames either side, as an axis and an angle per second.
bool Asura_Hierarchy_Anim::GetAngularVelocity(float fTimer, float fDuration, Asura_Vector_3 *pxOutputAxis,
                                              float *pfOutputAngle, bool bMirrored, bool bReversed) const
{
    if (!m_bHasMovementData)
        return false;
    if (!pxOutputAxis || !pfOutputAngle)
        return false;
    if (!fDuration)
        return false;
    if (fTimer < 0.0f)
        fTimer = 0.0f;
    if (fTimer > 1.0f)
        fTimer = 1.0f;

    int iBone = GetMovementBoneIndex();
    int iNumberOfKeyFrames = GetNumberOfKeyFrames(iBone);
    if (iNumberOfKeyFrames == 1) {
        pxOutputAxis->x = 0.0f;
        pxOutputAxis->y = 1.0f;
        *pfOutputAngle = 0.0f;
        return true;
    }

    float fTimeA = GetKeyFrameTime(iBone, 0);
    float fTimeB = GetKeyFrameTime(iBone, 1);
    int iKeyFrameA = 0;
    int iKeyFrameB = 1;
    for (int i = 0; i < iNumberOfKeyFrames - 2; i++) {
        if (fTimeB > fTimer)
            break;
        fTimeA = fTimeB;
        iKeyFrameA++;
        iKeyFrameB++;
        fTimeB = GetKeyFrameTime(iBone, iKeyFrameB);
    }

    Asura_Quat xQuatA;
    Asura_Quat xQuatB;
    GetKeyFrameQuat(xQuatA, iBone, iKeyFrameA);
    GetKeyFrameQuat(xQuatB, iBone, iKeyFrameB);
    xQuatA.x = -xQuatA.x;
    xQuatA.y = -xQuatA.y;
    xQuatA.z = -xQuatA.z;
    Asura_Quat xDelta = xQuatA * xQuatB;
    *pfOutputAngle = xDelta.ToRotation(*pxOutputAxis);
    *pfOutputAngle /= fDuration * (fTimeB - fTimeA);
    if (bReversed)
        *pfOutputAngle = -*pfOutputAngle;
    if (bMirrored) {
        pxOutputAxis->y = -pxOutputAxis->y;
        pxOutputAxis->z = -pxOutputAxis->z;
    }
    return true;
}

// Brings the bones up to date, then renders the animation for every camera that can see it.
void Asura_Hierarchy_System::RenderAnimation(Asura_Animation *pxAnim, const Asura_Vector_3 &xPos,
                                             const Asura_Matrix_3x3 &xOri, unsigned int uRenderFlags)
{
    s_pxSkin = pxAnim->Skin;
    if (!s_pxSkin)
        return;
    s_pxTweenStorage = pxAnim->GetTweenStore();
    if (!s_pxTweenStorage)
        return;
    s_pxOri = &xOri;
    s_pxPos = &xPos;

    pxAnim->UpdateBoundingBox(xPos, xOri);
    float fBSRadius = pxAnim->GetBoundingSphereRadius();
    Asura_Vector_3 xCentre = pxAnim->GetBoundingSphereCentre();
    if (s_bNoCulling)
        uRenderFlags |= ASURA_HIERARCHY_RENDER_NO_FRUSTUM_TEST | ASURA_HIERARCHY_RENDER_NO_MODULELINK_TEST;

    unsigned int uCamVisFlags = 0;
    {
        int iCam = Asura_Camera::GetNumberOfCameras();
        while (iCam--) {
            uCamVisFlags <<= 1;
            if (s_bJustRenderForCurCam) {
                if (iCam != Asura_Camera::s_uCameraIndex)
                    continue;
            } else {
                Asura_Camera::SetCameraIndex(iCam);
            }
            if (!Asura_Camera::IsCameraActive())
                continue;
            if (pxAnim->GetRootParentEntityGUID() == Asura_Camera::s_pxCurrentCamera->EntityToIgnore)
                continue;
            if (!(uRenderFlags & ASURA_HIERARCHY_RENDER_NO_FRUSTUM_TEST) &&
                !Asura_Camera::IsSphereInFrustum(xCentre, fBSRadius))
                continue;
            if (!(uRenderFlags & ASURA_HIERARCHY_RENDER_NO_MODULELINK_TEST) &&
                !pxAnim->IsInModuleVisibleToCurCam(xPos, xOri))
                continue;
            uCamVisFlags |= 1;
        }
    }

    if (!(uRenderFlags & ASURA_HIERARCHY_RENDER_UPDATEBONESALWAYS) && !uCamVisFlags)
        return;
    if (s_bBoneUpdatesEnabled)
        pxAnim->UpdateBoneData(1, s_pxSkin->NumberOfBones - 1);
    s_pxTweenStorage->m_bPositionDataValid = true;
    s_pxTweenStorage->m_bPositionDataInWorldspace = uRenderFlags >> 27;
    if (!(uRenderFlags & ASURA_HIERARCHY_RENDER_DONTRENDER) && uCamVisFlags)
        Render(pxAnim, xPos, xOri, uCamVisFlags, uRenderFlags, xCentre, fBSRadius, false);
}

// Renders a skin or hierarchy through the render callback (or the project's renderer). If the sorted renderer is
// running, the animation is queued instead.
void Asura_Hierarchy_System::Render(Asura_Animation *pxAnimation, const Asura_Vector_3 &xPosition,
                                    const Asura_Matrix_3x3 &xOrient, unsigned int uCamVisFlags,
                                    unsigned int uRenderFlags, const Asura_Vector_3 &xBSCentre, float fBSRadius,
                                    bool bUpdateGlobals)
{
    if (!Asura_Render::IsSystemEnabled(ASURA_RENDER_SYSTEM_OBJECTS))
        return;
    if (bUpdateGlobals) {
        s_pxOri = &xOrient;
        s_pxPos = &xPosition;
        s_pxSkin = pxAnimation->Skin;
        s_pxTweenStorage = pxAnimation->GetTweenStore();
    }
    if (Asura_SortedRender::m_bActive) {
        Asura_SortedRender::AddAnimation(pxAnimation, xPosition, xOrient, uCamVisFlags, uRenderFlags, xBSCentre,
                                         fBSRadius);
        return;
    }
    if (!BonesToWorldspaceFromTweenStorage())
        return;
    pxAnimation->UpdateLighting(uRenderFlags);
    if (s_pxSkin->NumberOfVertices) {
        if (!s_pfnSkinRenderFunction)
            Project_RenderSkin(pxAnimation, uCamVisFlags, uRenderFlags, xBSCentre, fBSRadius);
        else
            s_pfnSkinRenderFunction(pxAnimation, uCamVisFlags, uRenderFlags, xBSCentre, fBSRadius);
        Asura_Render::AddToSmoothSkinsRendered(1);
    } else {
        if (!s_pfnHierarchyRenderFunction)
            Project_RenderHierarchy(pxAnimation, uCamVisFlags, uRenderFlags, xBSCentre, fBSRadius);
        else
            s_pfnHierarchyRenderFunction(pxAnimation, uCamVisFlags, uRenderFlags, xBSCentre, fBSRadius);
        Asura_Render::AddToHierarchiesRendered(1);
    }
}

void Asura_Hierarchy_System::Initialise()
{
    Project_Initialise();
    Platform_Initialise();
}

void Asura_Hierarchy_System::Shutdown()
{
    Project_Shutdown();
    Platform_Shutdown();
}

void Asura_Hierarchy_System::Reset()
{
    Project_Reset();
    Platform_Reset();
}

// The bone's orientation in world space.
Asura_Matrix_3x3 Asura_Hierarchy_System::GetWorldspaceBoneOri(int iBoneIdx)
{
    return s_bBonesInWorldspace ? s_axBoneOri[iBoneIdx] : *s_pxOri * s_axBoneOri[iBoneIdx];
}

// The bone's position in world space.
Asura_Vector_3 Asura_Hierarchy_System::GetWorldspaceBonePos(int iBoneIdx)
{
    return s_bBonesInWorldspace ? s_axBonePos[iBoneIdx] : s_axBonePos[iBoneIdx] * *s_pxOri + *s_pxPos;
}
