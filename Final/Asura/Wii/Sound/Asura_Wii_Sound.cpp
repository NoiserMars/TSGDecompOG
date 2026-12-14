// Wii sound layer. Sounds load from "DSP" resources into the AX voices. Streamed sounds are Bink files named by the
// level's streamed-sound chunk (InitStreamedSounds / AddStreamingSoundData), played through Bink. A sound handle is an
// AX voice or a Bink stream; each call goes to the matching one. Sounds load as temporary until the reset point is
// set, which makes them permanent.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Wii_Sound.h"
#include "Asura_Sound_System.h"
#include "Asura_AX.h"
#include "Asura_Bink.h"
#include "Asura_Wii_StreamSound.h"
#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_FileAccess.h"
#include "Asura_Mem.h"
#include "Asura_String.h"
#include "RVL_DVD.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Wii_Sound_Filename_Entry Asura_Wii_Sound::s_axSoundFilenames[4];
unsigned int Asura_Wii_Sound::s_uNumFilenames;
unsigned int Asura_Wii_Sound::s_uPermanentFilenames;
Asura_Wii_Sound_LoadStatus Asura_Wii_Sound::s_axSoundLoadStatus[1536];
Asura_Wii_Sound_File_Data Asura_Wii_Sound::s_axSoundFileData[1536];
bool Asura_Wii_Sound::s_abActiveSoundTypes[48];
Asura_Wii_Bink Asura_Wii_Sound::s_axActiveBinks[48];

// An unused filename entry: no disc entry and an empty name.
Asura_Wii_Sound_Filename_Entry::Asura_Wii_Sound_Filename_Entry()
{
    m_iEntrynum = -1;
    Asura_Mem::Platform_Set(m_acFilename, 0, 128);
}

int Asura_Wii_Sound::Initialise()
{
    Asura_AX::Initialise();
    Asura_Wii_HomeButtonMenu::InitialiseSound();
    Asura_Wii_Bink::Initialise();
    Asura_Wii_StreamSound::Initialise();
    for (unsigned int u = 0; u < 1536; u++) {
        s_axSoundLoadStatus[u] = Asura_Wii_Sound_Not_Loaded;
        s_axSoundFileData[u].m_uOffset = 0;
        s_axSoundFileData[u].m_uSize = 0;
        s_axSoundFileData[u].m_iFileIndex = -1;
    }
    return 48;
}

void Asura_Wii_Sound::Shutdown()
{
    Asura_Wii_StreamSound::Shutdown();
    Asura_AX::Shutdown();
}

void Asura_Wii_Sound::Update()
{
    Asura_AX::Update();
    Asura_Wii_StreamSound::Update();
    for (int i = 0; i < 48; i++)
        s_axActiveBinks[i].Update();
}

void Asura_Wii_Sound::Reset()
{
    Asura_AX::Reset();
    s_uNumFilenames = s_uPermanentFilenames;
}

void Asura_Wii_Sound::SetResetPoint()
{
    for (unsigned int u = 0; u < 1536; u++) {
        if (s_axSoundLoadStatus[u] == Asura_Wii_Sound_Loaded_Temp)
            s_axSoundLoadStatus[u] = Asura_Wii_Sound_Loaded_Perm;
    }
    s_uPermanentFilenames = s_uNumFilenames;
}

bool Asura_Wii_Sound::LoadSoundFromResource(int iFileHandle, int iFileSize, int iLoadedSoundIndex)
{
    if (s_axSoundLoadStatus[iLoadedSoundIndex] != Asura_Wii_Sound_Not_Loaded)
        return false;

    unsigned int uOffset = Asura_FileAccess::GetFilePosition(iFileHandle);
    char pcHeader[4];
    Asura_FileAccess::ReadData(iFileHandle, pcHeader, 4, false);
    if (*(unsigned int *)pcHeader == 0) {
        if (uOffset & 31) {
            unsigned int uPadding = 32 - (uOffset & 31);
            uOffset += uPadding;
            if (uPadding - 4) {
                char pcPad[32];
                Asura_FileAccess::ReadData(iFileHandle, pcPad, uPadding - 4, false);
            }
        }
        Asura_FileAccess::ReadData(iFileHandle, pcHeader, 4, false);
    }
    if (pcHeader[0] == 'D' && pcHeader[1] == 'S' && pcHeader[2] == 'P') {
        if (Asura_AX::LoadSoundFromResource(iFileHandle, iFileSize - 4, iLoadedSoundIndex)) {
            s_axSoundLoadStatus[iLoadedSoundIndex] = Asura_Wii_Sound_Loaded_Temp;
            return true;
        }
        return false;
    }
    return false;
}

bool Asura_Wii_Sound::UnloadSound(int iLoadedSoundIndex)
{
    if (s_axSoundLoadStatus[iLoadedSoundIndex] == Asura_Wii_Sound_Loaded_Temp) {
        if (Asura_AX::UnloadSound(iLoadedSoundIndex)) {
            s_axSoundLoadStatus[iLoadedSoundIndex] = Asura_Wii_Sound_Not_Loaded;
            return true;
        }
    } else if (s_axSoundLoadStatus[iLoadedSoundIndex] == Asura_Wii_Sound_Bink_Offset_Loaded) {
        s_axSoundLoadStatus[iLoadedSoundIndex] = Asura_Wii_Sound_Not_Loaded;
        return true;
    }
    return false;
}

bool Asura_Wii_Sound::CreateSound(int iLoadedSoundIndex, int iSoundHandle, bool bLooping, bool b3d)
{
    if (iSoundHandle == -1)
        return false;

    switch (s_axSoundLoadStatus[iLoadedSoundIndex]) {
    case Asura_Wii_Sound_Loaded_Perm:
    case Asura_Wii_Sound_Loaded_Temp:
        s_abActiveSoundTypes[iSoundHandle] = true;
        return Asura_AX::CreateSound(iSoundHandle, iLoadedSoundIndex);
    case Asura_Wii_Sound_Bink_Offset_Loaded: {
        s_abActiveSoundTypes[iSoundHandle] = false;
        bool bSuccess = s_axActiveBinks[iSoundHandle].CreateFromResource(
            s_axSoundFilenames[s_axSoundFileData[iLoadedSoundIndex].m_iFileIndex].m_iEntrynum,
            s_axSoundFileData[iLoadedSoundIndex].m_uOffset);
        s_axActiveBinks[iSoundHandle].m_eSoundGroup = Asura_Sound_System::SoundGroup_SoundFX;
        return bSuccess;
    }
    }
    return false;
}

bool Asura_Wii_Sound::PlaySound(int iSoundHandle, bool bLooping)
{
    if (s_abActiveSoundTypes[iSoundHandle])
        return Asura_AX::PlaySound(iSoundHandle, bLooping);
    s_axActiveBinks[iSoundHandle].Play(bLooping);
    return true;
}

bool Asura_Wii_Sound::DestroySound(int iSoundHandle)
{
    if (s_abActiveSoundTypes[iSoundHandle])
        return Asura_AX::DestroySound(iSoundHandle);
    s_axActiveBinks[iSoundHandle].Release();
    return true;
}

bool Asura_Wii_Sound::IsSoundPlaying(int iSoundHandle)
{
    if (s_abActiveSoundTypes[iSoundHandle])
        return Asura_AX::IsSoundPlaying(iSoundHandle);
    return !s_axActiveBinks[iSoundHandle].IsFinished();
}

bool Asura_Wii_Sound::SetSoundVolumePanAndFade(int iSoundHandle, float fVolume, float fPan, float fFade)
{
    if (s_abActiveSoundTypes[iSoundHandle]) {
        bool bSuccess = Asura_AX::SetVolume(iSoundHandle, fVolume);
        bSuccess = bSuccess && Asura_AX::SetPan(iSoundHandle, fPan);
        bSuccess = bSuccess && Asura_AX::SetFade(iSoundHandle, fFade);
        return bSuccess;
    }
    s_axActiveBinks[iSoundHandle].SetVolume(fVolume);
    return true;
}

bool Asura_Wii_Sound::SetSoundPitch(int iSoundHandle, float fPitch)
{
    if (s_abActiveSoundTypes[iSoundHandle])
        return Asura_AX::SetPitch(iSoundHandle, fPitch);
    return true;
}

bool Asura_Wii_Sound::PauseSound(int iSoundHandle)
{
    if (s_abActiveSoundTypes[iSoundHandle])
        return Asura_AX::PauseSound(iSoundHandle);
    s_axActiveBinks[iSoundHandle].Pause();
    return true;
}

bool Asura_Wii_Sound::UnpauseSound(int iSoundHandle)
{
    if (s_abActiveSoundTypes[iSoundHandle])
        return Asura_AX::UnpauseSound(iSoundHandle);
    s_axActiveBinks[iSoundHandle].Resume();
    return true;
}

void Asura_Wii_Sound::InitStreamedSounds(const char *pcFilename)
{
    Asura_Wii_Sound_Filename_Entry &xEntry = s_axSoundFilenames[s_uNumFilenames++];
    Asura_PrintfToBfr(xEntry.m_acFilename, "%s", 128, true, pcFilename);
    for (int i = 0; xEntry.m_acFilename[i]; i++) {
        if (xEntry.m_acFilename[i] == '\\')
            xEntry.m_acFilename[i] = '/';
    }
    xEntry.m_iEntrynum = DVDConvertPathToEntrynum(xEntry.m_acFilename);
}

void Asura_Wii_Sound::AddStreamingSoundData(int iSound, int iOffset, int iSize, unsigned int uHash)
{
    int iLoadedSoundIndex = Asura_Sound_System::SoundLoadedByPlatformCode(iSound, uHash);
    if (iLoadedSoundIndex >= 0) {
        Asura_Wii_Sound_File_Data &xData = s_axSoundFileData[iLoadedSoundIndex];
        xData.m_iFileIndex = s_uNumFilenames - 1;
        xData.m_uOffset = iOffset;
        xData.m_uSize = iSize;
        s_axSoundLoadStatus[iLoadedSoundIndex] = Asura_Wii_Sound_Bink_Offset_Loaded;
    }
}
