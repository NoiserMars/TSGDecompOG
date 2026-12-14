// Animation blends. A blend owns the controller it blends to; tweens fade it in and out with a small state machine
// (tween in -> play -> tween out). Animated tween and tween-out are variants of the tween.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AnimationBlend.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_AnimationBlend_Tween::ChangeState(const State eNewState)
{
    m_bHasNewState = 1;
    m_eNewState = eNewState;
    return true;
}

bool Asura_AnimationBlend_Tween::BeginNewState(const State eNewState, Asura_AnimationController &xPreviousController)
{
    switch (eNewState) {
    case STATE_OUT:
        m_pxNextController->HandleMessage(3, 0);
        return true;
    case STATE_TWEEN_IN:
        m_pxNextController->HandleMessage(1, 0);
        return true;
    case STATE_IN:
        if (m_bSyncToNext)
            m_pxNextController->HandleMessage(0, 0);
        if (!m_pxNextController->IsUsingSubsetOfBones())
            xPreviousController.HandleMessage(4, 0);
        return true;
    case STATE_TWEEN_OUT:
        return true;
    }
    return false;
}

bool Asura_AnimationBlend_AnimatedTween::BeginNewState(const State eNewState, Asura_AnimationController &xPreviousController)
{
    switch (eNewState) {
    case STATE_OUT:
        m_pxNextController->HandleMessage(3, 0);
        return true;
    case STATE_TWEEN_IN:
        m_pxNextController->HandleMessage(0, 0);
        return true;
    case STATE_IN:
        if (!m_pxNextController->IsUsingSubsetOfBones())
            xPreviousController.HandleMessage(4, 0);
        return true;
    case STATE_TWEEN_OUT:
        return true;
    }
    return false;
}

Asura_AnimationBlend::~Asura_AnimationBlend()
{
    delete m_pxNextController;
}

void Asura_AnimationBlend::Update(const float fTimeStep, Asura_AnimationController &xPreviousController)
{
    if (m_bSyncToNext) {
        Asura_AnimationMessage_SyncTimerTo xSyncTimerTo;
        xSyncTimerTo.m_fTimeStep = fTimeStep;
        xSyncTimerTo.m_uToAnimationHash = xPreviousController.m_uControllerHash;
        m_pxNextController->HandleMessage(5, &xSyncTimerTo);
    }
}

void Asura_AnimationBlend::SetWeight(const float fWeight)
{
    m_fWeight = fWeight;
}

Asura_AnimationBlend *Asura_AnimationBlend::Duplicate() const
{
    return new Asura_AnimationBlend(m_fWeight, m_bSyncToNext);
}

Asura_AnimationBlend_Tween::Asura_AnimationBlend_Tween(const float fTweenInDuration, const bool bSyncToNext)
    : Asura_AnimationBlend(0.0f, bSyncToNext), m_uFlags(0), m_fTimer(0.0f), m_fTweenInDuration(fTweenInDuration),
      m_fTweenOutDuration(0.0f)
{
    ChangeState(STATE_TWEEN_IN);
}

Asura_AnimationBlend_Tween::Asura_AnimationBlend_Tween(const float fTweenInDuration, const float fTweenOutDuration,
                                                       const bool bSyncToNext)
    : Asura_AnimationBlend(0.0f, bSyncToNext), m_uFlags(0), m_fTimer(0.0f), m_fTweenInDuration(fTweenInDuration),
      m_fTweenOutDuration(fTweenOutDuration)
{
    ChangeState(STATE_TWEEN_IN);
}

void Asura_AnimationBlend_Tween::Update(const float fTimeStep, Asura_AnimationController &xPreviousController)
{
    if (m_bHasNewState && BeginNewState((State)m_eNewState, xPreviousController)) {
        m_eState = m_eNewState;
        m_fTimer = 0.0f;
        m_bHasNewState = 0;
    }
    m_fTimer += fTimeStep;
    Asura_AnimationBlend::Update(fTimeStep, xPreviousController);
    switch (m_eState) {
    case STATE_OUT:
        m_fWeight = 0.0f;
        break;
    case STATE_TWEEN_IN:
        if (m_fTimer < m_fTweenInDuration) {
            if (m_fTweenInDuration)
                m_fWeight = m_fTimer / m_fTweenInDuration;
        } else {
            ChangeState(STATE_IN);
            m_fWeight = 1.0f;
        }
        break;
    case STATE_IN: {
        float fTimeUntilFinished = m_pxNextController->GetTimeUntilFinished();
        if (fTimeUntilFinished < m_fTweenOutDuration) {
            if (m_fTweenOutDuration > 0.0f) {
                ChangeState(STATE_TWEEN_OUT);
                m_fWeight = fTimeUntilFinished / m_fTweenOutDuration;
            } else {
                m_fWeight = 1.0f;
            }
        } else {
            m_fWeight = 1.0f;
        }
        break;
    }
    case STATE_TWEEN_OUT: {
        float fTimeUntilFinished = m_pxNextController->GetTimeUntilFinished();
        if (fTimeUntilFinished > 0.0f) {
            if (m_fTweenOutDuration > 0.0f)
                m_fWeight = fTimeUntilFinished / m_fTweenOutDuration;
        } else {
            ChangeState(STATE_OUT);
            m_fWeight = 0.0f;
        }
        break;
    }
    }
}

Asura_AnimationBlend *Asura_AnimationBlend_Tween::Duplicate() const
{
    Asura_AnimationBlend_Tween *pxTween = new Asura_AnimationBlend_Tween(m_fTweenInDuration, m_fTweenOutDuration,
                                                                        m_bSyncToNext);
    pxTween->m_fWeight = m_fWeight;
    pxTween->m_fTimer = m_fTimer;
    pxTween->m_uFlags = m_uFlags;
    return pxTween;
}

Asura_AnimationBlend_AnimatedTween::Asura_AnimationBlend_AnimatedTween(const float fTweenInDuration,
                                                                       const bool bSyncToNext)
    : Asura_AnimationBlend_Tween(fTweenInDuration, bSyncToNext)
{
}

Asura_AnimationBlend_AnimatedTween::Asura_AnimationBlend_AnimatedTween(const float fTweenInDuration,
                                                                       const float fTweenOutDuration,
                                                                       const bool bSyncToNext)
    : Asura_AnimationBlend_Tween(fTweenInDuration, fTweenOutDuration, bSyncToNext)
{
}

Asura_AnimationBlend *Asura_AnimationBlend_AnimatedTween::Duplicate() const
{
    Asura_AnimationBlend_AnimatedTween *pxTween =
        new Asura_AnimationBlend_AnimatedTween(m_fTweenInDuration, m_fTweenOutDuration, m_bSyncToNext);
    pxTween->m_fWeight = m_fWeight;
    pxTween->m_fTimer = m_fTimer;
    pxTween->m_uFlags = m_uFlags;
    return pxTween;
}

void Asura_AnimationBlend_TweenOut::Update(const float fTimeStep, Asura_AnimationController &xPreviousController)
{
    if (m_pxNextController->IsFinished()) {
        if (m_fInitialWeight < 0.0f)
            m_fInitialWeight = m_fWeight;
        m_fTimer += fTimeStep;
        if (m_fTimer < m_fDuration) {
            m_fWeight = m_fInitialWeight * (1.0f - m_fTimer / m_fDuration);
        } else {
            m_pxNextController->HandleMessage(3, 0);
            m_fWeight = 0.0f;
        }
    }
}

Asura_AnimationBlend *Asura_AnimationBlend_TweenOut::Duplicate() const
{
    Asura_AnimationBlend_TweenOut *pxTweenOut = new Asura_AnimationBlend_TweenOut(m_fDuration);
    pxTweenOut->m_fWeight = m_fWeight;
    pxTweenOut->m_fTimer = m_fTimer;
    pxTweenOut->m_fInitialWeight = m_fInitialWeight;
    pxTweenOut->m_bSyncToNext = m_bSyncToNext;
    return pxTweenOut;
}
