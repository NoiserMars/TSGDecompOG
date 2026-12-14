#ifndef ASURA_AX_H
#define ASURA_AX_H

// Wii AX sound-effect layer under Asura_Wii_Sound. Loads ADPCM sounds into memory, plays them on AX voices.
struct _AXVPB;

// ADPCM sound file header.
class ADPCMHeader {
public:
    unsigned long num_samples;          // 0x00
    unsigned long num_adpcm_nibbles;    // 0x04
    unsigned long sample_rate;          // 0x08
    unsigned short loop_flag;           // 0x0C
    unsigned short format;              // 0x0E
    unsigned long sa;                   // 0x10 start address
    unsigned long ea;                   // 0x14 end address
    unsigned long ca;                   // 0x18 current address
    unsigned short coef[16];            // 0x1C the decoder coefficients
    unsigned short gain;                // 0x3C
    unsigned short ps;                  // 0x3E
    unsigned short yn1;                 // 0x40
    unsigned short yn2;                 // 0x42
    unsigned short lps;                 // 0x44
    unsigned short lyn1;                // 0x46
    unsigned short lyn2;                // 0x48
    unsigned short pad[11];             // 0x4A
};

// Loaded sound: header read from the resource + sample data in MEM2.
class Asura_AX_LoadedSound {
public:
    ADPCMHeader m_xADPCMHeader;         // 0x00
    char *m_pcADPCMData;                // 0x60
};

// Playing sound. AX voice, the loaded sound it plays, paused flag.
class Asura_AX_ActiveSound {
public:
    _AXVPB *m_pxAXVPB;                  // 0x00
    unsigned int m_uLoadedSoundIndex;   // 0x04
    bool m_bIsPaused;                   // 0x08
};

//-----------------------------------------------------------------------------
// Purpose: Static AX sound layer. 48 playing sounds over 1536 loaded; per-sound volume, pitch, pan and fade.
//-----------------------------------------------------------------------------
class Asura_AX {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static bool LoadSoundFromResource(int iFileHandle, int iFileSize, int iLoadedSoundHandle);
    static bool UnloadSound(int iLoadedSoundHandle);
    static void VoiceDropCallback(void *pvVoice);
    static bool CreateSound(int iSoundHandle, int iLoadedSoundIndex);
    static bool PlaySound(int iSoundHandle, bool bLooping);
    static bool PauseSound(int iSoundHandle);
    static bool UnpauseSound(int iSoundHandle);
    static bool DestroySound(int iSoundHandle);
    static bool IsSoundPlaying(int iSoundHandle);
    // Converts a linear volume to the decibel scale AX uses; both volume setters inline it.
    static float LinearVolumeToDecibels(float fVolume);
    static bool SetVolume(int iSoundHandle, float fVolume);
    // Sets the volume of the whole sound-effect group.
    static void SetSoundFXVolume(float fVolume);
    static bool SetPitch(int iSoundHandle, float fPitch);
    static bool SetPan(int iSoundHandle, float fPan);
    static bool SetFade(int iSoundHandle, float fFade);

    static Asura_AX_ActiveSound s_axActiveSounds[48];
    static Asura_AX_LoadedSound s_axLoadedSounds[1536];
    static bool s_bInitialised;
    static char *s_pcZeroBuffer;
    static unsigned int s_uZeroBuffer;
    static int s_iSoundFXVolume;
};

typedef char AsuraAXLoadedSoundSize[sizeof(Asura_AX_LoadedSound) == 100 ? 1 : -1];
typedef char AsuraAXActiveSoundSize[sizeof(Asura_AX_ActiveSound) == 12 ? 1 : -1];

#endif
