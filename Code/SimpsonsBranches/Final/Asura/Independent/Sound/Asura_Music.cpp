// Music. Two tracks cross-fade: the primary plays or fades up, the other fades down and is stopped.
// Mixer channel hash 0x0636ee25 is "Music".
// NOTE: Asura_PrintfToBfr is declared here so the file doesn't pull in Asura_String, which it never uses.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Music_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Sound_Mixer_System.h"
#include "Asura_StreamingBackgroundSound_System.h"
#include "Asura_Handle.h"
#include "Asura_Hash.h"
#include "Asura_Timers.h"

unsigned int Asura_PrintfToBfr(char *pcBuffer, const char *pcFormat, unsigned int uSize, bool bTerminate, ...);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Music_System::ActiveTrack *Asura_Music_System::s_axActiveTracks;
unsigned int Asura_Music_System::s_uPrimaryTrack;
float Asura_Music_System::s_fCurrentTrackVolumeBias = 1.0f;
float Asura_Music_System::s_fMixerVolume = 1.0f;

inline void Asura_Music_System::ActiveTrack::StopDead()
{
    if (m_iStreamingSoundHandle != -1) {
        Asura_Sound_System::StopStreamingSound(m_iStreamingSoundHandle);
        Asura_Sound_System::ReleaseStreamingSound(m_iStreamingSoundHandle);
        m_iStreamingSoundHandle = -1;
    }
    m_eState = ATS_NONE;
    m_eTrackID = ASURA_MUSIC_TRACK_NONE;
    m_bLoop = false;
    m_uFilenameHash = 0;
}

inline void Asura_Music_System::ActiveTrack::SetVolume(float fVolume)
{
    if (m_iStreamingSoundHandle != -1)
        Asura_Sound_System::StreamingSoundSetVolume(m_iStreamingSoundHandle,
                                                    s_fMixerVolume * (fVolume * s_fCurrentTrackVolumeBias));
}

inline void Asura_Music_System::ActiveTrack::CheckStreamingSoundHandle()
{
    if (m_iStreamingSoundHandle != -1 && Asura_Sound_System::StreamingSoundIsFinished(m_iStreamingSoundHandle))
        StopDead();
}

inline void Asura_Music_System::ActiveTrack::Play(const char *pszFilename, float fVolume, bool bLoop, float fFadeTime)
{
    m_iStreamingSoundHandle = Asura_Sound_System::CreateStreamingSound(pszFilename, Asura_Sound_System::SoundGroup_Music);
    if (m_iStreamingSoundHandle != -1)
        Asura_Sound_System::PlayStreamingSound(m_iStreamingSoundHandle, bLoop, false);
    m_eState = ATS_FADING_UP;
    m_eTrackID = ASURA_MUSIC_TRACK_NONE;
    m_bLoop = bLoop;
    m_fTimer = fFadeTime;
    m_fStateTime = fFadeTime;
    m_uFilenameHash = Asura_GetHashID(pszFilename);
    m_fVolume = fVolume;
}

inline void Asura_Music_System::ActiveTrack::FadeOut(float fFadeTime)
{
    m_eState = ATS_FADING_DOWN;
    m_fTimer = fFadeTime;
    m_fStateTime = fFadeTime;
}

inline void Asura_Music_System::ActiveTrack::Play(Asura_Music_TrackID eTrackID, float fVolume, bool bLoop, float fFadeTime)
{
    char szFilename[256];
    Asura_PrintfToBfr(szFilename, "%s%s", 256, true, s_szPath, s_aszFilenames[eTrackID]);
    m_iStreamingSoundHandle = Asura_Sound_System::CreateStreamingSound(szFilename, Asura_Sound_System::SoundGroup_Music);
    if (m_iStreamingSoundHandle != -1)
        Asura_Sound_System::PlayStreamingSound(m_iStreamingSoundHandle, bLoop, false);
    m_eState = ATS_FADING_UP;
    m_eTrackID = eTrackID;
    m_bLoop = bLoop;
    m_fTimer = fFadeTime;
    m_fStateTime = fFadeTime;
    m_uFilenameHash = Asura_GetHashID(szFilename);
    m_fVolume = fVolume;
}

void Asura_Music_System::Initialise()
{
    s_axActiveTracks = new ActiveTrack[2];
}

void Asura_Music_System::Shutdown()
{
    Stop(1.0f);
    delete[] s_axActiveTracks;
    s_axActiveTracks = 0;
}

void Asura_Music_System::Update()
{
    bool bForceVolumeUpdate = false;
    float fOldVolume = s_fMixerVolume;
    s_fMixerVolume =
        Asura_Sound_Mixer_System::GetMixerVolume(Asura_Sound_Mixer_System::FindChannelInternal(0x0636ee25));    // "Music"
    if (s_fMixerVolume != fOldVolume)
        bForceVolumeUpdate = true;
    for (unsigned int u = 0; u < 2; u++)
        s_axActiveTracks[u].Update(bForceVolumeUpdate);
}

void Asura_Music_System::Pause(bool bInstant)
{
    for (unsigned int u = 0; u < 2; u++)
        s_axActiveTracks[u].Pause(bInstant);
}

void Asura_Music_System::Unpause(bool bInstant)
{
    for (unsigned int u = 0; u < 2; u++)
        s_axActiveTracks[u].Resume(bInstant);
}

void Asura_Music_System::Play(Asura_Music_TrackID eTrack, float fVolume, bool bLoop, float fCrossfadeTime)
{
    Asura_StreamingBackgroundSound_System::NotifyMusicStarting(fCrossfadeTime > 0.0f);
    if (Asura_Sound_System::Platform_GetMaxStreamingSounds() - Asura_Sound_System::s_pxStreamingSoundList->Position > 0)
        Stop(fCrossfadeTime);
    else
        Stop(0.0f);
    if (eTrack)
        s_axActiveTracks[s_uPrimaryTrack].Play(eTrack, fVolume * s_fCurrentTrackVolumeBias, bLoop, fCrossfadeTime);
}

void Asura_Music_System::Play(const char *pszFilename, float fVolume, bool bLoop, float fCrossfadeTime)
{
    Asura_StreamingBackgroundSound_System::NotifyMusicStarting(fCrossfadeTime > 0.0f);
    if (Asura_Sound_System::Platform_GetMaxStreamingSounds() - Asura_Sound_System::s_pxStreamingSoundList->Position > 0)
        Stop(fCrossfadeTime);
    else
        Stop(0.0f);
    if (pszFilename)
        s_axActiveTracks[s_uPrimaryTrack].Play(pszFilename, fVolume * s_fCurrentTrackVolumeBias, bLoop, fCrossfadeTime);
}

void Asura_Music_System::Stop(float fFadeoutTime)
{
    if (fFadeoutTime == 0.0f)
        s_axActiveTracks[s_uPrimaryTrack].StopDead();
    else
        s_axActiveTracks[s_uPrimaryTrack].FadeOut(fFadeoutTime);
    s_axActiveTracks[1 - s_uPrimaryTrack].StopDead();
    s_uPrimaryTrack = 1 - s_uPrimaryTrack;
}

bool Asura_Music_System::StopSecondary()
{
    if (s_axActiveTracks[1 - s_uPrimaryTrack].m_iStreamingSoundHandle != -1) {
        s_axActiveTracks[1 - s_uPrimaryTrack].StopDead();
        return true;
    }
    return false;
}

Asura_Music_TrackID Asura_Music_System::GetCurrentTrack()
{
    return s_axActiveTracks[s_uPrimaryTrack].m_eTrackID;
}

void Asura_Music_System::GetCurrentTrackData(Asura_Music_TrackID &eTrack, bool &bLoop)
{
    eTrack = s_axActiveTracks[s_uPrimaryTrack].m_eTrackID;
    bLoop = s_axActiveTracks[s_uPrimaryTrack].m_bLoop;
}

unsigned int Asura_Music_System::GetCurrentTrackHash()
{
    ActiveTrack &xTrack = s_axActiveTracks[s_uPrimaryTrack];
    if (xTrack.m_iStreamingSoundHandle != -1)
        return xTrack.m_uFilenameHash;
    return 0;
}

float Asura_Music_System::GetCurrentTrackPosition()
{
    ActiveTrack &xTrack = s_axActiveTracks[s_uPrimaryTrack];
    if (xTrack.m_iStreamingSoundHandle != -1)
        return Asura_Sound_System::GetStreamingSoundPosition(xTrack.m_iStreamingSoundHandle);
    return 0.0f;
}

float Asura_Music_System::GetCurrentTrackLength()
{
    ActiveTrack &xTrack = s_axActiveTracks[s_uPrimaryTrack];
    if (xTrack.m_iStreamingSoundHandle != -1)
        return Asura_Sound_System::GetStreamingSoundLength(xTrack.m_iStreamingSoundHandle);
    return 0.0f;
}

bool Asura_Music_System::IsCurrentTrackFading()
{
    if (s_axActiveTracks[s_uPrimaryTrack].m_iStreamingSoundHandle != -1)
        return s_axActiveTracks[s_uPrimaryTrack].m_eState == ActiveTrack::ATS_FADING_UP ||
               s_axActiveTracks[s_uPrimaryTrack].m_eState == ActiveTrack::ATS_FADING_DOWN ||
               s_axActiveTracks[s_uPrimaryTrack].m_eState == ActiveTrack::ATS_FADING_DOWN_TO_PAUSE;
    return false;
}

bool Asura_Music_System::IsCurrentTrackLooping()
{
    ActiveTrack &xTrack = s_axActiveTracks[s_uPrimaryTrack];
    if (xTrack.m_iStreamingSoundHandle != -1)
        return xTrack.m_bLoop;
    return false;
}

int Asura_Music_System::GetNumberOfSoundHandlesUsed()
{
    int iHandles = 0;
    for (unsigned int u = 0; u < 2; u++) {
        if (s_axActiveTracks[u].m_iStreamingSoundHandle != -1)
            iHandles++;
    }
    return iHandles;
}

void Asura_Music_System::ActiveTrack::Update(bool bForceVolumeUpdate)
{
    switch (m_eState) {
    case ATS_PLAYING:
        CheckStreamingSoundHandle();
        if (bForceVolumeUpdate)
            SetVolume(m_fVolume);
        break;
    case ATS_FADING_UP:
        CheckStreamingSoundHandle();
        m_fTimer -= Asura_Timers::GetFrameTime();
        if (m_fTimer <= 0.0f) {
            SetVolume(m_fVolume);
            m_eState = ATS_PLAYING;
        } else {
            float fVolumeScale = 1.0f - m_fTimer / m_fStateTime;
            fVolumeScale = 1.0f - (1.0f - fVolumeScale) * (1.0f - fVolumeScale);
            SetVolume(fVolumeScale * m_fVolume);
        }
        break;
    case ATS_FADING_DOWN:
        CheckStreamingSoundHandle();
        m_fTimer -= Asura_Timers::GetFrameTime();
        if (m_fTimer <= 0.0f) {
            StopDead();
        } else {
            float fVolumeScale = 1.0f - m_fTimer / m_fStateTime;
            fVolumeScale = 1.0f - fVolumeScale * fVolumeScale;
            SetVolume(fVolumeScale * m_fVolume);
        }
        break;
    case ATS_FADING_DOWN_TO_PAUSE:
        CheckStreamingSoundHandle();
        m_fTimer -= Asura_Timers::GetFrameTime();
        if (m_fTimer <= 0.0f) {
            Pause(true);
        } else {
            float fVolumeScale = 1.0f - m_fTimer / m_fStateTime;
            fVolumeScale = 1.0f - fVolumeScale * fVolumeScale;
            SetVolume(fVolumeScale * m_fVolume);
        }
        break;
    }
}

void Asura_Music_System::ActiveTrack::Pause(bool bInstant)
{
    if (m_eState == ATS_PAUSED)
        return;
    if (m_eState == ATS_FADING_DOWN) {
        if (bInstant) {
            StopDead();
        } else if (m_fTimer > 0.5f) {
            m_fTimer = 0.5f * (m_fTimer / m_fStateTime);
            m_fStateTime = 0.5f;
        }
    } else if (bInstant) {
        if (m_iStreamingSoundHandle != -1)
            Asura_Sound_System::PauseStreamingSound(m_iStreamingSoundHandle);
        m_eState = ATS_PAUSED;
    } else if (m_eState != ATS_FADING_DOWN_TO_PAUSE) {
        m_eState = ATS_FADING_DOWN_TO_PAUSE;
        m_fTimer = 0.5f;
        m_fStateTime = 0.5f;
    }
}

void Asura_Music_System::ActiveTrack::Resume(bool bInstant)
{
    if (m_eState == ATS_PLAYING)
        return;
    if (bInstant) {
        SetVolume(m_fVolume);
        if (m_iStreamingSoundHandle != -1)
            Asura_Sound_System::ResumeStreamingSound(m_iStreamingSoundHandle);
        m_eState = ATS_PLAYING;
    } else if (m_eState != ATS_FADING_UP && m_eState != ATS_FADING_DOWN) {
        SetVolume(0.0f);
        if (m_iStreamingSoundHandle != -1)
            Asura_Sound_System::ResumeStreamingSound(m_iStreamingSoundHandle);
        m_eState = ATS_FADING_UP;
        m_fTimer = 0.5f;
        m_fStateTime = 0.5f;
    }
}
