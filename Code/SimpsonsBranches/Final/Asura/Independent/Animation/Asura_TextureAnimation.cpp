// Texture animations. The handler keeps them in a hash tree by name hash and advances their own controllers. State
// for a controller = UV offset and material flags of the frame at the controller's time (looping, back and forth,
// interpolated or random).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_TextureAnimation.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Timers.h"
#include "Asura_Message.h"
#include "Asura_ServerEntity_EnvTextureAnimControl.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Last state asked for; kept for the rest of the frame.
static unsigned int g_uCachedAnimHash;
static const Asura_TextureAnimationController *g_pxCachedAnimController;
static Asura_TextureAnimationOutputComplete g_xCachedOutput;
static unsigned int g_uCachedFrameStamp;
static bool g_bCachedReturnValue;

Asura_TextureAnimation_Handler Asura_TextureAnimation_System::s_xHandler;

inline Asura_TextureAnimation::~Asura_TextureAnimation()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEXTURE_ANIMATION);
    if (m_pxSequences) {
        delete[] m_pxSequences;
        m_pxSequences = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

// Advances the animation's own controller by the game time.
inline void Asura_TextureAnimation::UpdateGlobalControllerTimer()
{
    m_xAnimController.UpdateTimer(Asura_Timers::s_fGameTime);
}

// Deletes every animation.
void Asura_TextureAnimation_Handler::Reset()
{
    m_xAnimTree.Reset();
}

Asura_TextureAnimation_Handler::~Asura_TextureAnimation_Handler()
{
}

void Asura_TextureAnimation_Handler::Update()
{
    m_xAnimTree.Traverse(UpdateAnimationControllersCallback);
}

void Asura_TextureAnimation_Handler::UpdateAnimationControllersCallback(unsigned int uHash,
                                                                        Asura_TextureAnimation *pxAnim)
{
    pxAnim->UpdateGlobalControllerTimer();
}

// Adds an animation under the name's hash. If one exists it's returned instead (and false).
bool Asura_TextureAnimation_Handler::NewAnimation(const char *pszName, Asura_TextureAnimation *&pxOutputAnim)
{
    unsigned int uHash = Asura_GetHashID(pszName);
    pxOutputAnim = m_xAnimTree.AddNode(uHash);
    if (pxOutputAnim) {
        pxOutputAnim->m_xName = pszName;
        return true;
    }
    pxOutputAnim = GetAnimationByHash(uHash);
    return false;
}

// Sets the sequence and speed (sent as hundredths) of the animation a message names.
void Asura_TextureAnimation_Handler::Update(const Asura_Message_EnvironmentTextureAnimation *pxData)
{
    Asura_TextureAnimation *pxAnim = GetAnimationByHash(pxData->m_uAnimHash);
    if (pxAnim) {
        pxAnim->SetSequence(pxData->m_ucSequence);
        pxAnim->SetSpeed((float)pxData->m_sSpeed / 100.0f);
    }
}

// Works out the animation's state for the controller, unless already done this frame.
inline bool Asura_TextureAnimation_Handler::UpdateCachedAnimationState(unsigned int uAnimHash,
                                                                       const Asura_TextureAnimationController *pxController)
{
    unsigned int uFrameStamp = Asura_Timers::s_uFrameNumber;
    if (uAnimHash == g_uCachedAnimHash && g_pxCachedAnimController == pxController &&
        uFrameStamp == g_uCachedFrameStamp)
        return g_bCachedReturnValue;
    Asura_TextureAnimation *pxAnim = GetAnimationByHash(uAnimHash);
    if (pxAnim)
        g_bCachedReturnValue = pxAnim->GetAnimationState(pxController, &g_xCachedOutput);
    else
        g_bCachedReturnValue = false;
    g_uCachedAnimHash = uAnimHash;
    g_pxCachedAnimController = pxController;
    g_uCachedFrameStamp = uFrameStamp;
    return g_bCachedReturnValue;
}

bool Asura_TextureAnimation_Handler::GetAnimationState(unsigned int uAnimHash,
                                                       const Asura_TextureAnimationController *pxController,
                                                       Asura_TextureAnimationOutput *pxOutput)
{
    if (!uAnimHash)
        return false;
    if (UpdateCachedAnimationState(uAnimHash, pxController)) {
        pxOutput->m_fUOffset = g_xCachedOutput.m_fUOffset;
        pxOutput->m_fVOffset = g_xCachedOutput.m_fVOffset;
        return true;
    }
    return false;
}

// Flags with the frame's added flags set and removed flags cleared.
unsigned int Asura_TextureAnimation_Handler::GetMaterialFlags(unsigned int uAnimHash,
                                                              const Asura_TextureAnimationController *pxController,
                                                              unsigned int uInitialFlags)
{
    if (uAnimHash && UpdateCachedAnimationState(uAnimHash, pxController))
        return (uInitialFlags | g_xCachedOutput.m_uAddedMaterialFlags) & ~g_xCachedOutput.m_uRemovedMaterialFlags;
    return uInitialFlags;
}

void Asura_TextureAnimation_System::Initialise()
{
}

void Asura_TextureAnimation_System::Shutdown()
{
    Asura_TextureAnimation_Handler &xHandler = s_xHandler;
    xHandler.Reset();
}

void Asura_TextureAnimation_System::Reset()
{
    Asura_TextureAnimation_Handler &xHandler = s_xHandler;
    xHandler.Reset();
}

// Frame at the controller's time (the anim's own controller if none given). Looping sequences wrap the time (the own
// controller keeps the wrapped time); back-and-forth sequences run twice as long and come back.
bool Asura_TextureAnimation::GetAnimationState(const Asura_TextureAnimationController *pxController,
                                               Asura_TextureAnimationOutputComplete *pxOutput) const
{
    bool bGlobalController = !pxController;
    if (!pxController)
        pxController = &m_xAnimController;
    if (pxController->m_uSequence >= m_uNumberOfSequences)
        return false;

    const Asura_TextureAnimationSequence *pxSeq = &m_pxSequences[pxController->m_uSequence];
    float fTimer = pxController->m_fTimer;
    float fDuration = pxSeq->m_fDuration;
    float fModifiedDuration = pxSeq->m_bLoopBackAndForth ? 2.0f * fDuration : fDuration;
    if (pxController->m_fTimer > fModifiedDuration) {
        if (pxSeq->m_bLoop || pxSeq->m_bLoopBackAndForth) {
            if (fModifiedDuration) {
                fTimer -= fModifiedDuration * (float)(int)(fTimer / fModifiedDuration);
                fTimer = Asura_Maths::ClampToRange(fTimer, 0.0f, fModifiedDuration);
            } else {
                fTimer = 0.0f;
            }
        } else {
            fTimer = fModifiedDuration;
        }
    } else if (fTimer < 0.0f) {
        if (pxSeq->m_bLoop || pxSeq->m_bLoopBackAndForth) {
            if (fModifiedDuration) {
                fTimer -= fModifiedDuration * (float)((int)(fTimer / fModifiedDuration) - 1);
                fTimer = Asura_Maths::ClampToRange(fTimer, 0.0f, fModifiedDuration);
            } else {
                fTimer = 0.0f;
            }
        } else {
            fTimer = 0.0f;
        }
    }
    if (bGlobalController)
        const_cast<Asura_TextureAnimationController *>(pxController)->m_fTimer = fTimer;
    if (pxSeq->m_bLoopBackAndForth && fTimer > fDuration)
        fTimer = Asura_Maths::ClampToRange(fModifiedDuration - fTimer, 0.0f, fDuration);

    float fProportionalTime = fTimer / fDuration;
    unsigned int uFrame;
    for (uFrame = pxSeq->m_uNumberOfFrames - 1; uFrame; uFrame--) {
        if (pxSeq->m_pxFrames[uFrame].m_fTime <= fProportionalTime)
            break;
    }
    const Asura_TextureAnimationFrame *pxFrame = &pxSeq->m_pxFrames[uFrame];
    if (pxSeq->m_bRandom) {
        pxOutput->m_fUOffset = Asura_Random::GetFloat(0.0f, pxFrame->m_fU);
        pxOutput->m_fVOffset = Asura_Random::GetFloat(0.0f, pxFrame->m_fV);
    } else if (pxSeq->m_bInterpolate) {
        if (uFrame != pxSeq->m_uNumberOfFrames - 1) {
            const Asura_TextureAnimationFrame *pxNextFrame = pxFrame + 1;
            float fFrameDuration = pxNextFrame->m_fTime - pxFrame->m_fTime;
            float fLerp = Asura_Maths::ClampToRange((fProportionalTime - pxFrame->m_fTime) / fFrameDuration, 0.0f,
                                                    1.0f);
            pxOutput->m_fUOffset = pxFrame->m_fU + fLerp * (pxNextFrame->m_fU - pxFrame->m_fU);
            pxOutput->m_fVOffset = pxFrame->m_fV + fLerp * (pxNextFrame->m_fV - pxFrame->m_fV);
        } else {
            pxOutput->m_fUOffset = pxFrame->m_fU;
            pxOutput->m_fVOffset = pxFrame->m_fV;
        }
    } else {
        pxOutput->m_fUOffset = pxFrame->m_fU;
        pxOutput->m_fVOffset = pxFrame->m_fV;
    }
    pxOutput->m_uAddedMaterialFlags = pxFrame->m_uAddedMaterialFlags;
    pxOutput->m_uRemovedMaterialFlags = pxFrame->m_uRemovedMaterialFlags;
    return true;
}

// Sets an animation's sequence and speed (sent as hundredths).
void Asura_TextureAnimation_System::HandleMessage(const Asura_Message *pxMessage)
{
    if ((int)pxMessage->GetMsgID() != ASURA_MSG_ENVTEXTUREANIMATION)
        return;
    const Asura_Message_EnvironmentTextureAnimation *pxData =
        (const Asura_Message_EnvironmentTextureAnimation *)pxMessage->GetData();
    if (!pxData)
        return;
    s_xHandler.Update(pxData);
}

Asura_TextureAnimationSequence::Asura_TextureAnimationSequence()
{
    m_uNumberOfFrames = 0;
    m_pxFrames = 0;
    m_fDuration = 0.0f;
    m_uFlags = 0;
    m_bLoop = true;
}

Asura_TextureAnimationSequence::~Asura_TextureAnimationSequence()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEXTURE_ANIMATION);
    if (m_pxFrames) {
        delete[] m_pxFrames;
        m_pxFrames = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

Asura_TextureAnimationController::Asura_TextureAnimationController()
{
    m_fTimer = 0.0f;
    m_uFrameStamp = (unsigned int)-1;
    m_uSequence = 0;
    m_fSpeed = 1.0f;
}

void Asura_TextureAnimationController::SetSequence(unsigned int uSequence)
{
    if (uSequence != m_uSequence) {
        m_uSequence = uSequence;
        m_fTimer = 0.0f;
    }
}
