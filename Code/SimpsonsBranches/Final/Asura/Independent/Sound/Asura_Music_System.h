#ifndef ASURA_MUSIC_SYSTEM_H
#define ASURA_MUSIC_SYSTEM_H

// Engine track IDs (the project passes its own track numbers).
enum Asura_Music_TrackID {
    ASURA_MUSIC_TRACK_NONE = 0,
    ASURA_NUM_MUSIC_TRACKS = 1
};

// Music system play message: fade time, track, looping, volume.
class Asura_MsgData_MusicSystem_Play {
public:
    float m_fFadeTime;
    unsigned char m_ucMusicTrack;
    unsigned char m_ucLooping;
    unsigned char m_ucVolume;
};
typedef char AsuraMsgDataMusicSystemPlaySize[sizeof(Asura_MsgData_MusicSystem_Play) == 8 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Music system (static service).
//-----------------------------------------------------------------------------
// Plays streamed music tracks by ID or file name, crossfading between a primary and a secondary track. Pause, stop,
// current-track queries.
class Asura_Music_System {
public:
    // Playing track. State (playing, fading up / down, paused), streaming sound, looping, timers, file name hash,
    // volume. Helpers defined inline in Asura_Music.cpp.
    class ActiveTrack {
    public:
        enum State {
            ATS_NONE, ATS_PLAYING, ATS_FADING_UP, ATS_FADING_DOWN, ATS_FADING_DOWN_TO_PAUSE, ATS_PAUSED, ATS_MAX
        };

        ActiveTrack()
            : m_eState(ATS_NONE), m_eTrackID(ASURA_MUSIC_TRACK_NONE), m_iStreamingSoundHandle(-1), m_bLoop(false),
              m_fTimer(0.0f), m_fStateTime(0.0f), m_uFilenameHash(0), m_fVolume(1.0f)
        {
        }
        void Update(bool bForceVolumeUpdate);
        void CheckStreamingSoundHandle();
        void SetVolume(float fVolume);
        void Play(const char *pszFilename, float fVolume, bool bLoop, float fFadeTime);
        void Play(Asura_Music_TrackID eTrackID, float fVolume, bool bLoop, float fFadeTime);
        void FadeOut(float fFadeTime);
        void StopDead();
        void Pause(bool bInstant);
        void Resume(bool bInstant);

        State m_eState;                         // 0x0
        Asura_Music_TrackID m_eTrackID;         // 0x4
        int m_iStreamingSoundHandle;            // 0x8
        bool m_bLoop;                           // 0xC
        float m_fTimer;                         // 0x10
        float m_fStateTime;                     // 0x14
        unsigned int m_uFilenameHash;           // 0x18
        float m_fVolume;                        // 0x1C
    };

    static void Initialise();
    static void Shutdown();
    static void Update();
    static void Pause(bool bInstant);
    static void Unpause(bool bInstant);
    static void Play(Asura_Music_TrackID eTrack, float fVolume, bool bLoop, float fCrossfadeTime);
    static void Play(const char *pszFilename, float fVolume, bool bLoop, float fCrossfadeTime);
    static void Stop(float fFadeoutTime);
    static bool StopSecondary();
    static Asura_Music_TrackID GetCurrentTrack();
    static void GetCurrentTrackData(Asura_Music_TrackID &eTrack, bool &bLoop);
    static unsigned int GetCurrentTrackHash();
    static float GetCurrentTrackPosition();
    static float GetCurrentTrackLength();
    static bool IsCurrentTrackFading();
    static bool IsCurrentTrackLooping();
    static int GetNumberOfSoundHandlesUsed();

private:
    // Track file names and their path; the track filename is built from them.
    static const char *const s_aszFilenames[ASURA_NUM_MUSIC_TRACKS];
    static const char *const s_szPath;
    static ActiveTrack *s_axActiveTracks;
    static unsigned int s_uPrimaryTrack;
    static float s_fCurrentTrackVolumeBias;
    static float s_fMixerVolume;
};
typedef char AsuraMusicSystemActiveTrackSize[sizeof(Asura_Music_System::ActiveTrack) == 32 ? 1 : -1];

#endif
