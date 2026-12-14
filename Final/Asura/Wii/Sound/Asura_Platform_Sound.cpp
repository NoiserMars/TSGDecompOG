// Wii sound system layer. Sound calls go to Asura_Wii_Sound, the two streamed sounds to Asura_Wii_StreamSound.
// Hardware panning reports success and does nothing.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Wii_Sound.h"
#include "Asura_Wii_StreamSound.h"
#include "Asura_AX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_Sound_System::PlatformInitialise()
{
    return Asura_Wii_Sound::Initialise();
}

void Asura_Sound_System::PlatformShutdown()
{
    Asura_Wii_Sound::Shutdown();
}

void Asura_Sound_System::PlatformReset()
{
    Asura_Wii_Sound::Reset();
}

void Asura_Sound_System::PlatformSetResetPoint()
{
    Asura_Wii_Sound::SetResetPoint();
}

bool Asura_Sound_System::PlatformLoadSoundFromResource(int iFileHandle, int iFileSize, int iLoadedSoundIndex)
{
    return Asura_Wii_Sound::LoadSoundFromResource(iFileHandle, iFileSize, iLoadedSoundIndex);
}

bool Asura_Sound_System::PlatformUnloadSound(const int iLoadedSoundIndex)
{
    return Asura_Wii_Sound::UnloadSound(iLoadedSoundIndex);
}

bool Asura_Sound_System::PlatformCreateSound(int iSoundHandle, int iLoadedSoundIndex, bool bLooping, bool b3d)
{
    return Asura_Wii_Sound::CreateSound(iSoundHandle, iLoadedSoundIndex, bLooping, b3d);
}

bool Asura_Sound_System::PlatformPlaySound(int iPlayingSoundHandle, bool bLooping)
{
    return Asura_Wii_Sound::PlaySound(iPlayingSoundHandle, bLooping);
}

bool Asura_Sound_System::PlatformDestroySound(int iPlayingSoundHandle)
{
    return Asura_Wii_Sound::DestroySound(iPlayingSoundHandle);
}

void Asura_Sound_System::PlatformUpdate()
{
    Asura_Wii_Sound::Update();
}

bool Asura_Sound_System::PlatformSoundIsPlaying(int iPlayingSoundHandle)
{
    return Asura_Wii_Sound::IsSoundPlaying(iPlayingSoundHandle);
}

bool Asura_Sound_System::PlatformSetSoundVolumePanAndFade(int iPlayingSoundHandle, float fVolume, float fPan, float fFade)
{
    return Asura_Wii_Sound::SetSoundVolumePanAndFade(iPlayingSoundHandle, fVolume, fPan, fFade);
}

bool Asura_Sound_System::PlatformSetSoundPitch(int iPlayingSoundHandle, float fPitch)
{
    return Asura_Wii_Sound::SetSoundPitch(iPlayingSoundHandle, fPitch);
}

bool Asura_Sound_System::PlatformPauseSound(int iPlayingSoundHandle)
{
    return Asura_Wii_Sound::PauseSound(iPlayingSoundHandle);
}

bool Asura_Sound_System::PlatformUnpauseSound(int iPlayingSoundHandle)
{
    return Asura_Wii_Sound::UnpauseSound(iPlayingSoundHandle);
}

int Asura_Sound_System::Platform_GetMaxSoundsWithEQ()
{
    return 0;
}

float Asura_Sound_System::Platform_GetSoundGroupVolume(SoundGroup eSoundGroup)
{
    return 1.0f;
}

void Asura_Sound_System::Platform_SetSoundGroupVolume(SoundGroup eSoundGroup, float fScale)
{
    s_fSoundGroupVolume[eSoundGroup] = fScale;
    if (eSoundGroup == SoundGroup_SoundFX)
        Asura_AX::SetSoundFXVolume(fScale);
    Asura_Wii_StreamSound::UpdateVolume();
}

void Asura_Sound_System::Platform_SetReverb(ReverbType eReverb)
{
}

bool Asura_Sound_System::Platform_HardwarePanSetSoundVolume(int iSoundHandle, float fVolume)
{
    return true;
}

bool Asura_Sound_System::Platform_HardwarePanSetSoundPosition(int iSoundHandle, const Asura_Vector_3 &xPosition)
{
    return true;
}

bool Asura_Sound_System::Platform_HardwarePanSetSoundSpatial(int iSoundHandle, bool bSpatial)
{
    return true;
}

bool Asura_Sound_System::Platform_HardwarePanSetSoundRadii(int iSoundHandle, float fInnerRadius, float fOuterRadius)
{
    return true;
}

bool Asura_Sound_System::Platform_HardwarePanSetSoundForcedPanAndFade(int iSoundHandle, float fPan, float fFade)
{
    return true;
}

bool Asura_Sound_System::Platform_CreateStreamingSound(int iIndex, const char *pcFilename, SoundGroup eSoundGroup)
{
    if (iIndex >= 0 && iIndex < 2)
        return Asura_Wii_StreamSound::Create(iIndex, pcFilename, eSoundGroup);
    return false;
}

void Asura_Sound_System::Platform_PlayStreamingSound(int iIndex, bool bLooping, bool bPaused)
{
    if (iIndex >= 0 && iIndex < 2)
        Asura_Wii_StreamSound::Play(iIndex, bLooping);
}

void Asura_Sound_System::Platform_StopStreamingSound(int iIndex)
{
    if (iIndex >= 0 && iIndex < 2)
        Asura_Wii_StreamSound::Stop(iIndex);
}

void Asura_Sound_System::Platform_PauseStreamingSound(int iIndex)
{
    if (iIndex >= 0 && iIndex < 2)
        Asura_Wii_StreamSound::Pause(iIndex);
}

void Asura_Sound_System::Platform_ResumeStreamingSound(int iIndex)
{
    if (iIndex >= 0 && iIndex < 2)
        Asura_Wii_StreamSound::Resume(iIndex);
}

void Asura_Sound_System::Platform_ReleaseStreamingSound(int iIndex)
{
    if (iIndex >= 0 && iIndex < 2)
        Asura_Wii_StreamSound::Release(iIndex);
}

bool Asura_Sound_System::Platform_StreamingSoundIsReady(int iIndex)
{
    return true;
}

int Asura_Sound_System::Platform_GetMaxStreamingSounds()
{
    return 2;
}

void Asura_Sound_System::Platform_EnsureAllStreamingSoundsAreStopped()
{
}

void Asura_Sound_System::Platform_SetStreamingSoundVolume(int iIndex, float fVolume)
{
    if (iIndex >= 0 && iIndex < 2)
        Asura_Wii_StreamSound::SetVolume(iIndex, fVolume);
}

float Asura_Sound_System::Platform_GetStreamingSoundLength(int iIndex)
{
    return Asura_Wii_StreamSound::GetLength(iIndex);
}

float Asura_Sound_System::Platform_GetStreamingSoundPosition(int iIndex)
{
    return Asura_Wii_StreamSound::GetPosition(iIndex);
}

bool Asura_Sound_System::Platform_StreamingSoundIsFinished(int iIndex)
{
    return Asura_Wii_StreamSound::IsFinished(iIndex);
}
