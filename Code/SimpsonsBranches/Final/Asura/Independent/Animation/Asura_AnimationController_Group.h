#ifndef ASURA_ANIMATIONCONTROLLER_GROUP_H
#define ASURA_ANIMATIONCONTROLLER_GROUP_H

// The animation controller group. The definitions are in Asura_AnimationController_Group.cpp.
#include "Asura_AnimationController_Animation.h"
#include "Asura_Hierarchy_Tween.h"
// Controller with a list of child controllers; blends their bone data together in its tween store.
class Asura_AnimationController_Group : public Asura_AnimationController {
public:
    Asura_AnimationController_Group(const unsigned int uControllerHash, const unsigned int uFlags,
                                    const unsigned int uPriority);
    virtual ~Asura_AnimationController_Group();
    bool AddChildController(Asura_AnimationController &xController, Asura_AnimationBlend *pxBlend);
    bool DestroyChildController(Asura_AnimationController *pxController);
    bool DestroyAllChildControllers();
    void CloneTweenStore(const Asura_AnimationController_Group &xGroup);
    virtual void Deactivate();
    virtual unsigned BlendBoneData(const Asura_Hierarchy_Skin &xSkin, unsigned uFirstBone, unsigned uLastBone, float fWeight, Asura_Hierarchy_Tween *pxToTweenStore);
    virtual unsigned BlendBoundingBox(const Asura_Hierarchy_Skin &xSkin, float fWeight, Asura_Hierarchy_Tween *pxToTweenStore);
    virtual bool HandleMessage(unsigned uType, void *pvUserData);
    virtual void UpdateTimers(float fTimeStep, bool bIgnoreTimerFrameStamp);
    virtual bool IsDelta() const { return m_xTweenStore.m_bIsDelta; }
    virtual bool IsUsingSubsetOfBones() const { return m_bIsUsingSubsetOfBones; }
    virtual bool IsFinished() const { return m_pxFirstChildController == 0; }
    virtual float GetTimeUntilFinished() const { return 1e30f; }
    virtual void Duplicate(Asura_Animation *pxDestAnimation) const;
    bool GetMovementOffset(Asura_Vector_3 *pxOutputPos, Asura_Quat *pxOutputQuat) const;
    bool GetVelocity(Asura_Vector_3 &xVelocity) const;

    union {
        unsigned int m_uGroupFlags;                         // 0x24
        struct {
            unsigned int m_uNumChildControllers : 16;
            unsigned int m_bIsUsingSubsetOfBones : 1;
        };
    };
    Asura_Hierarchy_Tween m_xTweenStore;                    // 0x28
    Asura_AnimationController *m_pxFirstChildController;    // 0x88
    Asura_AnimationController *m_pxLastChildController;     // 0x8C
    unsigned int m_uFrameNumberStamp;                       // 0x90
};
typedef char AnimationControllerGroupSize[sizeof(Asura_AnimationController_Group) == 148 ? 1 : -1];
#endif
