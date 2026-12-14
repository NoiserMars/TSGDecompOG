#ifndef ASURA_ANIMATIONCONTROLLER_ANIMATION_H
#define ASURA_ANIMATIONCONTROLLER_ANIMATION_H
class Asura_Animation;
#include "Asura_AnimationController.h"
class Asura_Hierarchy_Anim;
class Asura_Hierarchy_Skin;
class Asura_Hierarchy_Tween;
class Asura_Hierarchy_Bone_RestFrame;
class Asura_Bounding_Box;

// Controller playing one hierarchy animation. Play state, duration, start delay, and the parametric start / end /
// target times it can be played between.
class Asura_AnimationController_Animation : public Asura_AnimationController {
public:
    Asura_AnimationController_Animation(const unsigned int uControllerHash, const unsigned int uFlags,
                                        const unsigned int uPriority, const unsigned int uAnimationHash);
    virtual ~Asura_AnimationController_Animation();
    virtual unsigned BlendBoneData(const Asura_Hierarchy_Skin &xSkin, unsigned uFirstBone, unsigned uLastBone, float fWeight, Asura_Hierarchy_Tween *pxToTweenStore);
    virtual unsigned BlendBoundingBox(const Asura_Hierarchy_Skin &xSkin, float fWeight, Asura_Hierarchy_Tween *pxToTweenStore);
    virtual bool HandleMessage(unsigned uType, void *pvUserData);
    virtual void UpdateTimers(float fTimeStep, bool bIgnoreTimerFrameStamp);
    virtual bool IsDelta() const;
    virtual bool IsUsingSubsetOfBones() const { return (m_uFlags & 0x80000) != 0; }
    virtual bool IsFinished() const { return m_eCurrentState == FINISHED; }
    virtual float GetTimeUntilFinished() const { return m_fTimeUntilFinished; }
    virtual void Duplicate(Asura_Animation *pxDestAnimation) const;

    enum State { INVALID = -1, PAUSED, PLAYING, FINISHED, MAX_STATES };
    void PlaySoundsForLastFrame() const;
    int GetFlagsForLastFrame() const;
    // Requests the playing state unless the animation is already playing.
    bool Play()
    {
        if (IsPlaying())
            return false;
        return ChangeState(PLAYING);
    }
    // Requests the paused state when the animation is playing.
    bool Pause()
    {
        if (!IsPlaying())
            return false;
        return ChangeState(PAUSED);
    }
    // Requests the finished state unless the animation has finished.
    bool Stop()
    {
        if (IsFinished())
            return false;
        return ChangeState(FINISHED);
    }
    bool IsPlaying() const { return m_eCurrentState == PLAYING; }
    bool IsPaused() const { return m_eCurrentState == PAUSED; }
    bool IsMirrored() const { return (m_uFlags & 0x40000) != 0; }
    bool ChangeState(const State eNewState);
    void SetTimeDelay(const float fTimeDelay);
    void SetDurationFromSpeed(const Asura_Hierarchy_Skin *pxSkin, const float fSpeed);
    void SetDuration(const float fDuration);
    Asura_Hierarchy_Anim *GetAnimation() const { return m_pxAnimation; }
    // Plays the animation backwards.
    void SetReversed(const bool bReversed)
    {
        if (bReversed)
            m_uFlags |= 0x20000;
        else
            m_uFlags &= ~0x20000;
    }
    // Loops the animation.
    void SetLooped(const bool bLooped)
    {
        if (bLooped)
            m_uFlags |= 0x10000;
        else
            m_uFlags &= ~0x10000;
    }
    bool IsLooped() const { return (m_uFlags & 0x10000) != 0; }
    bool IsReversed() const { return (m_uFlags & 0x20000) != 0; }
    // Whether a looped animation went round its end in the last update.
    bool HasLoopedThisFrame() const
    {
        if (IsLooped()) {
            if (IsReversed())
                return m_fOldAnimPlayed < m_fAnimPlayed;
            return m_fOldAnimPlayed > m_fAnimPlayed;
        }
        return false;
    }
    void SetParametricStartTime(const float fTime);
    void SetParametricEndTime(const float fTime);
    void SetParametricTimer(const float fTime, const bool bPlayToTime);
    // Sets a stop time; the animation stops on reaching it.
    void SetParametricTargetTime(const float fTime);
    float GetParametricStartTime() const { return m_fParametricStartTime; }
    float GetParametricEndTime() const { return m_fParametricEndTime; }
    float GetParametricTimer() const { return m_fParametricTimer; }
protected:
    bool InitialiseAnimation();
    void UpdateAnimPlayed();
    bool CalculateBoundingBox(const Asura_Hierarchy_Skin &xSkin, const Asura_Hierarchy_Tween &xTweenStore,
                              Asura_Bounding_Box &xBB) const;
    bool CalculateBoneRelativeData(const Asura_Hierarchy_Skin &xSkin, const unsigned int uBone,
                                   Asura_Hierarchy_Bone_RestFrame &xOutput) const;
    float GetAdjustedAnimPlayed() const;
    // Whether the interval fStart..fEnd overlaps fIntervalStart..fIntervalEnd.
    static bool IntervalIntersects(const float fStart, const float fEnd, const float fIntervalStart,
                                   const float fIntervalEnd)
    {
        // Either end of the first interval inside the second, or either end of the second inside the first.
        if ((fStart >= fIntervalStart && fStart <= fIntervalEnd) || (fEnd >= fIntervalStart && fEnd <= fIntervalEnd))
            return true;
        if ((fIntervalStart >= fStart && fIntervalStart <= fEnd) || (fIntervalEnd >= fStart && fIntervalEnd <= fEnd))
            return true;
        return false;
    }
public:
    unsigned m_uAnimationHash;                                              // 0x24
    Asura_Hierarchy_Anim *m_pxAnimation;                                    // 0x28
    State m_eCurrentState, m_eNewState;                                     // 0x2C, 0x30
    float m_fDuration, m_fOneOverDuration, m_fTimeDelay;                    // 0x34, 0x38, 0x3C
    float m_fParametricStartTime, m_fParametricEndTime, m_fParametricTimer; // 0x40, 0x44, 0x48
    float m_fParametricTargetTime;                                          // 0x4C
    bool m_bHasParametricTargetTime;                                        // 0x50
    float m_fAnimPlayed, m_fOldAnimPlayed, m_fTimeUntilFinished;            // 0x54, 0x58, 0x5C
};
// Layout checks
typedef char AnimationControllerAnimationSize[sizeof(Asura_AnimationController_Animation) == 96 ? 1 : -1];
#define ANIM_CONTROLLER_OFFSET(type, field, offset) \
    typedef char ControllerOffset_##field[(unsigned)&((type *)0)->field == offset ? 1 : -1]
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_szName, 4);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_pxAsuraAnimation, 8);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_uControllerHash, 12);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_uParentControllerHash, 16);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_uFlags, 20);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_uPriority, 24);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_pxBlendToNextController, 28);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController, m_pxBlendToPreviousController, 32);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_uAnimationHash, 36);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_pxAnimation, 40);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_eCurrentState, 44);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_eNewState, 48);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fDuration, 52);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fOneOverDuration, 56);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fTimeDelay, 60);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fParametricStartTime, 64);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fParametricEndTime, 68);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fParametricTimer, 72);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fParametricTargetTime, 76);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_bHasParametricTargetTime, 80);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fAnimPlayed, 84);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fOldAnimPlayed, 88);
ANIM_CONTROLLER_OFFSET(Asura_AnimationController_Animation, m_fTimeUntilFinished, 92);
#undef ANIM_CONTROLLER_OFFSET
#endif
