// Wii streamed sounds: two Bink streams for long sounds and music from disc.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "MSL_string.h"
#include "Asura_Wii_Bink.h"
#include "Asura_Wii_StreamSound.h"
#include "Asura_PlatformFileAccessUtils.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Wii_Bink *Asura_Wii_StreamSound::s_axStreamingSounds;

void Asura_Wii_StreamSound::Initialise()
{
    if (!s_axStreamingSounds)
        s_axStreamingSounds = new Asura_Wii_Bink[2];
}

void Asura_Wii_StreamSound::Shutdown()
{
    delete[] s_axStreamingSounds;
    s_axStreamingSounds = 0;
}

// Opens a stream. Extension becomes .bik (added if missing); backslashes become forward slashes.
bool Asura_Wii_StreamSound::Create(int iIndex, const char *pcFilename, Asura_Sound_System::SoundGroup eSoundGroup)
{
    static char szBuffer[256];
    strcpy(szBuffer, pcFilename);
    char *pcExtension = strrchr(szBuffer, '.');
    int iLength = strlen(szBuffer);
    if (!pcExtension) {
        szBuffer[iLength] = '.';
        pcExtension = &szBuffer[iLength];
    }
    for (int j = 0; j < 3; j++)
        pcExtension[1 + j] = "bik"[j];
    pcExtension[4] = 0;
    for (char *pc = szBuffer; *pc; pc++) {
        if (*pc == '\\')
            *pc = '/';
    }
    s_axStreamingSounds[iIndex].m_eSoundGroup = eSoundGroup;
    return s_axStreamingSounds[iIndex].Create(szBuffer);
}

void Asura_Wii_StreamSound::Play(int iIndex, bool bLooping)
{
    s_axStreamingSounds[iIndex].Play(bLooping);
}

void Asura_Wii_StreamSound::Stop(int iIndex)
{
    s_axStreamingSounds[iIndex].Stop();
}

void Asura_Wii_StreamSound::Release(int iIndex)
{
    s_axStreamingSounds[iIndex].Release();
}

// Disc check before each stream update.
void Asura_Wii_StreamSound::Update()
{
    Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
    for (int u = 0; u < 2; u++)
        s_axStreamingSounds[u].Update();
}

void Asura_Wii_StreamSound::Pause(int iIndex)
{
    s_axStreamingSounds[iIndex].Pause();
}

void Asura_Wii_StreamSound::Resume(int iIndex)
{
    s_axStreamingSounds[iIndex].Resume();
}

void Asura_Wii_StreamSound::SetVolume(int iIndex, float fVolume)
{
    s_axStreamingSounds[iIndex].SetVolume(fVolume);
}

void Asura_Wii_StreamSound::UpdateVolume()
{
    for (int u = 0; u < 2; u++)
        s_axStreamingSounds[u].UpdateVolume();
}

float Asura_Wii_StreamSound::GetLength(int iIndex)
{
    return s_axStreamingSounds[iIndex].GetLength();
}

float Asura_Wii_StreamSound::GetPosition(int iIndex)
{
    return s_axStreamingSounds[iIndex].GetPosition();
}

bool Asura_Wii_StreamSound::IsFinished(int iIndex)
{
    return s_axStreamingSounds[iIndex].IsFinished();
}
