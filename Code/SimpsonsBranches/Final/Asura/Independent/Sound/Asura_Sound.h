#ifndef ASURA_SOUND_H
#define ASURA_SOUND_H

// Sound system: IDs, handles, streaming sounds, platform sound layer.
class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Quat;
class Asura_OrientedVolume;
class Asura_Bounding_Box;
class Asura_Tracking_Handle_List;
class Asura_Sound_Handler;
class Asura_ActiveSoundSample;
struct Asura_Cuboid3dSoundData;

// Engine sound IDs. Ranges for environment, hierarchy, entity and tools sounds, plus test sounds.
enum Asura_Sound_ID {
    ASURA_SID_NO_SOUND = 0,
    ASURA_SID_ENVIRONMENT_00 = 1,
    ASURA_SID_ENVIRONMENT_MAX = 200,
    ASURA_SID_HIERARCHY_MIN = 300,
    ASURA_SID_HIERARCHY_MAX = 499,
    ASURA_SID_ENTITY_MIN = 500,
    ASURA_SID_ENTITY_MAX = 699,
    TOOLS_SID_MIN = 800,
    TOOLS_SID_MAX = 999,
    SIMP_SID_TEST_00 = 1000,
    SIMP_SID_TEST_01 = 1001,
    SIMP_SID_TEST_02 = 1002,
    SIMP_SID_TEST_03 = 1003
};

// Loaded-sound slot, name hash, and the pitch / volume / radius settings a sound plays with.
class Asura_SoundProperties {
public:
    int m_iLoadedSoundIndexMapping;             // 0x00
    unsigned int m_uHashID;                     // 0x04
    float m_fPitchScale;                        // 0x08
    float m_fVolumeScale;                       // 0x0C
    float m_fDefaultInnerRadius;                // 0x10
    float m_fDefaultOuterRadius;                // 0x14
    // No mapping or name, unit scales, radii 1 and 20.
    void Initialise()
    {
        m_iLoadedSoundIndexMapping = -1;
        m_uHashID = 0;
        m_fPitchScale = 1.0f;
        m_fVolumeScale = 1.0f;
        m_fDefaultInnerRadius = 1.0f;
        m_fDefaultOuterRadius = 20.0f;
    }
};
typedef char AsuraSoundPropertiesSize[sizeof(Asura_SoundProperties) == 24 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Sound playback through handles.
//-----------------------------------------------------------------------------
// 2D / 3D sounds with volume, pos, radius, pitch; sound centre (listener); pausing; streaming sounds; per-group
// volume. Platform_ / Platform members are the Wii side, Project_ members the game's own.
class Asura_Sound_System {
public:
    static bool LoadSoundFromResourceFile(int iFileHandle, int iFileSize, unsigned int uSoundID, const char *szSoundFilename);
    static void LoadSoundIDMapping(Asura_Sound_ID eNewSoundID, Asura_Sound_ID eExistingSoundID, unsigned int uExistingSoundHash);
    static Asura_SoundProperties *GetSoundPropertiesByID(const Asura_Sound_ID eSoundID);
    enum SoundGroup {
        SoundGroup_SoundFX = 0,
        SoundGroup_Music = 1,
        NumSoundGroups = 2
    };
    enum ReverbType {
        REVERB_NONE = 0,
        REVERB_SMALL_ROOM = 1,
        REVERB_MEDIUM_ROOM = 2,
        REVERB_LARGE_ROOM = 3,
        REVERB_SMALL_HALL = 4,
        REVERB_MEDIUM_HALL = 5,
        REVERB_PIPE = 6,
        NUM_REVERB_TYPES = 7
    };

    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static bool GetUseAutomaticSoundCentre();
    static void SetUseAutomaticSoundCentre(bool bUse);
    static void SetSoundCentre(int iIndex, const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    static void PauseAllSystems(bool bReleaseStreams);
    static void PauseAll();
    static void UnpauseAllSystems();
    static float GetSoundGroupVolume(SoundGroup eSoundGroup);
    static void UnpauseAll();
    // Game-side sound hooks.
    static void LoadCoreProjectSounds();
private:
    static void Project_Update();
    static bool Project_Adjust3dVolumePanAndFade(const int iSound, float &fVolume, float &fPan, float &fFade);
    static bool Project_Adjust2dVolume(const int iSound, float &fVolume);
    static bool Project_ShouldLoadSound(Asura_Sound_ID eSound);
public:
    static Asura_Sound_ID GetSoundIDFromHash(unsigned int uSoundHash);
    static void FinishedWithSoundHandle(int &iSoundHandle);
    static bool PlaySound(int iSoundHandle, bool looping);
    static void SetSoundPitch(int iSoundHandle, float pitch);
    static int Create3dSound(Asura_Sound_ID sound_id, const Asura_Vector_3 *pPosition, float outer_radius,
                             float inner_radius);
    // Registers, by file hash, a sound the platform code loaded itself.
    static int SoundLoadedByPlatformCode(int iSoundID, unsigned int uSoundFilenameHashID);
    static int CreateSound(const Asura_Sound_ID eSoundID);
    static void DestroySound(int &iSoundHandle);
    static bool SoundIsPlaying(int iSoundHandle);
    static void SetSoundVolume(int iSoundHandle, float fVolume);
    static void SetSoundPosition(int iSoundHandle, const Asura_Vector_3 &xPosition, bool bEnableEQ);
    static void SetSoundRadius(int iSoundHandle, float fInner, float fOuter);
    static void SetSoundPitchUsesTimeScale(int iSoundHandle, bool bUses, float fPitch);
    static void SetSoundForcedPanAndFade(int iSoundHandle, float fPan, float fFade);
    static void SetSoundSpatial(int iSoundHandle, bool bSpatial);
    static void SetSoundCuboidParameters(int iSoundHandle, const Asura_Vector_3 &xInnerRadius,
                                         const Asura_Vector_3 &xOuterRadius);
    static void SetSoundUseCuboidFalloff(int iSoundHandle, bool bUse);
    static void SetSoundUseOrient(int iSoundHandle, bool bUse);
    static void SetSoundOrient(int iSoundHandle, const Asura_Quat &xOrient);
    static void SetSoundUseBoundingBox(int iSoundHandle, bool bUse);
    static void SetSoundInvertBoundingBox(int iSoundHandle, bool bInvert);
    static void SetSoundBoundingBox(int iSoundHandle, const Asura_OrientedVolume &xVolume);
    static bool s_b3dSoundEQDefault;
    // Is a sphere of this radius in range of the listener?
    static bool IsSphereInRange(const Asura_Vector_3 &xPosition, float fRadius);
    static bool IsBBInRange(const Asura_Bounding_Box &xBB);
    static int GetNumberOfPlayingSounds();
    static int GetNumberOfFreeSounds();
private:
    static Asura_Tracking_Handle_List *s_pxPlayingSoundHandleListWithEQ;
    static Asura_Tracking_Handle_List *s_pxPlayingSoundHandleListWithoutEQ;
    static int s_iMaxPlayingSounds;

    // Platform sound layer.
    static int PlatformInitialise();
    static void PlatformShutdown();
    static void PlatformReset();
    static void PlatformSetResetPoint();
    static bool PlatformLoadSoundFromResource(int iFileHandle, int iFileSize, int iLoadedSoundIndex);
    static bool PlatformUnloadSound(const int iLoadedSoundIndex);
    static bool PlatformCreateSound(int iSoundHandle, int iLoadedSoundIndex, bool bLooping, bool b3d);
    static bool PlatformPlaySound(int iPlayingSoundHandle, bool bLooping);
    static bool PlatformDestroySound(int iPlayingSoundHandle);
    static void PlatformUpdate();
    static bool PlatformSoundIsPlaying(int iPlayingSoundHandle);
    static bool PlatformSetSoundVolumePanAndFade(int iPlayingSoundHandle, float fVolume, float fPan, float fFade);
    static bool PlatformSetSoundPitch(int iPlayingSoundHandle, float fPitch);
    static bool PlatformPauseSound(int iPlayingSoundHandle);
    static bool PlatformUnpauseSound(int iPlayingSoundHandle);
    static int Platform_GetMaxSoundsWithEQ();
    static float Platform_GetSoundGroupVolume(SoundGroup eSoundGroup);
    static void Platform_SetSoundGroupVolume(SoundGroup eSoundGroup, float fScale);
    static void Platform_SetReverb(ReverbType eReverb);
    static bool Platform_HardwarePanSetSoundVolume(int iSoundHandle, float fVolume);
    static bool Platform_HardwarePanSetSoundPosition(int iSoundHandle, const Asura_Vector_3 &xPosition);
    static bool Platform_HardwarePanSetSoundSpatial(int iSoundHandle, bool bSpatial);
    static bool Platform_HardwarePanSetSoundRadii(int iSoundHandle, float fInnerRadius, float fOuterRadius);
    static bool Platform_HardwarePanSetSoundForcedPanAndFade(int iSoundHandle, float fPan, float fFade);
    static bool Platform_CreateStreamingSound(int iIndex, const char *pcFilename, SoundGroup eSoundGroup);
    static void Platform_PlayStreamingSound(int iIndex, bool bLooping, bool bPaused);
    static void Platform_StopStreamingSound(int iIndex);
    static void Platform_PauseStreamingSound(int iIndex);
    static void Platform_ResumeStreamingSound(int iIndex);
    static void Platform_ReleaseStreamingSound(int iIndex);
    static bool Platform_StreamingSoundIsReady(int iIndex);
public:
    static int Platform_GetMaxStreamingSounds();
private:
    static void Platform_EnsureAllStreamingSoundsAreStopped();
    static void Platform_SetStreamingSoundVolume(int iIndex, float fVolume);
    static float Platform_GetStreamingSoundLength(int iIndex);
    static float Platform_GetStreamingSoundPosition(int iIndex);
    static bool Platform_StreamingSoundIsFinished(int iIndex);
public:
    // Streaming sounds.
    static int CreateStreamingSound(const char *szFilename, SoundGroup eSoundGroup);
    static void PlayStreamingSound(int iHandle, bool bLoop, bool bPaused);
    static void PauseStreamingSound(int iHandle);
    static void ResumeStreamingSound(int iHandle);
    static void StopStreamingSound(int iHandle);
    static void ReleaseStreamingSound(int iHandle);
    static bool StreamingSoundIsReady(int iHandle);
    static void EnsureAllStreamingSoundsAreStopped();
    static void StreamingSoundSetVolume(int iHandle, float fVolume);
    static bool StreamingSoundIsFinished(int iHandle);
    static float GetStreamingSoundPosition(int iHandle);
    static float GetStreamingSoundLength(int iHandle);
    static Asura_Tracking_Handle_List *s_pxStreamingSoundList;

private:
    static bool s_bUseAutomaticSoundCentre;
    static float s_fSoundGroupVolume[NumSoundGroups];

public:
    enum SoundOutputType {
        SoundOutputStereo = 0,
        SoundOutputMono = 1,
        SoundOutputHeadphones = 2,
        SoundOutputSurround = 3
    };
    enum EQType {
        EQ_OFF = 0,
        EQ_UNDERWATER = 1,
        EQ_DEAFENED = 2,
        NUM_EQ_TYPES = 3
    };
    static bool PlayOneShotSound(Asura_Sound_ID sound_id, const Asura_Vector_3 *pPosition, float outer_radius,
                                 float inner_radius, float fVolume, float fPitch);
    static void PauseSound(int iSoundHandle);
    static void UnpauseSound(int iSoundHandle);
    static Asura_SoundProperties *GetSoundPropertiesByIndex(int iLoadedIndex);
    static Asura_Sound_Handler *s_pxCurrentHandler;
    static Asura_Sound_Handler s_xPermanentHandler;
    static Asura_Sound_Handler s_xResettableHandler;
    static int s_iNumSplitScreens;
    static Asura_Vector_3 s_axSoundCentre[4];
    static Asura_Matrix_3x3 s_axSoundOrientation[4];
    static Asura_ActiveSoundSample *s_pxActiveSoundList;
    static Asura_Tracking_Handle_List *s_pxActiveSoundHandleList;
    static int s_iMaxPlayingSoundsWithEQ;
    static SoundOutputType s_eSoundOutputType;
    static ReverbType s_eCurrentReverbType;
    static EQType s_aeEQType[2];
    static float s_afEQLevel[2];
    static bool s_bUseHardware3dPan;
    static Asura_SoundProperties *s_pxSoundProperties;
    static float s_fPitchScale;
    static bool s_bPitchUsesGameTimeScale;
    static bool s_bMuteSoundFX;
    static bool s_bMuteMusic;
    static Asura_Tracking_Handle_List *s_pxEQHandleList;
    static int s_iNumberOfStreamingSounds;
    static unsigned int s_uNextDynamicSIDIndex;
    static unsigned int s_uNumSystemPauses;
    // Internal (AvP private statics).
    static void StopAll();
    static void StopAllCallback(int iSoundHandle);
    static void UpdateSound(int iSoundHandle);
    static void TraverseUnloadSound(unsigned int eSoundID, int *piLoadedSoundIndex);
    static void TraverseDestroySound(int iSoundHandle);
    static void TraverseDestroyUnloadedSound(int iSoundHandle);
    static bool PlaySoundInternal(int iSoundHandle, float fVolume, float fPan, float fFade);
    static bool Calculate3dVolumePanAndFade(int iSoundHandle, float *pfVolume, float *pfPan, float *pfFade);
    static float GetHardPan(unsigned int iCamID);
    static float GetLinearVolumeFalloff(float fInner, float fOuter, float fDistance);
    static float GetCuboidVolumeFalloff(const Asura_Cuboid3dSoundData *pxCuboidData, const Asura_Vector_3 *pxPosition);
    static bool SetPlayingSoundVolumePanAndFade(int iPlayingSoundHandle, float fVolume, float fPan, float fFade);
    static bool SetPlayingSoundVolume(int iPlayingSoundHandle, float fVolume);
    static bool GetPlayingSoundHandle(int &iHandle, bool bNeedEQ);
    static void ReleasePlayingSoundHandle(int iHandle);
    static bool AddSoundIDToHandler(const Asura_Sound_ID eSoundID, int &iLoadedIndex);
    static bool DeleteSoundIDFromHandler(const Asura_Sound_ID eSoundID);
    static bool FindSoundIDInHandler(const Asura_Sound_ID eSoundID, int &iIndex);
    static bool IsSoundIDInHandler(const Asura_Sound_ID eSoundID);
    static Asura_Sound_ID GetDynamicSoundID();
};

inline bool Asura_Sound_System::GetUseAutomaticSoundCentre() { return s_bUseAutomaticSoundCentre; }

#endif
