// On-model animations (animated parts linked to a character's model). Sets up face anims, eyelashes, eyelids and
// hair; keeps the head-turn anims facing each camera; closes/opens/swaps the eyes for the forced eye attachments
// named in the actor's blueprint.
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_MemoryManagement_System.h"
#include "Simp_OnModelAnimation_System.h"
#include "Asura_Animation.h"
#include "Asura_Animation_System.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Hierarchy_Skin.h"
#include "Asura_Blueprint.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Camera.h"
#include "Asura_Maths.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_RGBA.h"
#include "Simp_Animation_Posable.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_SpecialFX.h"
#include "MSL_math.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

// Starts a looping animation on the model, plus the posable animation that goes with it.
bool Simp_OnModelAnimation_System::InitOnModelAnim(Asura_Animation *pxAnimation, unsigned int uAnimHash,
                                                   unsigned int uFlags, unsigned int uParentGuid,
                                                   Asura_Animation **ppxPosableAnimation)
{
    if (!pxAnimation)
        return false;
    if (!uAnimHash)
        return false;
    if (!Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHash))
        return false;
    Asura_AnimationBlend *pxBlend = new Asura_AnimationBlend(1.0f, false);
    Asura_AnimationController_Animation *pxController =
        pxAnimation->CreateControllerAnimation(uAnimHash, uFlags | 1, 1, uAnimHash, pxBlend, 0);
    if (pxController)
        pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
    else
        delete pxBlend;
    if (ppxPosableAnimation) {
        Asura_Animation *pxPosable = new Simp_Animation_Posable(pxAnimation->Skin->Name.GetString());
        pxPosable->ParentEntityGuid = uParentGuid;
        *ppxPosableAnimation = pxPosable;
    }
    return true;
}

// Turns the head animations to face each camera. Yaw picks the head-turn frame, pitch fades it out. Characters
// that flag it hide their eyelashes when the camera's looking at them from behind.
void Simp_OnModelAnimation_System::UpdateOnModelAnim(Asura_Animation *pxAnimation, unsigned int uHeadAnimHash,
                                                     Asura_Animation *pxCameraAnimation, int iHairAttachID,
                                                     const Simp_ClientEntity_Actor *pxActor)
{
    if (!pxAnimation)
        return;
    pxAnimation->m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    pxAnimation->m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    unsigned int uNumCams = Asura_Camera::GetNumberOfCameras();
    if (uNumCams > 1) {
        if (pxCameraAnimation) {
            pxCameraAnimation->Copy(pxAnimation, true, true, true);
            SafeguardPFX(pxCameraAnimation);
        } else {
            uNumCams = 1;
        }
    }
    Asura_Vector_3 xHeadPosition;
    Asura_Matrix_3x3 xActorTranspose;
    if (!pxAnimation->GetMarkerLocationFromHash(3198432, &xHeadPosition, &xActorTranspose, true, -1))
        return;
    for (unsigned int uCamIndex = 0; uCamIndex < uNumCams; uCamIndex++) {
        Asura_Camera::SetCameraIndex(uCamIndex);
        Asura_Vector_3 xToCamera = xHeadPosition - Asura_Camera::s_pxCurrentCamera->Position;
        xToCamera = xActorTranspose.ApplyTranspose(xToCamera);
        Asura_Matrix_3x3 xCameraOrientInActorSpace;
        Asura_Maths::OrientationFromDirection(xCameraOrientInActorSpace, xToCamera);
        Asura_Euler_3 xCameraEulerInActorSpace;
        xCameraEulerInActorSpace.FromMatrix(xCameraOrientInActorSpace);
        if (pxActor && pxActor->m_bOnModelUseCameraForward) {
            Asura_Vector_3 xCameraForward = Asura_Maths::ZeroVector3;
            xCameraForward.x = Asura_Camera::s_pxCurrentCamera->Orientation.e13;
            xCameraForward.y = 0.0f;
            xCameraForward.z = Asura_Camera::s_pxCurrentCamera->Orientation.e33;
            xCameraForward.Normalise();
            Asura_Vector_3 xActorForward(xActorTranspose.e13, 0.0f, xActorTranspose.e33);
            xActorForward.Normalise();
            float fDot = xCameraForward * xActorForward;
            Asura_AnimationAttachment *pxEyelashes =
                (uCamIndex ? pxCameraAnimation : pxAnimation)->GetAttachmentByID(50008);
            if (pxEyelashes) {
                unsigned int uRenderFlags = pxEyelashes->GetRenderFlagsToAdd();
                if (fDot < 0.5f)
                    uRenderFlags &= ~0x2000000;
                else
                    uRenderFlags |= 0x2000000;
                pxEyelashes->SetRenderFlagsToAdd(uRenderFlags);
            }
        }
        if (iHairAttachID > 0) {
            SetOnModelAnimPositionWithHair(xCameraEulerInActorSpace, uCamIndex ? pxCameraAnimation : pxAnimation,
                                           iHairAttachID);
        } else if (uCamIndex ? pxCameraAnimation : pxAnimation) {
            float fBlend;
            float fAnimPos = fmodf(0.15915494f * xCameraEulerInActorSpace.y, 1.0f);
            if (fAnimPos < 0.0f)
                fAnimPos += 1.0f;
            fBlend = Asura_Maths::Max(1.0f - Asura_Maths::Abs(xCameraEulerInActorSpace.x) / 0.7853982f, 0.0f);
            Asura_AnimationController_Animation *pxController =
                (uCamIndex ? pxCameraAnimation : pxAnimation)->GetControllerAnimationFromHash(uHeadAnimHash);
            if (pxController) {
                pxController->SetParametricTimer(fAnimPos, true);
                if (pxController->m_pxBlendToPreviousController)
                    pxController->m_pxBlendToPreviousController->SetWeight(fBlend);
            }
        }
    }
}

// When an animation is deleted with its parent, keeps the effect-holding attachments attached, through every
// attached animation below it.
void Simp_OnModelAnimation_System::SafeguardPFX(Asura_Animation *pxAnimation)
{
    if (!pxAnimation)
        return;
    for (Asura_AnimationAttachment *pxAttach = pxAnimation->GetFirstAttachment(); pxAttach;
         pxAttach = pxAttach->GetNextAttachment()) {
        switch (pxAttach->GetID()) {
        case 50009:
        case 50010:
        case 50017:
        case 50018:
        case 50019:
        case 50053:
        case 50059:
        case 50060:
        case 50061:
        case 50062:
        case 50063:
        case 50064:
        case 50065:
        case 50066:
        case 50067:
        case 50068:
        case 50070:
        case 50071:
        case 50074:
        case 50075:
            pxAttach->SetDeleteAttachedObjectWithParent(false);
            break;
        }
        if (pxAttach->GetAttachedAnimation() && pxAttach->GetAttachedAnimation() != pxAnimation)
            SafeguardPFX(pxAttach->GetAttachedAnimation());
    }
}

// Links the two eyelid animations to the eyes. True if either could be linked.
bool Simp_OnModelAnimation_System::AttachEyelids(Asura_Animation *pxAnimation, unsigned int uLeftEyeHashID,
                                                 unsigned int uRightEyeHashID, unsigned int uLeftEyeAttachID,
                                                 unsigned int uRightEyeAttachID)
{
    if (!pxAnimation)
        return false;
    int iAnimTexID = pxAnimation->GetAnimTexID();
    bool bAttached = false;
    Asura_Animation *pxLeftEyelid = new Asura_Animation(uLeftEyeHashID);
    if (pxLeftEyelid) {
        pxLeftEyelid->SetAnimTexID(iAnimTexID);
        if (pxAnimation->LinkAnimation(pxLeftEyelid, 0x27A109E9, true, uLeftEyeAttachID)) {    // "l_eyelid"
            Simp_SpecialFX::CopyLineID(pxLeftEyelid, pxAnimation);
            bAttached = true;
        } else {
            delete pxLeftEyelid;
        }
    }
    Asura_Animation *pxRightEyelid = new Asura_Animation(uRightEyeHashID);
    if (pxRightEyelid) {
        pxRightEyelid->SetAnimTexID(iAnimTexID);
        if (pxAnimation->LinkAnimation(pxRightEyelid, 0x96E81723, true, uRightEyeAttachID)) {    // "r_eyelid"
            Simp_SpecialFX::CopyLineID(pxRightEyelid, pxAnimation);
            bAttached = true;
        } else {
            delete pxRightEyelid;
        }
    }
    return bAttached;
}

// Shows the closed eyelids and hides the eyelashes.
void Simp_OnModelAnimation_System::CloseEyes(Asura_Animation *pxAnimation)
{
    if (!pxAnimation)
        return;
    int iAnimTexID = pxAnimation->m_iAnimTexID;
    Asura_AnimationAttachment *pxLeftEyelid = pxAnimation->GetAttachmentByID(50000);
    if (pxLeftEyelid) {
        pxLeftEyelid->GetAttachedAnimation()->m_iAnimTexID = iAnimTexID;
        pxLeftEyelid->RemoveRenderFlags(0x2000000);
    }
    Asura_AnimationAttachment *pxRightEyelid = pxAnimation->GetAttachmentByID(50001);
    if (pxRightEyelid) {
        pxRightEyelid->GetAttachedAnimation()->m_iAnimTexID = iAnimTexID;
        pxRightEyelid->RemoveRenderFlags(0x2000000);
    }
    Asura_AnimationAttachment *pxEyelashes = pxAnimation->GetAttachmentByID(50008);
    if (pxEyelashes)
        pxEyelashes->AddRenderFlags(0x2000000);
}

// Hides the eyelids and shows the eyelashes.
void Simp_OnModelAnimation_System::OpenEyes(Asura_Animation *pxAnimation)
{
    if (!pxAnimation)
        return;
    Asura_AnimationAttachment *pxLeftEyelid = pxAnimation->GetAttachmentByID(50000);
    if (pxLeftEyelid)
        pxLeftEyelid->AddRenderFlags(0x2000000);
    Asura_AnimationAttachment *pxRightEyelid = pxAnimation->GetAttachmentByID(50001);
    if (pxRightEyelid)
        pxRightEyelid->AddRenderFlags(0x2000000);
    Asura_AnimationAttachment *pxEyelashes = pxAnimation->GetAttachmentByID(50008);
    if (pxEyelashes)
        pxEyelashes->RemoveRenderFlags(0x2000000);
}

// Swaps the eye attachments for the forced eyes named by the flags (from the actor's blueprint).
bool Simp_OnModelAnimation_System::UpdateForcedEyeAttachments(Asura_Animation *pxAnimation,
                                                              unsigned int &uCurrentLeftEyeAttachID,
                                                              unsigned int &uCurrentRightEyeAttachID,
                                                              bool bHasEyelids, bool bEyesClosed,
                                                              unsigned int uFlags, unsigned int uBlueprintHashID)
{
    Asura_Blueprint *pxBlueprint = 0;
    Asura_AnimationAttachment *pxAnimAttach;
    if (!Asura_Blueprint_System::GetBlueprint(0x3471FB4B, uBlueprintHashID, pxBlueprint))    // "Actor Blueprints"
        return bHasEyelids;
    unsigned int uLeftEyeHashID = 0;
    unsigned int uRightEyeHashID = 0;
    unsigned int uLeftEyeAttachID = 0;
    unsigned int uRightEyeAttachID = 0;
    unsigned int uBptLeftEyeParam = 0;
    unsigned int uBptRightEyeParam = 0;
    Asura_Value xValue;
    if (uFlags & 0x80) {
        uBptLeftEyeParam = 0x088A66E4;    // "Left Angry Eye Skin"
        uBptRightEyeParam = 0xF014382F;    // "Right Angry Eye Skin"
        uLeftEyeAttachID = 50002;
        uRightEyeAttachID = 50003;
    } else if (uFlags & 0x100) {
        uBptLeftEyeParam = 0x7C30CA8F;    // "Left Sad Eye Skin"
        uBptRightEyeParam = 0x8A04729A;    // "Right Sad Eye Skin"
        uLeftEyeAttachID = 50004;
        uRightEyeAttachID = 50005;
    } else if (uFlags & 0x200) {
        uBptLeftEyeParam = 0x860A95D1;    // "Left Sleepy Eye Skin"
        uBptRightEyeParam = 0x8FBAEDE6;    // "Right Sleepy Eye Skin"
        uLeftEyeAttachID = 50006;
        uRightEyeAttachID = 50007;
    } else if (uFlags & 0x400) {
        uBptLeftEyeParam = 0x8B07F20E;    // "Left Eyelid Skin"
        uBptRightEyeParam = 0x49699CA3;    // "Right Eyelid Skin"
        uLeftEyeAttachID = 50000;
        uRightEyeAttachID = 50001;
    }
    if (uBptLeftEyeParam) {
        if (pxBlueprint->GetParameterValue(uBptLeftEyeParam, xValue))
            uLeftEyeHashID = xValue.GetHashIDValue();
        if (pxBlueprint->GetParameterValue(uBptRightEyeParam, xValue))
            uRightEyeHashID = xValue.GetHashIDValue();
    }
    if (!uLeftEyeHashID || uLeftEyeAttachID != uCurrentLeftEyeAttachID) {
        if (uCurrentLeftEyeAttachID) {
            if (uCurrentLeftEyeAttachID != 50000) {
                pxAnimAttach = pxAnimation->GetAttachmentByID(uCurrentLeftEyeAttachID);
                if (pxAnimAttach) {
                    Asura_Animation *pxEyelidAnim = pxAnimAttach->GetAttachedAnimation();
                    pxAnimation->UnlinkAnimation(pxEyelidAnim);
                    delete pxEyelidAnim;
                }
                pxAnimAttach = pxAnimation->GetAttachmentByID(uCurrentRightEyeAttachID);
                if (pxAnimAttach) {
                    Asura_Animation *pxEyelidAnim = pxAnimAttach->GetAttachedAnimation();
                    pxAnimation->UnlinkAnimation(pxEyelidAnim);
                    delete pxEyelidAnim;
                }
            } else {
                pxAnimAttach = pxAnimation->GetAttachmentByID(50000);
                if (pxAnimAttach)
                    pxAnimAttach->AddRenderFlags(0x2000000);
                pxAnimAttach = pxAnimation->GetAttachmentByID(50001);
                if (pxAnimAttach)
                    pxAnimAttach->AddRenderFlags(0x2000000);
            }
        }
    }
    if (!uCurrentLeftEyeAttachID && uLeftEyeHashID) {
        pxAnimAttach = pxAnimation->GetAttachmentByID(50000);
        if (pxAnimAttach)
            pxAnimAttach->AddRenderFlags(0x2000000);
        pxAnimAttach = pxAnimation->GetAttachmentByID(50001);
        if (pxAnimAttach)
            pxAnimAttach->AddRenderFlags(0x2000000);
        pxAnimAttach = pxAnimation->GetAttachmentByID(50008);
        if (pxAnimAttach)
            pxAnimAttach->AddRenderFlags(0x2000000);
    }
    if (uLeftEyeAttachID != uCurrentLeftEyeAttachID && uLeftEyeAttachID != 50000 && uLeftEyeHashID) {
        bHasEyelids = AttachEyelids(pxAnimation, uLeftEyeHashID, uRightEyeHashID, uLeftEyeAttachID, uRightEyeAttachID);
    } else if (uLeftEyeAttachID != uCurrentLeftEyeAttachID && uLeftEyeAttachID == 50000) {
        pxAnimAttach = pxAnimation->GetAttachmentByID(50000);
        if (pxAnimAttach) {
            pxAnimAttach->GetAttachedAnimation()->SetAnimTexID(pxAnimation->GetAnimTexID());
            pxAnimAttach->RemoveRenderFlags(0x2000000);
        }
        pxAnimAttach = pxAnimation->GetAttachmentByID(50001);
        if (pxAnimAttach) {
            pxAnimAttach->GetAttachedAnimation()->SetAnimTexID(pxAnimation->GetAnimTexID());
            pxAnimAttach->RemoveRenderFlags(0x2000000);
        }
    }
    if (!uLeftEyeAttachID && !bEyesClosed) {
        pxAnimAttach = pxAnimation->GetAttachmentByID(50008);
        if (pxAnimAttach)
            pxAnimAttach->RemoveRenderFlags(0x2000000);
    }
    uCurrentLeftEyeAttachID = uLeftEyeAttachID;
    uCurrentRightEyeAttachID = uRightEyeAttachID;
    return bHasEyelids;
}

// Links one hair animation and starts its five shape controllers.
static inline void AttachHair(Asura_Animation *pxAnimation, unsigned int uHairSkinHash, int iAttachID, unsigned int uAnim0,
                              unsigned int uAnim1, unsigned int uAnim2, unsigned int uAnim3, unsigned int uAnim4)
{
    Asura_Animation *pxHair = new Asura_Animation(uHairSkinHash);
    if (pxHair) {
        pxAnimation->LinkAnimation(pxHair, 3194850, true, iAttachID);
        Asura_AnimationController_Animation *pxController;
        pxController = pxHair->CreateControllerAnimation(0x40D88276, 1, 16, uAnim0, new Asura_AnimationBlend(1.0f, false), 0);    // "lisa_hair_spikes"
        if (pxController)
            pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
        pxController = pxHair->CreateControllerAnimation(0x6CC1C377, 1, 16, uAnim1, new Asura_AnimationBlend(1.0f, false), 0);    // "lisa_hair_spikes45"
        if (pxController)
            pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
        pxController = pxHair->CreateControllerAnimation(0x4373480C, 1, 16, uAnim2, new Asura_AnimationBlend(1.0f, false), 0);    // "lisa_hair_spikes_top"
        if (pxController)
            pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
        pxController = pxHair->CreateControllerAnimation(0x2B769138, 1, 16, uAnim3, new Asura_AnimationBlend(1.0f, false), 0);    // "lisa_hair_spikes-45"
        if (pxController)
            pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
        pxController = pxHair->CreateControllerAnimation(0x25B98414, 1, 16, uAnim4, new Asura_AnimationBlend(1.0f, false), 0);    // "lisa_hair_spikes_bottom"
        if (pxController)
            pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
        Simp_SpecialFX::CopyLineID(pxHair, pxAnimation);
    }
}

// Sets up Lisa's face animations, her hair (bunches, or the Anime Lisa style) and her eyelashes.
bool Simp_OnModelAnimation_System::InitLisaOnModelAnim(Asura_Animation *pxAnimation, unsigned int uParentGuid,
                                                       Asura_Animation **ppxCameraAnimation)
{
    if (!pxAnimation)
        return false;
    Asura_AnimationBlend *pxBlend = new Asura_AnimationBlend(1.0f, false);
    Asura_AnimationController_Animation *pxController =
        pxAnimation->CreateControllerAnimation(0x106C9773, 1, 1, 0x106C9773, pxBlend, 0);    // "lisa_onmodel_turnaround"
    if (pxController)
        pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
    else
        delete pxBlend;
    pxBlend = new Asura_AnimationBlend(1.0f, false);
    pxController = pxAnimation->CreateControllerAnimation(0xA7A48D34, 1, 1, 0xA7A48D34, pxBlend, 0);    // "lisa_onmodel_turnaround45"
    if (pxController)
        pxController->ChangeState(Asura_AnimationController_Animation::PLAYING);
    else
        delete pxBlend;
    if (ppxCameraAnimation) {
        Asura_Animation *pxCameraAnimation = new Asura_Animation(pxAnimation->Skin->Name.GetString());
        pxCameraAnimation->ParentEntityGuid = uParentGuid;
        *ppxCameraAnimation = pxCameraAnimation;
    }
    if (!pxAnimation->GetAttachmentByID(50015)) {
        if ((pxAnimation->Skin ? pxAnimation->Skin->m_uNameHashID : 0) == 0x3C90C352)    // "lisa_japan"; "Lisa_Japan"
            AttachHair(pxAnimation, 0x6FC9F8AF, 50015, 0xC1DB9E1A, 0xB96C861B, 0x1077F1B0, 0x74242314, 0x5752C7F0);    // "lisa_japan_hair", "lisa_japan_hair_turnaround", "lisa_japan_hair_turnaround45", "lisa_japan_hair_turnaround_top", "lisa_japan_hair_turnaround-45", "lisa_japan_hair_turnaround_bottom"
        else
            AttachHair(pxAnimation, 0x96986716, 50015, 0x40D88276, 0x6CC1C377, 0x4373480C, 0x2B769138, 0x25B98414);    // "lisa_hair", "lisa_hair_spikes", "lisa_hair_spikes45", "lisa_hair_spikes_top", "lisa_hair_spikes-45", "lisa_hair_spikes_bottom"
    }
    AttachEyelashes(pxAnimation, 0xD9203F75, 50008);    // "lisa_eyelashes"
    return true;
}

// Links Maggie with her hair and neverquest skin with marge.
Asura_Animation *Simp_OnModelAnimation_System::MargeAttachMaggie(Asura_Animation *pxAnimation)
{
    if (!pxAnimation)
        return 0;
    Asura_Animation *pxMaggie = new Asura_Animation(0xBF878590);    // "maggie"
    if (pxMaggie) {
        pxAnimation->LinkAnimation(pxMaggie, 0xBF878590, true, 50021);    // "maggie"
        if (pxAnimation->Skin->m_uNameHashID == 0x0E7FD626) {    // "marge_nq"
            Asura_Animation *pxDummy = new Asura_Animation(0x20EC1F68);    // "NQ_Maggie_Hat"
            if (pxDummy)
                pxMaggie->LinkAnimation(pxDummy, 3198432, true, 50023);
        } else {
            AttachMaggieHair(pxMaggie);
        }
    }
    return pxMaggie;
}

// Links Maggie's hair and starts its five shape controllers.
void Simp_OnModelAnimation_System::AttachMaggieHair(Asura_Animation *pxAnimation)
{
    AttachHair(pxAnimation, 0xCC88ED31, 50022, 0x40D88276, 0x6CC1C377, 0x4373480C, 0x2B769138, 0x25B98414);    // "maggie_hair", "lisa_hair_spikes", "lisa_hair_spikes45", "lisa_hair_spikes_top", "lisa_hair_spikes-45", "lisa_hair_spikes_bottom"
}

// Sets one controller animation's parametric timer and blend weight.
static inline void SetControllerTimerAndWeight(Asura_Animation *pxAnimation, unsigned int uHash, float fTimer,
                                               float fWeight)
{
    Asura_AnimationController_Animation *pxController = pxAnimation->GetControllerAnimationFromHash(uHash);
    if (pxController) {
        pxController->SetParametricTimer(fTimer, true);
        if (pxController->m_pxBlendToPreviousController)
            pxController->m_pxBlendToPreviousController->SetWeight(fWeight);
    }
}

// Turns the head animations and the hair shapes for a camera direction.
void Simp_OnModelAnimation_System::SetOnModelAnimPositionWithHair(const Asura_Euler_3 &xCameraEulerInActorSpace,
                                                                  Asura_Animation *pxAnimation, int iHairAttachID)
{
    Asura_AnimationAttachment *pxAttach = pxAnimation->GetAttachmentByID(iHairAttachID);
    if (!pxAttach)
        return;
    Asura_Animation *pxHair = pxAttach->GetAttachedAnimation();
    if (!pxHair)
        return;
    pxHair->m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
    pxHair->m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    float fAnimPos, fBlendFront, fBlendSide, fBlendUp, fBlendDown, fBlendLeft, fBlendRight;
    CalculateHairProportions(xCameraEulerInActorSpace, fAnimPos, fBlendFront, fBlendSide, fBlendUp, fBlendDown, fBlendLeft,
                             fBlendRight);
    SetControllerTimerAndWeight(pxAnimation, 0x106C9773, fAnimPos, fBlendFront);    // "lisa_onmodel_turnaround"
    SetControllerTimerAndWeight(pxAnimation, 0xA7A48D34, fAnimPos, fBlendSide);    // "lisa_onmodel_turnaround45"
    SetControllerTimerAndWeight(pxHair, 0x40D88276, fAnimPos, 1.0f);    // "lisa_hair_spikes"
    SetControllerTimerAndWeight(pxHair, 0x6CC1C377, fAnimPos, fBlendDown);    // "lisa_hair_spikes45"
    SetControllerTimerAndWeight(pxHair, 0x4373480C, fAnimPos, fBlendUp);    // "lisa_hair_spikes_top"
    SetControllerTimerAndWeight(pxHair, 0x2B769138, fAnimPos, fBlendLeft);    // "lisa_hair_spikes-45"
    SetControllerTimerAndWeight(pxHair, 0x25B98414, fAnimPos, fBlendRight);    // "lisa_hair_spikes_bottom"
}

// Works out the head-turn frame and hair shape weights for a camera direction.
void Simp_OnModelAnimation_System::CalculateHairProportions(const Asura_Euler_3 &xCameraEulerInActorSpace, float &fAnimPos,
                                                            float &fBlendFront, float &fBlendSide, float &fBlendUp,
                                                            float &fBlendDown, float &fBlendLeft, float &fBlendRight)
{
    fAnimPos = fmodf(0.15915494f * xCameraEulerInActorSpace.y, 1.0f);
    if (fAnimPos < 0.0f)
        fAnimPos += 1.0f;
    if (xCameraEulerInActorSpace.x < 0.0f) {
        float fPitch = Asura_Maths::Abs(xCameraEulerInActorSpace.x) / 1.5707964f;
        fBlendUp = Asura_Maths::ClampToRange(2.0f * (fPitch - 0.5f), 0.0f, 1.0f);
        fBlendDown = Asura_Maths::ClampToRange(2.0f * fPitch, 0.0f, 1.0f);
        fBlendFront = 1.0f - fBlendDown;
        fBlendSide = fBlendDown - fBlendUp;
        if (fBlendUp > 0.0f && (fAnimPos < 0.25f || fAnimPos > 0.75f)) {
            float fAdjust;
            if (fAnimPos < 0.25f)
                fAdjust = 0.5f - 2.0f * fAnimPos;
            else
                fAdjust = 2.0f * (fAnimPos - 0.75f);
            float fBlend = fBlendUp;
            if (fBlend > 0.5f)
                fBlend += fAdjust;
            else
                fBlend -= fAdjust;
            fBlendUp = Asura_Maths::ClampToRange(fBlend, 0.0f, 1.0f);
        }
        fBlendRight = 0.0f;
        fBlendLeft = 0.0f;
    } else {
        float fPitch = xCameraEulerInActorSpace.x / 1.5707964f;
        fBlendRight = Asura_Maths::ClampToRange(2.0f * (fPitch - 0.5f), 0.0f, 1.0f);
        fBlendLeft = Asura_Maths::ClampToRange(2.0f * fPitch, 0.0f, 1.0f);
        fBlendFront = 1.0f - fBlendLeft;
        fBlendSide = fBlendLeft - fBlendRight;
        if (fBlendRight > 0.0f && fAnimPos > 0.25f && fAnimPos < 0.75f) {
            float fAdjust;
            if (fAnimPos < 0.5f)
                fAdjust = 2.0f * (fAnimPos - 0.25f);
            else
                fAdjust = 0.5f - 2.0f * (fAnimPos - 0.5f);
            float fBlend = fBlendRight;
            if (fBlend > 0.5f)
                fBlend += fAdjust;
            else
                fBlend -= fAdjust;
            fBlendRight = Asura_Maths::ClampToRange(fBlend, 0.0f, 1.0f);
        }
        fBlendDown = 0.0f;
        fBlendUp = 0.0f;
    }
}

// Links the eyelash animation unless the model has one already.
void Simp_OnModelAnimation_System::AttachEyelashes(Asura_Animation *pxAnimation, unsigned int uEyelashHashID,
                                                   unsigned int uAttachID)
{
    if (!pxAnimation)
        return;
    if (pxAnimation->GetAttachmentByID(50008))
        return;
    Asura_Animation *pxEyelashes = new Asura_Animation(uEyelashHashID);
    if (!pxEyelashes)
        return;
    if (!pxAnimation->LinkAnimation(pxEyelashes, 3198432, true, uAttachID))
        delete pxEyelashes;
    else
        Simp_SpecialFX::CopyLineID(pxEyelashes, pxAnimation);
}
