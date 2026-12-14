// Controller groups: child controllers joined by blends, in priority order. Each update the children's bone data and
// bounding boxes are blended into the group's tween store, each weighted by the blend before it; the store is then
// added or blended into the parent's. Finished children are destroyed during the timer update.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AnimationController_Group.h"
#include "Asura_AnimationBlend.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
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

inline Asura_Quat Asura_Quat::ScaleRotation(float fScale) const
{
    Asura_Quat xResult;
    xResult.NLerp(Asura_Maths::IdentityQuat, *this, fScale);
    return xResult;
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

// Interpolates the movement offset towards no movement (position towards zero, rotation slerped towards identity);
// false if the store has none.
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

Asura_AnimationController_Group::Asura_AnimationController_Group(const unsigned int uControllerHash,
                                                                 const unsigned int uFlags,
                                                                 const unsigned int uPriority)
    : Asura_AnimationController(uControllerHash, uFlags, uPriority), m_uGroupFlags(0), m_pxFirstChildController(0),
      m_pxLastChildController(0), m_uFrameNumberStamp(0)
{
}

// Leaves the animation's group tree and destroys the children.
Asura_AnimationController_Group::~Asura_AnimationController_Group()
{
    m_pxAsuraAnimation->m_xControllerGroupContainer.DeleteNodeByHash(m_uControllerHash);
    DestroyAllChildControllers();
}

// Adds a child. No blend: replaces every current child. With a blend: inserted in priority order (behind children of
// higher or equal priority), the blend joining it to the child before it.
bool Asura_AnimationController_Group::AddChildController(Asura_AnimationController &xController,
                                                         Asura_AnimationBlend *pxBlend)
{
    if (!xController.m_pxBlendToNextController) {
        xController.m_uParentControllerHash = m_uControllerHash;
        if (!pxBlend) {
            Asura_AnimationController *pxCurrentController = m_pxFirstChildController;
            while (pxCurrentController) {
                Asura_AnimationBlend *pxNextBlend = pxCurrentController->GetBlendToNextController();
                Asura_AnimationController *pxNextController = !pxNextBlend ? 0 : pxNextBlend->GetNextController();
                m_pxAsuraAnimation->DestroyController(pxCurrentController->m_uControllerHash);
                pxCurrentController = pxNextController;
            }
            m_pxFirstChildController = &xController;
            m_pxLastChildController = &xController;
            m_uNumChildControllers++;
            return true;
        }

        unsigned int uPriority = xController.m_uPriority;
        Asura_AnimationController *pxCurrentController = m_pxLastChildController;
        Asura_AnimationBlend *pxNextBlend = 0;
        if (!pxCurrentController) {
            m_pxFirstChildController = &xController;
            m_pxLastChildController = &xController;
            delete pxBlend;
            m_uNumChildControllers++;
            return true;
        }
        do {
            if (uPriority <= pxCurrentController->m_uPriority) {
                pxCurrentController->m_pxBlendToNextController = pxBlend;
                pxBlend->m_pxNextController = &xController;
                xController.m_pxBlendToPreviousController = pxBlend;
                pxBlend->m_pxPreviousController = pxCurrentController;
                if (!pxNextBlend) {
                    m_pxLastChildController = &xController;
                } else {
                    xController.m_pxBlendToNextController = pxNextBlend;
                    pxNextBlend->m_pxPreviousController = &xController;
                }
                m_uNumChildControllers++;
                return true;
            }
            pxNextBlend = pxCurrentController->m_pxBlendToPreviousController;
            pxCurrentController = !pxNextBlend ? 0 : pxNextBlend->m_pxPreviousController;
        } while (pxCurrentController);

        m_pxFirstChildController->m_pxBlendToPreviousController = pxBlend;
        pxBlend->m_pxPreviousController = &xController;
        xController.m_pxBlendToNextController = pxBlend;
        pxBlend->m_pxNextController = m_pxFirstChildController;
        m_pxFirstChildController = &xController;
        m_uNumChildControllers++;
        return true;
    }
    return false;
}

// Unlinks a child, joins its neighbours and deletes it (with the blend before it).
bool Asura_AnimationController_Group::DestroyChildController(Asura_AnimationController *pxController)
{
    Asura_AnimationBlend *pxPreviousBlend = 0;
    Asura_AnimationController *pxPreviousController = 0;
    Asura_AnimationController *pxCurrentController = m_pxFirstChildController;
    while (pxCurrentController) {
        Asura_AnimationBlend *pxNextBlend = pxCurrentController->GetBlendToNextController();
        Asura_AnimationController *pxNextController = !pxNextBlend ? 0 : pxNextBlend->GetNextController();
        if (pxCurrentController == pxController) {
            m_uNumChildControllers--;
            if (!pxPreviousController) {
                m_pxFirstChildController = pxNextController;
                if (!pxNextController) {
                    m_pxLastChildController = pxPreviousController;
                } else {
                    pxNextBlend->m_pxNextController = 0;
                    pxNextController->m_pxBlendToPreviousController = pxPreviousBlend;
                }
                delete pxController;
                return true;
            }
            pxPreviousController->m_pxBlendToNextController = pxNextBlend;
            if (!pxNextBlend)
                m_pxLastChildController = pxPreviousController;
            else
                pxNextBlend->m_pxPreviousController = pxPreviousController;
            pxPreviousBlend->m_pxPreviousController = 0;
            pxCurrentController->m_pxBlendToNextController = 0;
            delete pxPreviousBlend;
            return true;
        }
        pxPreviousBlend = pxNextBlend;
        pxPreviousController = pxCurrentController;
        pxCurrentController = pxNextController;
    }
    return false;
}

// Deletes the first child, which deletes the rest through its blends.
bool Asura_AnimationController_Group::DestroyAllChildControllers()
{
    delete m_pxFirstChildController;
    m_pxFirstChildController = 0;
    m_pxLastChildController = 0;
    m_uGroupFlags = 0;
    return true;
}

void Asura_AnimationController_Group::CloneTweenStore(const Asura_AnimationController_Group &xGroup)
{
    m_xTweenStore.Copy(&xGroup.m_xTweenStore);
}

// Frees the tween store unless flag 0x20000 keeps it.
void Asura_AnimationController_Group::Deactivate()
{
    if (!(m_uFlags & 0x20000))
        m_xTweenStore.DeleteTweenStore();
    Asura_AnimationController::Deactivate();
}

// Blends the active children's bounding boxes (each weighted by the preceding blend) into the group's store, then adds
// or blends the store's box, vel and movement into the target store. No target: rest pose used.
unsigned Asura_AnimationController_Group::BlendBoundingBox(const Asura_Hierarchy_Skin &xSkin, float fWeight,
                                                           Asura_Hierarchy_Tween *pxToTweenStore)
{
    unsigned int uNumUpdated = 0;
    m_xTweenStore.SetNumberOfBones(xSkin.NumberOfBones);
    m_xTweenStore.ResetVelocityFlags();
    Asura_AnimationController *pxCurrentController = m_pxFirstChildController;
    if (pxCurrentController) {
        float fPreviousWeight = 1.0f;
        while (pxCurrentController) {
            Asura_AnimationBlend *pxNextBlend = pxCurrentController->GetBlendToNextController();
            Asura_AnimationController *pxNextController = !pxNextBlend ? 0 : pxNextBlend->GetNextController();
            if (pxCurrentController->IsActive())
                uNumUpdated += fPreviousWeight > 0.0f ? pxCurrentController->BlendBoundingBox(xSkin, fPreviousWeight, &m_xTweenStore) : 0;
            if (pxNextBlend)
                fPreviousWeight = pxNextBlend->GetWeight();
            pxCurrentController = pxNextController;
        }
    }

    if (!pxToTweenStore) {
        m_xTweenStore.FillBoundingBoxWithRestPose(xSkin);
    } else if (uNumUpdated) {
        if (IsDelta()) {
            m_xTweenStore.AddBoundingBox(fWeight, *pxToTweenStore);
            m_xTweenStore.AddVelocity(fWeight, *pxToTweenStore);
            m_xTweenStore.AddAngularVelocity(fWeight, *pxToTweenStore);
            m_xTweenStore.AddMovementOffset(fWeight, *pxToTweenStore);
        } else {
            m_xTweenStore.BlendBoundingBox(fWeight, *pxToTweenStore);
            m_xTweenStore.BlendVelocity(fWeight, *pxToTweenStore);
            m_xTweenStore.BlendAngularVelocity(fWeight, *pxToTweenStore);
            m_xTweenStore.BlendMovementOffset(fWeight, *pxToTweenStore);
        }
    }
    return uNumUpdated;
}

// As BlendBoundingBox, for the bones uFirstBone to uLastBone.
unsigned Asura_AnimationController_Group::BlendBoneData(const Asura_Hierarchy_Skin &xSkin, unsigned uFirstBone,
                                                        unsigned uLastBone, float fWeight,
                                                        Asura_Hierarchy_Tween *pxToTweenStore)
{
    unsigned int uNumUpdated = 0;
    m_xTweenStore.SetNumberOfBones(xSkin.NumberOfBones);
    Asura_AnimationController *pxCurrentController = m_pxFirstChildController;
    if (pxCurrentController) {
        float fPreviousWeight = 1.0f;
        while (pxCurrentController) {
            Asura_AnimationBlend *pxNextBlend = pxCurrentController->GetBlendToNextController();
            Asura_AnimationController *pxNextController = !pxNextBlend ? 0 : pxNextBlend->GetNextController();
            if (pxCurrentController->IsActive())
                uNumUpdated += fPreviousWeight > 0.0f ? pxCurrentController->BlendBoneData(xSkin, uFirstBone, uLastBone, fPreviousWeight, &m_xTweenStore) : 0;
            if (pxNextBlend)
                fPreviousWeight = pxNextBlend->GetWeight();
            pxCurrentController = pxNextController;
        }
    }

    if (!pxToTweenStore) {
        m_xTweenStore.FillBoneDataWithRestPose(uFirstBone, uLastBone, xSkin);
    } else if (uNumUpdated) {
        if (IsDelta())
            m_xTweenStore.AddBoneData(uFirstBone, uLastBone, fWeight, *pxToTweenStore);
        else
            m_xTweenStore.BlendBoneData(uFirstBone, uLastBone, fWeight, *pxToTweenStore);
    }
    return uNumUpdated;
}

// Passes the message to every child; flag 0x10000 makes the group take messages 3 and 4 itself.
bool Asura_AnimationController_Group::HandleMessage(unsigned uType, void *pvUserData)
{
    if ((m_uFlags & 0x10000) && uType >= 3 && uType <= 4)
        return true;
    Asura_AnimationController *pxCurrentController = m_pxFirstChildController;
    bool bHandledMessage = false;
    while (pxCurrentController) {
        Asura_AnimationBlend *pxNextBlend = pxCurrentController->m_pxBlendToNextController;
        Asura_AnimationController *pxNextController = !pxNextBlend ? 0 : pxNextBlend->m_pxNextController;
        if (pxCurrentController->HandleMessage(uType, pvUserData))
            bHandledMessage = true;
        pxCurrentController = pxNextController;
    }
    return bHandledMessage;
}

// Once per frame: updates the children's timers and blends, destroys finished children flagged to go (flag 2), and
// records whether every child is a delta and uses a subset of the bones.
void Asura_AnimationController_Group::UpdateTimers(float fTimeStep, bool bIgnoreTimerFrameStamp)
{
    if (!bIgnoreTimerFrameStamp && m_uFrameNumberStamp == Asura_Timers::GetFrameNumber())
        return;
    m_uFrameNumberStamp = Asura_Timers::GetFrameNumber();
    Asura_AnimationController *pxCurrentController = m_pxFirstChildController;
    if (pxCurrentController) {
        bool bIsDelta = true;
        bool bIsUsingSubsetOfBones = true;
        while (pxCurrentController) {
            Asura_AnimationBlend *pxNextBlend = pxCurrentController->GetBlendToNextController();
            Asura_AnimationController *pxNextController = !pxNextBlend ? 0 : pxNextBlend->m_pxNextController;
            bool bDestroy = false;
            if ((pxCurrentController->m_uFlags & 2) && pxCurrentController->IsFinished())
                bDestroy = true;
            if (!bDestroy) {
                pxCurrentController->UpdateTimers(fTimeStep, bIgnoreTimerFrameStamp);
                bIsDelta &= pxCurrentController->IsDelta();
                bIsUsingSubsetOfBones &= pxCurrentController->IsUsingSubsetOfBones();
            }
            if (pxNextBlend)
                pxNextBlend->Update(fTimeStep, *pxCurrentController);
            if (bDestroy)
                m_pxAsuraAnimation->DestroyController(pxCurrentController->m_uControllerHash);
            pxCurrentController = pxNextController;
        }
        m_xTweenStore.m_bIsDelta = bIsDelta;
        m_bIsUsingSubsetOfBones = bIsUsingSubsetOfBones;
    }
}

// The store's movement offset, if it has one.
bool Asura_AnimationController_Group::GetMovementOffset(Asura_Vector_3 *pxOutputPos, Asura_Quat *pxOutputQuat) const
{
    if (m_xTweenStore.m_bHasMovementOffset) {
        if (pxOutputPos)
            *pxOutputPos = m_xTweenStore.m_xMovementOffsetPosition;
        if (pxOutputQuat)
            *pxOutputQuat = m_xTweenStore.m_xMovementOffsetQuat;
        return true;
    }
    return false;
}

// The store's velocity, if it has one.
bool Asura_AnimationController_Group::GetVelocity(Asura_Vector_3 &xVelocity) const
{
    return m_xTweenStore.GetVelocity(xVelocity);
}

// Builds the same group (with a copy of the preceding blend) under the matching parent in another animation, and
// duplicates the children into it.
void Asura_AnimationController_Group::Duplicate(Asura_Animation *pxDestAnimation) const
{
    Asura_AnimationController_Group *pxParentGroup = pxDestAnimation->GetControllerGroupFromHash(m_uParentControllerHash);
    Asura_AnimationBlend *pxBlend = m_pxBlendToPreviousController ? m_pxBlendToPreviousController->Duplicate() : 0;
    Asura_AnimationController_Group *pxNewGroup =
        pxDestAnimation->CreateControllerGroup(m_uControllerHash, m_uFlags, m_uPriority, pxBlend, pxParentGroup);
    pxNewGroup->m_uFrameNumberStamp = m_uFrameNumberStamp;
    Asura_AnimationController *pxController = m_pxFirstChildController;
    while (pxController) {
        pxController->Duplicate(pxDestAnimation);
        pxController = pxController->m_pxBlendToNextController ?
            pxController->m_pxBlendToNextController->m_pxNextController : 0;
    }
}
