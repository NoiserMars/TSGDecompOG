#ifndef ASURA_ANIMATIONBLEND_H
#define ASURA_ANIMATIONBLEND_H

// Animation blends (tweens moving a controller animation's weight in and out over time) and the timer-sync message.
// Base Asura_AnimationBlend is in Asura_AnimationController.h.
#include "Asura_AnimationController.h"

// Asks an animation to sync its timer to another animation's.
class Asura_AnimationMessage_SyncTimerTo {
public:
    unsigned int m_uToAnimationHash;            // 0x00
    float m_fTimeStep;                          // 0x04
};

// Tween blend: weight in -> hold -> weight out, states stepped by a timer.
class Asura_AnimationBlend_Tween : public Asura_AnimationBlend {
public:
    enum State {
        STATE_OUT,
        STATE_TWEEN_IN,
        STATE_IN,
        STATE_TWEEN_OUT,
        MAX_STATES
    };

    Asura_AnimationBlend_Tween(const float fTweenInDuration, const bool bSyncToNext);
    Asura_AnimationBlend_Tween(const float fTweenInDuration, const float fTweenOutDuration, const bool bSyncToNext);
    virtual void Update(const float fTimeStep, Asura_AnimationController &xPreviousController);
protected:
    virtual bool IsTween() const { return true; }
public:
    virtual Asura_AnimationBlend *Duplicate() const;
protected:
    virtual bool ChangeState(const State eNewState);
    virtual bool BeginNewState(const State eNewState, Asura_AnimationController &xPreviousController);
public:

    union {
        unsigned int m_uFlags;                  // 0x14
        struct {
            unsigned int m_eState : 8;
            unsigned int m_eNewState : 8;
            unsigned int m_bHasNewState : 1;
        };
    };
    float m_fTimer;                             // 0x18
    float m_fTweenInDuration;                   // 0x1C
    float m_fTweenOutDuration;                  // 0x20
};
typedef char AsuraAnimationBlendTweenSize[sizeof(Asura_AnimationBlend_Tween) == 36 ? 1 : -1];

// Tween that begins its new states differently from the plain tween.
class Asura_AnimationBlend_AnimatedTween : public Asura_AnimationBlend_Tween {
public:
    Asura_AnimationBlend_AnimatedTween(const float fTweenInDuration, const bool bSyncToNext);
    Asura_AnimationBlend_AnimatedTween(const float fTweenInDuration, const float fTweenOutDuration,
                                       const bool bSyncToNext);
    virtual Asura_AnimationBlend *Duplicate() const;
protected:
    virtual bool BeginNewState(const State eNewState, Asura_AnimationController &xPreviousController);
};

// Tween-out only, over a duration. Initial weight starts unset (-1).
class Asura_AnimationBlend_TweenOut : public Asura_AnimationBlend {
public:
    Asura_AnimationBlend_TweenOut(const float fDuration)
        : Asura_AnimationBlend(1.0f, false), m_fTimer(0.0f), m_fDuration(fDuration), m_fInitialWeight(-1.0f)
    {
    }
    virtual void Update(const float fTimeStep, Asura_AnimationController &xPreviousController);
    virtual Asura_AnimationBlend *Duplicate() const;

protected:
    float m_fTimer;                             // 0x14
    float m_fDuration;                          // 0x18
    float m_fInitialWeight;                     // 0x1C
};
typedef char AsuraAnimationBlendTweenOutSize[sizeof(Asura_AnimationBlend_TweenOut) == 32 ? 1 : -1];

#endif
