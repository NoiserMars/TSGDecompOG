// Primary animation wrapper; drives an animation's controllers for the game. Game anim flags -> controller flags and
// a blend. Starts uniquely hashed controller animations: the primary one is remembered by hash, the rest are
// one-shots. Timer queries and settings go to the controller a handle names (0 = primary, else the controller's hash).
// Reversed range: the controller is flagged and both times mirrored (1 - t).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_Animation_PrimaryWrapper::s_uUniqueAnimationHash = 1;

// Game animation flags -> controller flags.
unsigned int Asura_Animation_PrimaryWrapper::ConvertAnimFlagsToControllerFlags(const int iAnimFlags)
{
    unsigned int uControllerFlags = 1;
    if (iAnimFlags & 1)
        uControllerFlags |= 0x10000;
    if (iAnimFlags & 4)
        uControllerFlags |= 0x20000;
    if (iAnimFlags & 0x400)
        uControllerFlags |= 0x40000;
    if (iAnimFlags & 8)
        uControllerFlags |= 2;
    if (iAnimFlags & 0x200)
        uControllerFlags |= 0x1c00000;
    if (!(iAnimFlags & 0x40)) {
        if (iAnimFlags & 0x800)
            uControllerFlags |= 0x100000;
        if (iAnimFlags & 0x1000)
            uControllerFlags |= 0x200000;
    } else {
        uControllerFlags |= 0x300000;
    }
    return uControllerFlags;
}

// The blend the animation flags ask for, if any.
Asura_AnimationBlend *Asura_Animation_PrimaryWrapper::ConvertAnimFlagsToBlend(const int iAnimFlags,
                                                                              const float fTweenDuration)
{
    Asura_AnimationBlend *pxBlend;
    if (iAnimFlags & 2)
        pxBlend = new Asura_AnimationBlend_Tween(fTweenDuration, false);
    else if (iAnimFlags & 0x10)
        pxBlend = new Asura_AnimationBlend_Tween(fTweenDuration, true);
    else if (iAnimFlags & 0x20)
        pxBlend = new Asura_AnimationBlend_TweenOut(fTweenDuration);
    else if (iAnimFlags & 0x80)
        pxBlend = new Asura_AnimationBlend_AnimatedTween(fTweenDuration, false);
    else if (iAnimFlags & 0x100)
        pxBlend = new Asura_AnimationBlend_AnimatedTween(fTweenDuration, true);
    else
        pxBlend = new Asura_AnimationBlend_Tween(0.0f, false);
    return pxBlend;
}

// Starts the primary animation over a range of its timeline.
int Asura_Animation_PrimaryWrapper::PlayAnimToPos(const unsigned int uAnimHash, float fStartTimer,
                                                  float fEndTimer, const int iAnimFlags, const float fTweenDuration)
{
    unsigned int uControllerFlags = ConvertAnimFlagsToControllerFlags(iAnimFlags) | 0x10000 | 8;
    if (fStartTimer > fEndTimer) {
        uControllerFlags |= 0x20000;
        fStartTimer = 1.0f - fStartTimer;
        fEndTimer = 1.0f - fEndTimer;
    }
    Asura_AnimationBlend *pxBlend = ConvertAnimFlagsToBlend(iAnimFlags, fTweenDuration);
    Asura_AnimationController_Animation *pxNewAnimation =
        m_pxAnimation->CreateControllerAnimation(s_uUniqueAnimationHash++, uControllerFlags, 0x8000, uAnimHash, pxBlend, 0);
    if (pxNewAnimation) {
        if (!pxBlend && m_uPrimaryControllerHash)
            m_uPrimaryControllerHash = 0;
        pxNewAnimation->SetParametricTimer(fStartTimer, true);
        if (!(iAnimFlags & 1))
            pxNewAnimation->SetParametricTargetTime(fEndTimer);
        if (pxNewAnimation->ChangeState(Asura_AnimationController_Animation::PLAYING))
            m_uPrimaryControllerHash = pxNewAnimation->m_uControllerHash;
    }
    return m_uPrimaryControllerHash;
}

// Starts a new primary animation.
int Asura_Animation_PrimaryWrapper::StartAnim2(const unsigned int uAnimHash, const int iAnimFlags,
                                               const float fTweenDuration, const float fTimeDelay)
{
    unsigned int uControllerFlags = ConvertAnimFlagsToControllerFlags(iAnimFlags) | 8;
    Asura_AnimationBlend *pxBlend = ConvertAnimFlagsToBlend(iAnimFlags, fTweenDuration);
    Asura_AnimationController_Animation *pxNewAnimation =
        m_pxAnimation->CreateControllerAnimation(s_uUniqueAnimationHash++, uControllerFlags, 0x8000, uAnimHash, pxBlend, 0);
    if (pxNewAnimation) {
        if (!pxBlend && m_uPrimaryControllerHash)
            m_uPrimaryControllerHash = 0;
        pxNewAnimation->SetTimeDelay(fTimeDelay);
        if (pxNewAnimation->ChangeState(Asura_AnimationController_Animation::PLAYING))
            m_uPrimaryControllerHash = pxNewAnimation->m_uControllerHash;
    }
    return m_uPrimaryControllerHash;
}

// Adds a one-shot animation on top of the primary one.
int Asura_Animation_PrimaryWrapper::AddOneShotAnim2(const unsigned int uAnimHash, const float fWeight,
                                                    const int iAnimFlags, const float fTimeDelay)
{
    unsigned int uControllerFlags = ConvertAnimFlagsToControllerFlags(iAnimFlags);
    Asura_AnimationController_Animation *pxNewAnimation =
        m_pxAnimation->CreateControllerAnimation(s_uUniqueAnimationHash++, uControllerFlags, 0, uAnimHash,
                                                 new Asura_AnimationBlend(fWeight, false), 0);
    if (!pxNewAnimation)
        return -1;
    pxNewAnimation->SetTimeDelay(fTimeDelay);
    pxNewAnimation->ChangeState(Asura_AnimationController_Animation::PLAYING);
    return pxNewAnimation->m_uControllerHash;
}

// Adds a one-shot animation over a range of its timeline.
int Asura_Animation_PrimaryWrapper::PlayOneShotAnimToPos(const unsigned int uAnimHash, const float fWeight,
                                                         float fStartTimer, float fEndTimer,
                                                         const int iAnimFlags)
{
    unsigned int uControllerFlags = ConvertAnimFlagsToControllerFlags(iAnimFlags);
    if (fStartTimer > fEndTimer) {
        uControllerFlags |= 0x20000;
        fStartTimer = 1.0f - fStartTimer;
        fEndTimer = 1.0f - fEndTimer;
    }
    Asura_AnimationController_Animation *pxNewAnimation =
        m_pxAnimation->CreateControllerAnimation(s_uUniqueAnimationHash++, uControllerFlags, 0, uAnimHash,
                                                 new Asura_AnimationBlend(fWeight, false), 0);
    if (!pxNewAnimation)
        return -1;
    pxNewAnimation->SetParametricTimer(fStartTimer, true);
    if (!(iAnimFlags & 1))
        pxNewAnimation->SetParametricTargetTime(fEndTimer);
    pxNewAnimation->ChangeState(Asura_AnimationController_Animation::PLAYING);
    return pxNewAnimation->m_uControllerHash;
}

void Asura_Animation_PrimaryWrapper::RemoveOneShotAnim(const int iHandle)
{
    m_pxAnimation->DestroyController(iHandle);
}

// Removes every one-shot animation (the traversal removes each controller that isn't the primary).
// NOTE: nothing calls these, so the build drops them; their bodies are only partly known.
bool Asura_Animation_PrimaryWrapper::DestroyOneShotAnimation_Traverse(unsigned int uHash,
                                                                      Asura_AnimationController_Animation **ppxData,
                                                                      void *pUserData)
{
    if (!((*ppxData)->m_uFlags & 8))
        ((Asura_Animation_PrimaryWrapper *)pUserData)->RemoveOneShotAnim(uHash);
    return true;
}

void Asura_Animation_PrimaryWrapper::RemoveAllOneShotAnims()
{
    m_pxAnimation->m_xControllerAnimationContainer.Traverse(DestroyOneShotAnimation_Traverse, this);
}

bool Asura_Animation_PrimaryWrapper::GetLooped(const int iHandle) const
{
    const Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(iHandle);
    if (!pxController)
        return false;
    return (pxController->m_uFlags & 0x10000) != 0;
}

float Asura_Animation_PrimaryWrapper::GetTimer(const int iHandle) const
{
    const Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(iHandle);
    if (!pxController)
        return 0.0f;
    return pxController->m_fParametricTimer;
}

void Asura_Animation_PrimaryWrapper::SetEndTime(const float fEndTime, const int iHandle)
{
    Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(iHandle);
    if (pxController)
        pxController->SetParametricEndTime(fEndTime);
}

float Asura_Animation_PrimaryWrapper::GetEndTime(const int iHandle) const
{
    const Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(iHandle);
    if (!pxController)
        return 0.0f;
    return pxController->m_fParametricEndTime;
}

void Asura_Animation_PrimaryWrapper::SetTimeDelay(const float fTimeDelay, const int iHandle)
{
    Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(iHandle);
    if (pxController)
        pxController->SetTimeDelay(fTimeDelay);
}

void Asura_Animation_PrimaryWrapper::SetAnimDurationBySpeed(const float fSpeed, const int iHandle)
{
    Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(iHandle);
    if (pxController)
        pxController->SetDurationFromSpeed(m_pxAnimation->Skin, fSpeed);
}

// DOES_NOTHING: the tween duration cannot be changed once started.
void Asura_Animation_PrimaryWrapper::SetTweenDuration(const float, const int)
{
}

unsigned int Asura_Animation_PrimaryWrapper::GetPrimaryAnimHashID() const
{
    const Asura_AnimationController_Animation *pxController = GetAnimationFromHandle(0);
    if (!pxController)
        return 0;
    return pxController->m_uAnimationHash;
}

int Asura_Animation_PrimaryWrapper::GetFlagsForAllAnimsLastFrame() const
{
    return m_pxAnimation->GetFlagsForAllAnimsLastFrame();
}
