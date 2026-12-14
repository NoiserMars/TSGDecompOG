// Sound-event playback. An instance plays an event through controllers: one per playable when the event plays them
// together (or varies them), else one controller for its next playable.
// Controller: plays a sample through a sound-system handle, or an event through sub-controllers; waits out the delay,
// steps through an all-sequential event, restarts a looping one, and for a variable event moves volume and pitch
// towards random targets. Fixed pool of 128 controllers.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_mempool.h"
#include "Asura_Maths_Trig.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Sound_Event.h"
#include "Asura_Sound_Event_Playback.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_Sound_System.h"
#include "Asura_Phonon.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static bool AllocateController(Asura_Sound_Event_Controller *&pxController);
static void DeallocateController(Asura_Sound_Event_Controller *&pxController);

// The explicit instance group, else the event's own hash.
inline unsigned int Asura_Sound_Event::GetInstanceGroupID() const
{
    return m_uInstanceGroupID ? m_uInstanceGroupID : m_uHashID;
}

// Clears the instance and releases its controllers.
inline void Asura_Sound_Event_Instance::Reset()
{
    m_pxPhonon = 0;
    m_bPlaying = false;
    m_bUsePosition = false;
    m_fVolumeScale = 1.0f;
    m_fPitchScale = 1.0f;
    m_uInstanceGroupID = 0;
    for (unsigned int u = 0; u < 4; u++) {
        if (!m_apxFirstController[u])
            break;
        DeallocateController(m_apxFirstController[u]);
    }
}

Asura_Sound_Event_Instance::Asura_Sound_Event_Instance()
{
    for (unsigned int u = 0; u < 4; u++) {
        m_apxFirstController[u] = 0;
        m_apxPlayController[u] = 0;
    }
    m_uNumPlayControllers = 0;
    Reset();
}

Asura_Sound_Event_Instance::~Asura_Sound_Event_Instance()
{
    Reset();
}

// The instance is playing while any of its controllers is.
void Asura_Sound_Event_Instance::Update(bool bMixerChanged)
{
    m_bPlaying = false;
    for (unsigned int u = 0; u < 4; u++) {
        if (!m_apxFirstController[u])
            break;
        bool bControllerPlaying = m_apxFirstController[u]->Update(bMixerChanged);
        m_bPlaying = m_bPlaying || bControllerPlaying;
    }
}

void Asura_Sound_Event_Instance::Play(const Asura_Sound_Event *pxEvent, const Asura_Vector_3 *pxPos, float fVolumeScale)
{
    m_uInstanceGroupID = pxEvent->GetInstanceGroupID();
    if (m_uInstanceGroupID)
        Asura_Sound_Event_System::AddToActiveInstanceCount(m_uInstanceGroupID);

    if (pxPos) {
        m_xPosition = *pxPos;
        m_bUsePosition = true;
    } else {
        m_bUsePosition = false;
    }
    m_fVolumeScale = fVolumeScale;
    m_bPlaying = true;

    if (pxEvent->m_ePlaybackType != ASURA_PT_SIMULTANEOUS && pxEvent->m_ePlaybackType != ASURA_PT_VARIABLE) {
        if (AllocateController(m_apxFirstController[0]))
            m_apxFirstController[0]->Play(pxEvent->GetPlayableSound(), true, pxEvent, this);
    } else {
        for (unsigned int u = 0; u < pxEvent->m_xPlayableList.m_uArraySize; u++) {
            if (u >= 4)
                break;
            if (AllocateController(m_apxFirstController[u])) {
                m_apxFirstController[u]->SetCurrentItem(u);
                m_apxFirstController[u]->Play(pxEvent->GetPlayableSound(u), true, pxEvent, this);
            }
        }
    }
}

void Asura_Sound_Event_Instance::Play(const Asura_Phonon *pxPhonon)
{
    m_pxPhonon = pxPhonon;
    Play(pxPhonon->m_pxEvent, &pxPhonon->m_xPosition, 1.0f);
}

void Asura_Sound_Event_Instance::Stop()
{
    if (m_uInstanceGroupID)
        Asura_Sound_Event_System::RemoveFromActiveInstanceCount(m_uInstanceGroupID);
    Reset();
}

void Asura_Sound_Event_Instance::SetPosition(const Asura_Vector_3 &xPos)
{
    m_xPosition = xPos;
    for (unsigned int u = 0; u < m_uNumPlayControllers; u++)
        m_apxPlayController[u]->PositionUpdated(xPos);
}

void Asura_Sound_Event_Instance::SetVolumeScale(float fVolScale)
{
    m_fVolumeScale = fVolScale;
    for (unsigned int u = 0; u < m_uNumPlayControllers; u++)
        m_apxPlayController[u]->VolumeScaleUpdated(m_fVolumeScale);
}

// The instance loops when any of its controllers does.
bool Asura_Sound_Event_Instance::IsLooping() const
{
    bool bLooping = false;
    for (unsigned int u = 0; u < 4; u++) {
        if (!m_apxFirstController[u])
            break;
        bLooping = bLooping || m_apxFirstController[u]->IsLooping();
    }
    return bLooping;
}

// An endless event loops.
inline bool Asura_Sound_Event_Controller::IsLooping() const
{
    return m_pxEvent->m_bEndlessPlayback;
}

inline void Asura_Sound_Event_Controller::VolumeScaleUpdated(float fVolumeScale)
{
    if (m_iSoundSystemHandle != -1) {
        float fMixerVolumeScale = Asura_Sound_Mixer_System::GetMixerVolume(m_xPlayParams.m_pxMixingChannel);
        Asura_Sound_System::SetSoundVolume(m_iSoundSystemHandle, fMixerVolumeScale * (m_fSoundPlayVolume * fVolumeScale));
    }
}

inline void Asura_Sound_Event_Controller::PositionUpdated(const Asura_Vector_3 &xPos)
{
    if (m_iSoundSystemHandle != -1 && m_bSoundUsesPosition)
        Asura_Sound_System::SetSoundPosition(m_iSoundSystemHandle, xPos, m_pxEvent->m_bEnvironmentalEffects);
}

void Asura_Sound_Event_Controller::Initialise()
{
    m_pxEvent = 0;
    m_pxOwner = 0;
    m_bSoundIsLooping = false;
    m_bSoundUsesPosition = false;
    m_bActive = false;
    m_fRemainingDelayTime = 0.0f;
    m_fSoundPlayVolume = 0.0f;
    m_fSoundPlayPitch = 0.0f;
    m_uCurrentItem = 0;
    m_xPlayParams.Initialise();
    m_pxVariablePlayParams = 0;
    m_iSoundSystemHandle = -1;
    for (unsigned int u = 0; u < 4; u++)
        m_apxNextController[u] = 0;
}

// Unused by the game (pool controllers get initialised there). Gives the parameters the default pan.
Asura_Sound_Event_Controller::Asura_Sound_Event_Controller()
{
    Initialise();
    m_xPlayParams.m_xSurroundPan = Asura_SurroundPan(0.5f, 1.0f);
}

inline void Asura_Sound_Event_Controller::Shutdown()
{
    StopPlaying();
    free(m_pxVariablePlayParams);
    m_pxVariablePlayParams = 0;
}

static Asura_Mempool g_xSoundEventControllerMempool(sizeof(Asura_Sound_Event_Controller), 128);

// Takes a controller from the pool and initialises it; false when the pool is empty.
static bool AllocateController(Asura_Sound_Event_Controller *&pxController)
{
    pxController = (Asura_Sound_Event_Controller *)g_xSoundEventControllerMempool.Allocate();
    if (pxController) {
        pxController->Initialise();
        return true;
    }
    return false;
}

// Shuts a controller down and returns it to the pool.
static void DeallocateController(Asura_Sound_Event_Controller *&pxController)
{
    if (pxController) {
        pxController->Shutdown();
        g_xSoundEventControllerMempool.Deallocate(pxController);
        pxController = 0;
    }
}

void Asura_Sound_Event_Controller::Play(const Asura_Sound_Playable *pxPlayable, bool bGeneratePlayParams,
                                        const Asura_Sound_Event *pxEvent, Asura_Sound_Event_Instance *pxOwner)
{
    if (!pxPlayable)
        return;
    m_pxEvent = pxEvent;
    m_pxOwner = pxOwner;
    if (bGeneratePlayParams) {
        m_xInitialPlayParams = m_xPlayParams;
        pxEvent->FillInPlayParams(m_xPlayParams);
    }

    bool bIsEvent = !pxPlayable->IsSample();
    if (bIsEvent) {
        pxEvent = (const Asura_Sound_Event *)pxPlayable;
        if (pxEvent->m_ePlaybackType != ASURA_PT_SIMULTANEOUS && pxEvent->m_ePlaybackType != ASURA_PT_VARIABLE) {
            if (AllocateController(m_apxNextController[0])) {
                m_apxNextController[0]->m_xPlayParams = m_xPlayParams;
                m_apxNextController[0]->Play(pxEvent->GetPlayableSound(), true, pxEvent, pxOwner);
            }
        } else {
            for (unsigned int u = 0; u < pxEvent->m_xPlayableList.m_uArraySize; u++) {
                if (u >= 4)
                    break;
                if (AllocateController(m_apxNextController[u])) {
                    m_apxNextController[u]->SetCurrentItem(u);
                    m_apxNextController[u]->Play(pxEvent->GetPlayableSound(u), true, pxEvent, pxOwner);
                }
            }
        }
        m_bActive = true;
    } else {
        const Asura_Sound_Sample *pxSample = (const Asura_Sound_Sample *)pxPlayable;
        Asura_Sound_PlayParams xParams = m_xPlayParams;
        pxPlayable->FillInPlayParams(xParams);
        if (m_pxEvent->m_ePlaybackType == ASURA_PT_VARIABLE) {
            if (!m_pxVariablePlayParams)
                m_pxVariablePlayParams = (Asura_Sound_VariablePlayParams *)malloc(sizeof(Asura_Sound_VariablePlayParams));
            m_pxVariablePlayParams->m_fPitch = xParams.m_fPitch;
            m_pxVariablePlayParams->m_fVolume = xParams.m_fVolume;
            m_pxVariablePlayParams->m_fTargetPitch = xParams.m_fPitch;
            m_pxVariablePlayParams->m_fTargetVolume = xParams.m_fVolume;
            m_pxVariablePlayParams->m_fSampleVolume = pxSample->m_fVolume;
            m_pxVariablePlayParams->m_fSamplePitch = pxSample->m_fPitch;
            m_pxVariablePlayParams->m_fVolumeTimer = 0.0f;
            m_pxVariablePlayParams->m_fPitchTimer = 0.0f;
            m_pxVariablePlayParams->m_fVolumeRateOfChange = 0.0f;
            m_pxVariablePlayParams->m_fPitchRateOfChange = 0.0f;
        }
        CreateSound(pxSample, pxSample->m_bLooping, xParams);
        m_bActive = m_iSoundSystemHandle != -1;
        if (m_bActive)
            pxOwner->AddPlayController(this);
    }
}

// Sub-controllers first, then this one. Delay counts down to the sound starting; finished sound -> an all-sequential
// event moves to its next playable, a looping event restarts with its first play parameters.
// Returns whether the controller is still active.
bool Asura_Sound_Event_Controller::Update(bool bMixerChanged)
{
    for (unsigned int u = 0; u < 4; u++) {
        if (!m_apxNextController[u])
            break;
        m_apxNextController[u]->Update(bMixerChanged);
    }

    if (m_bActive) {
        if (m_fRemainingDelayTime > 0.0f) {
            m_fRemainingDelayTime -= Asura_Timers::GetFrameTime();
            if (m_fRemainingDelayTime <= 0.0f) {
                m_fRemainingDelayTime = 0.0f;
                if (m_iSoundSystemHandle != -1)
                    Asura_Sound_System::PlaySound(m_iSoundSystemHandle, m_bSoundIsLooping);
            }
        } else if (IsPlaying()) {
            UpdateWhilePlaying(bMixerChanged);
        } else {
            StopPlaying();
            bool bFinished;
            if (m_pxEvent->m_ePlaybackType == ASURA_PT_ALLSEQUENTIAL) {
                unsigned int uNextSample = m_uCurrentItem + 1;
                if (uNextSample < m_pxEvent->m_xPlayableList.m_uArraySize) {
                    m_uCurrentItem = uNextSample;
                    const Asura_Sound_Playable *pxPlayable = m_pxEvent->GetPlayableSound(uNextSample);
                    Play(pxPlayable, false, m_pxEvent, m_pxOwner);
                    bFinished = false;
                } else {
                    bFinished = true;
                }
            } else {
                bFinished = true;
            }
            if (bFinished) {
                if (m_pxEvent->m_bEventLooping) {
                    m_xPlayParams = m_xInitialPlayParams;
                    if (m_pxEvent->m_ePlaybackType != ASURA_PT_SIMULTANEOUS &&
                        m_pxEvent->m_ePlaybackType != ASURA_PT_VARIABLE) {
                        m_uCurrentItem = 0;
                        const Asura_Sound_Playable *pxPlayable = m_pxEvent->GetPlayableSound();
                        Play(pxPlayable, true, m_pxEvent, m_pxOwner);
                    } else {
                        const Asura_Sound_Playable *pxPlayable = m_pxEvent->GetPlayableSound(m_uCurrentItem);
                        Play(pxPlayable, true, m_pxEvent, m_pxOwner);
                    }
                } else {
                    m_bActive = false;
                }
            }
        }
    }
    return m_bActive;
}

// Any sub-controller active; with none, the sound playing (a looping one always is).
#pragma auto_inline off
bool Asura_Sound_Event_Controller::IsPlaying() const
{
    if (m_apxNextController[0]) {
        for (unsigned int u = 0; u < 4; u++) {
            if (!m_apxNextController[u])
                break;
            if (m_apxNextController[u]->m_bActive)
                return true;
        }
        return false;
    }
    if (m_iSoundSystemHandle != -1) {
        if (m_bSoundIsLooping)
            return true;
        return Asura_Sound_System::SoundIsPlaying(m_iSoundSystemHandle);
    }
    return false;
}
#pragma auto_inline reset

// Releases the sub-controllers and destroys the sound.
void Asura_Sound_Event_Controller::StopPlaying()
{
    for (unsigned int u = 0; u < 4; u++) {
        if (!m_apxNextController[u])
            break;
        DeallocateController(m_apxNextController[u]);
    }
    if (m_iSoundSystemHandle != -1) {
        Asura_Sound_System::DestroySound(m_iSoundSystemHandle);
        m_pxOwner->RemovePlayController(this);
    }
    m_bActive = false;
}

// Variable event: new random target volume / pitch each time its timers run out, approached at a rate set by a
// random change time. Other events only follow mixer changes.
void Asura_Sound_Event_Controller::UpdateWhilePlaying(bool bMixerChanged)
{
    if (m_iSoundSystemHandle == -1)
        return;
    if (m_pxEvent->m_ePlaybackType == ASURA_PT_VARIABLE) {
        if (!m_pxVariablePlayParams) {
            StopPlaying();
            return;
        }
        float fFrameTime = Asura_Timers::s_fFrameTime;
        bool bVolumeChanged = bMixerChanged || m_pxVariablePlayParams->m_fTargetVolume != m_pxVariablePlayParams->m_fVolume;
        bool bPitchChanged = m_pxVariablePlayParams->m_fTargetPitch != m_pxVariablePlayParams->m_fPitch;
        const Asura_Sound_VariableParams *pxVariableParams = m_pxEvent->GetVariableParams();

        m_pxVariablePlayParams->m_fVolumeTimer -= fFrameTime;
        if (m_pxVariablePlayParams->m_fVolumeTimer < 0.0f) {
            m_pxVariablePlayParams->m_fVolume = m_pxVariablePlayParams->m_fTargetVolume;
            m_pxVariablePlayParams->m_fTargetVolume = m_pxVariablePlayParams->m_fSampleVolume *
                (m_xInitialPlayParams.m_fVolume * Asura_Random::GetFloat(m_pxEvent->m_fMinVol, m_pxEvent->m_fMaxVol));
            m_pxVariablePlayParams->m_fVolumeTimer =
                Asura_Random::GetFloat(pxVariableParams->m_fMinInterval, pxVariableParams->m_fMaxInterval);
            float fTime = m_pxVariablePlayParams->m_fVolumeTimer *
                Asura_Random::GetFloat(pxVariableParams->m_fMinVolumeChangeTime, pxVariableParams->m_fMaxVolumeChangeTime);
            if (fTime > 0.0f) {
                m_pxVariablePlayParams->m_fVolumeRateOfChange =
                    (m_pxVariablePlayParams->m_fTargetVolume - m_pxVariablePlayParams->m_fVolume) / fTime;
            } else {
                m_pxVariablePlayParams->m_fVolume = m_pxVariablePlayParams->m_fTargetVolume;
                bVolumeChanged = true;
            }
        } else if (m_pxVariablePlayParams->m_fTargetVolume != m_pxVariablePlayParams->m_fVolume) {
            m_pxVariablePlayParams->m_fVolume += m_pxVariablePlayParams->m_fVolumeRateOfChange * fFrameTime;
            if ((m_pxVariablePlayParams->m_fVolume > m_pxVariablePlayParams->m_fTargetVolume &&
                 m_pxVariablePlayParams->m_fVolumeRateOfChange > 0.0f) ||
                (m_pxVariablePlayParams->m_fVolume < m_pxVariablePlayParams->m_fTargetVolume &&
                 m_pxVariablePlayParams->m_fVolumeRateOfChange < 0.0f))
                m_pxVariablePlayParams->m_fVolume = m_pxVariablePlayParams->m_fTargetVolume;
        }
        m_fSoundPlayVolume = m_pxVariablePlayParams->m_fVolume;

        m_pxVariablePlayParams->m_fPitchTimer -= fFrameTime;
        if (m_pxVariablePlayParams->m_fPitchTimer < 0.0f) {
            m_pxVariablePlayParams->m_fPitch = m_pxVariablePlayParams->m_fTargetPitch;
            m_pxVariablePlayParams->m_fTargetPitch = m_pxVariablePlayParams->m_fSamplePitch *
                (m_xInitialPlayParams.m_fPitch * Asura_Random::GetFloat(m_pxEvent->m_fMinPitch, m_pxEvent->m_fMaxPitch));
            m_pxVariablePlayParams->m_fPitchTimer =
                Asura_Random::GetFloat(pxVariableParams->m_fMinInterval, pxVariableParams->m_fMaxInterval);
            float fTime = m_pxVariablePlayParams->m_fPitchTimer *
                Asura_Random::GetFloat(pxVariableParams->m_fMinPitchChangeTime, pxVariableParams->m_fMaxPitchChangeTime);
            if (fTime > 0.0f) {
                m_pxVariablePlayParams->m_fPitchRateOfChange =
                    (m_pxVariablePlayParams->m_fTargetPitch - m_pxVariablePlayParams->m_fPitch) / fTime;
            } else {
                m_pxVariablePlayParams->m_fPitch = m_pxVariablePlayParams->m_fTargetPitch;
                bPitchChanged = true;
            }
        } else if (m_pxVariablePlayParams->m_fTargetPitch != m_pxVariablePlayParams->m_fPitch) {
            m_pxVariablePlayParams->m_fPitch += m_pxVariablePlayParams->m_fPitchRateOfChange * fFrameTime;
            if ((m_pxVariablePlayParams->m_fPitch > m_pxVariablePlayParams->m_fTargetPitch &&
                 m_pxVariablePlayParams->m_fPitchRateOfChange > 0.0f) ||
                (m_pxVariablePlayParams->m_fPitch < m_pxVariablePlayParams->m_fTargetPitch &&
                 m_pxVariablePlayParams->m_fPitchRateOfChange < 0.0f))
                m_pxVariablePlayParams->m_fPitch = m_pxVariablePlayParams->m_fTargetPitch;
        }
        m_fSoundPlayPitch = m_pxVariablePlayParams->m_fPitch;

        if (bVolumeChanged) {
            float fMixerVolumeScale = Asura_Sound_Mixer_System::GetMixerVolume(m_xPlayParams.m_pxMixingChannel);
            float fVolume = m_pxVariablePlayParams->m_fVolume * m_pxOwner->GetVolumeScale();
            Asura_Sound_System::SetSoundVolume(m_iSoundSystemHandle, fMixerVolumeScale * fVolume);
        }
        if (bPitchChanged) {
            float fPitch = m_pxVariablePlayParams->m_fPitch * m_pxOwner->GetPitchScale();
            Asura_Sound_System::SetSoundPitch(m_iSoundSystemHandle, fPitch);
        }
    } else if (bMixerChanged) {
        float fMixerVolumeScale = Asura_Sound_Mixer_System::GetMixerVolume(m_xPlayParams.m_pxMixingChannel);
        float fVolume = m_fSoundPlayVolume * m_pxOwner->GetVolumeScale();
        Asura_Sound_System::SetSoundVolume(m_iSoundSystemHandle, fMixerVolumeScale * fVolume);
    }
}

// Creates the sample's sound, set up from the play parameters, the event's 3D type and the instance's phonon or
// position. No delay -> starts at once.
void Asura_Sound_Event_Controller::CreateSound(const Asura_Sound_Sample *pxSample, bool bLooping,
                                               const Asura_Sound_PlayParams &xParams)
{
    m_iSoundSystemHandle = Asura_Sound_System::CreateSound(pxSample->m_eSoundID);
    if (m_iSoundSystemHandle == -1)
        return;
    m_bSoundIsLooping = bLooping;
    m_fRemainingDelayTime = xParams.m_fDelay;
    m_fSoundPlayVolume = xParams.m_fVolume;

    float fMixerVolumeScale = Asura_Sound_Mixer_System::GetMixerVolume(xParams.m_pxMixingChannel);
    float fVolume = xParams.m_fVolume * m_pxOwner->GetVolumeScale();
    Asura_Sound_System::SetSoundVolume(m_iSoundSystemHandle, fMixerVolumeScale * fVolume);

    m_fSoundPlayPitch = xParams.m_fPitch;
    float fPitch = m_fSoundPlayPitch * m_pxOwner->GetPitchScale();
    Asura_Sound_System::SetSoundPitch(m_iSoundSystemHandle, fPitch);

    if (xParams.m_bForcedPan)
        Asura_Sound_System::SetSoundForcedPanAndFade(m_iSoundSystemHandle, xParams.m_xSurroundPan.m_fPan,
                                                     xParams.m_xSurroundPan.m_fFade);

    bool bIgnoreGameSpeedPitch = Asura_Sound_Mixer_System::IsIgnoreGameSpeedPitch(m_xPlayParams.m_pxMixingChannel);
    if (bIgnoreGameSpeedPitch == true)
        Asura_Sound_System::SetSoundPitchUsesTimeScale(m_iSoundSystemHandle, !bIgnoreGameSpeedPitch, 1.0f);

    ASURA_3DSOUND_TYPE e3dSoundType = m_pxEvent->Get3dSoundType();
    const Asura_Phonon *pxPhonon = m_pxOwner->GetPhonon();
    if (e3dSoundType == ASURA_SOUND_RANDOMPOS) {
        if (!xParams.m_bForcedPan) {
            float fRandomAngle = Asura_Random::GetFloat(0.0f, 6.2831855f);
            float fPan = Asura_Maths::Sine(fRandomAngle);
            float fFade = Asura_Maths::Cosine(fRandomAngle);
            Asura_Sound_System::SetSoundForcedPanAndFade(m_iSoundSystemHandle, 0.5f * (1.0f + fPan), 0.5f * (1.0f + fFade));
        }
    } else if (e3dSoundType != ASURA_SOUND_DIRECT) {
        if (pxPhonon) {
            Asura_Sound_System::SetSoundPosition(m_iSoundSystemHandle, pxPhonon->GetPosition(),
                                                 Asura_Sound_System::s_b3dSoundEQDefault);
            bool bUseCuboidFalloff = pxPhonon->GetUseCuboidFalloff();
            if (bUseCuboidFalloff)
                Asura_Sound_System::SetSoundCuboidParameters(m_iSoundSystemHandle, pxPhonon->GetInnerCuboidRadius(),
                                                             pxPhonon->GetOuterCuboidRadius());
            else
                Asura_Sound_System::SetSoundRadius(m_iSoundSystemHandle, pxPhonon->GetInnerRadius(),
                                                   pxPhonon->GetOuterRadius());
            Asura_Sound_System::SetSoundUseCuboidFalloff(m_iSoundSystemHandle, bUseCuboidFalloff);
            bool bUseOrient = pxPhonon->GetUseOrient();
            Asura_Sound_System::SetSoundUseOrient(m_iSoundSystemHandle, bUseOrient);
            if (bUseOrient)
                Asura_Sound_System::SetSoundOrient(m_iSoundSystemHandle, pxPhonon->GetOrient());
        } else if (m_pxOwner->GetUsePosition()) {
            m_bSoundUsesPosition = true;
            Asura_Sound_System::SetSoundPosition(m_iSoundSystemHandle, m_pxOwner->GetPosition(),
                                                 m_pxEvent->m_bEnvironmentalEffects);
            Asura_Sound_System::SetSoundRadius(m_iSoundSystemHandle, m_pxEvent->GetInnerRadius(),
                                               m_pxEvent->GetOuterRadius());
        }
        Asura_Sound_System::SetSoundSpatial(m_iSoundSystemHandle, e3dSoundType != ASURA_SOUND_NOPAN);
    }

    bool bUseBoundingBox = pxPhonon && pxPhonon->m_bUseBoundingBox;
    Asura_Sound_System::SetSoundUseBoundingBox(m_iSoundSystemHandle, bUseBoundingBox);
    if (bUseBoundingBox) {
        Asura_Sound_System::SetSoundInvertBoundingBox(m_iSoundSystemHandle, pxPhonon->m_bInvertBoundingBox);
        Asura_Sound_System::SetSoundBoundingBox(m_iSoundSystemHandle, pxPhonon->m_xBoundingBox);
    }

    if (m_fRemainingDelayTime == 0.0f)
        Asura_Sound_System::PlaySound(m_iSoundSystemHandle, m_bSoundIsLooping);
}
