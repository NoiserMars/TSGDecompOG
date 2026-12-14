#ifndef ASURA_WII_SOUND_H
#define ASURA_WII_SOUND_H

// Wii sound layer: loads sounds from resources, plays them as voices or Bink streams; streamed sound files.
#include "Asura_Bink.h"

// Load status per sound. Streamed (Bink) sounds are recorded as Asura_Wii_Sound_Bink_Offset_Loaded.
enum Asura_Wii_Sound_LoadStatus {
    Asura_Wii_Sound_Not_Loaded = 0,
    Asura_Wii_Sound_Loaded_Perm = 1,
    Asura_Wii_Sound_Loaded_Temp = 2,
    Asura_Wii_Sound_Bink_Offset_Loaded = 3
};

// Streamed sound location: offset and size in a streamed-sound file.
class Asura_Wii_Sound_File_Data {
public:
    unsigned int m_uOffset;                     // 0x00
    unsigned int m_uSize;                       // 0x04
    int m_iFileIndex;                           // 0x08 index into Asura_Wii_Sound::s_axSoundFilenames, -1 when unset
};

// Streamed-sound file: name and DVD entry number (-1 until the streamed sounds are set up).
class Asura_Wii_Sound_Filename_Entry {
public:
    Asura_Wii_Sound_Filename_Entry();

    int m_iEntrynum;                            // 0x00
    char m_acFilename[128];                     // 0x04
};
//-----------------------------------------------------------------------------
// Purpose: Wii sound service behind the engine's platform sound calls: loading, voices, volume, pan, pitch, pause.
//-----------------------------------------------------------------------------
class Asura_Wii_Sound {
public:
    static int Initialise();
    static void Shutdown();
    static void Update();
    static void Reset();
    static void SetResetPoint();
    static bool LoadSoundFromResource(int iFileHandle, int iFileSize, int iLoadedSoundIndex);
    static bool UnloadSound(int iLoadedSoundIndex);
    static bool CreateSound(int iLoadedSoundIndex, int iSoundHandle, bool bLooping, bool b3d);
    static bool PlaySound(int iSoundHandle, bool bLooping);
    static bool DestroySound(int iSoundHandle);
    static bool IsSoundPlaying(int iSoundHandle);
    static bool SetSoundVolumePanAndFade(int iSoundHandle, float fVolume, float fPan, float fFade);
    static bool SetSoundPitch(int iSoundHandle, float fPitch);
    static bool PauseSound(int iSoundHandle);
    static bool UnpauseSound(int iSoundHandle);
    static void InitStreamedSounds(const char *pcFilename);
    static void AddStreamingSoundData(int iSound, int iOffset, int iSize, unsigned int uHash);

    static Asura_Wii_Sound_Filename_Entry s_axSoundFilenames[4];
    static unsigned int s_uNumFilenames;
    static unsigned int s_uPermanentFilenames;
    static Asura_Wii_Sound_LoadStatus s_axSoundLoadStatus[1536];
    static Asura_Wii_Sound_File_Data s_axSoundFileData[1536];
    static bool s_abActiveSoundTypes[48];
    static Asura_Wii_Bink s_axActiveBinks[48];
};

typedef char AsuraWiiSoundFilenameEntrySize[sizeof(Asura_Wii_Sound_Filename_Entry) == 132 ? 1 : -1];
typedef char AsuraWiiSoundFileDataSize[sizeof(Asura_Wii_Sound_File_Data) == 12 ? 1 : -1];

#endif
