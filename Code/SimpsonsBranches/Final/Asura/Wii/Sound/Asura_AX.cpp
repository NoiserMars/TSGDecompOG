// Wii AX sound layer. 48 active voices play ADPCM sounds loaded into memory (up to 1536), mixed through MIX.
// One-shots loop on a silent zero buffer once they end. Pause / resume. Volumes go to decibels with a -96 dB floor,
// plus the sound-effect group level.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AX.h"
#include "Asura_FileAccess.h"
#include "Asura_Mem.h"
#include "Asura_Wii_MEM2.h"
#include "RVL_OS.h"
#include "RVL_AI.h"
#include "RVL_AX.h"
#include "RVL_MIX.h"
#include "MSL_math.h"

// The C library's aligned allocation.
extern "C" void *memalign(unsigned long alignment, unsigned long size);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_AX_ActiveSound Asura_AX::s_axActiveSounds[48];           // the voices in use
Asura_AX_LoadedSound Asura_AX::s_axLoadedSounds[1536];         // the loaded sounds
bool Asura_AX::s_bInitialised;
char *Asura_AX::s_pcZeroBuffer;                                // the silent buffer one-shot sounds end on
unsigned int Asura_AX::s_uZeroBuffer;                          // its address in ADPCM nibbles
int Asura_AX::s_iSoundFXVolume;                                // the sound-effect group level, in decibels

static void AXAudioFrameCallBack()
{
    MIXUpdateSettings();
}

void Asura_AX::Initialise()
{
    s_pcZeroBuffer = (char *)memalign(8, 256);
    Asura_Mem::Platform_Set(s_pcZeroBuffer, 0, 256);
    DCFlushRange(s_pcZeroBuffer, 256);
    s_uZeroBuffer = ((unsigned int)s_pcZeroBuffer - 0x80000000) * 2 + 2;   // physical address in ADPCM nibbles

    AIInit(0);
    AXInit();
    MIXInit();

    AISetDSPSampleRate(0);

    AXRegisterCallback(AXAudioFrameCallBack);

    for (unsigned int u = 0; u < 1536; u++)
    {
        s_axLoadedSounds[u].m_pcADPCMData = 0;
    }
    for (unsigned int u = 0; u < 48; u++)
    {
        s_axActiveSounds[u].m_bIsPaused = false;
        s_axActiveSounds[u].m_pxAXVPB = 0;
        s_axActiveSounds[u].m_uLoadedSoundIndex = 0xffffffff;
    }
    s_bInitialised = true;

    AXSetMode(2);
    MIXSetSoundMode(3);
}

void Asura_AX::Shutdown()
{
    MIXQuit();
    AXQuit();

    free(s_pcZeroBuffer);
}

void Asura_AX::Reset()
{
}

void Asura_AX::Update()
{
}

bool Asura_AX::LoadSoundFromResource(int iFileHandle, int iFileSize, int iLoadedSoundHandle)
{
    if (!s_bInitialised)
    {
        Initialise();
    }
    Asura_AX_LoadedSound *xLoadedSound = &s_axLoadedSounds[iLoadedSoundHandle];

    Asura_FileAccess::ReadData(iFileHandle, &xLoadedSound->m_xADPCMHeader, sizeof(ADPCMHeader), false);

    unsigned int uNumBytesPaddedTo4 = iFileSize - sizeof(ADPCMHeader);

    xLoadedSound->m_pcADPCMData = (char *)Asura_Wii_MEM2::Allocate(uNumBytesPaddedTo4, false);
    if (!xLoadedSound->m_pcADPCMData)
    {
        return false;
    }
    Asura_FileAccess::ReadData(iFileHandle, xLoadedSound->m_pcADPCMData, uNumBytesPaddedTo4, false);

    return true;
}

bool Asura_AX::UnloadSound(int iLoadedSoundHandle)
{
    Asura_AX_LoadedSound *xLoadedSound = &s_axLoadedSounds[iLoadedSoundHandle];
    Asura_Wii_MEM2::Free(xLoadedSound->m_pcADPCMData);
    xLoadedSound->m_pcADPCMData = 0;
    return true;
}

// Called by AX when it takes a voice back. The voice's user context is the active-sound handle (CreateSound).
void Asura_AX::VoiceDropCallback(void *pvVoice)
{
    s_axActiveSounds[((_AXVPB *)pvVoice)->userContext].m_pxAXVPB = 0;
}

bool Asura_AX::CreateSound(int iSoundHandle, int iLoadedSoundIndex)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    Asura_AX_LoadedSound *xLoadedSound = &s_axLoadedSounds[iLoadedSoundIndex];

    if (xActiveSound->m_pxAXVPB)
    {
        return true;
    }
    xActiveSound->m_uLoadedSoundIndex = iLoadedSoundIndex;

    xActiveSound->m_pxAXVPB = AXAcquireVoice(1, VoiceDropCallback, iSoundHandle);
    if (xActiveSound->m_pxAXVPB)
    {
        _AXPBADPCM xAXPBAdpcm;
        _AXPBADPCMLOOP xAXPBAdpcmLoop;

        // Mode 8, input 0, the three auxiliary sends at -96.0 dB (tenths), pan 64, surround pan 127, fader 0.
        MIXInitChannel(xActiveSound->m_pxAXVPB, 8, 0, -960, -960, -960, 64, 127, 0);

        Asura_Mem::Platform_Copy(xAXPBAdpcm.a, xLoadedSound->m_xADPCMHeader.coef, sizeof(xAXPBAdpcm.a));
        xAXPBAdpcm.gain = xLoadedSound->m_xADPCMHeader.gain;
        xAXPBAdpcm.pred_scale = xLoadedSound->m_xADPCMHeader.ps;
        xAXPBAdpcm.yn1 = xLoadedSound->m_xADPCMHeader.yn1;
        xAXPBAdpcm.yn2 = xLoadedSound->m_xADPCMHeader.yn2;
        AXSetVoiceAdpcm(xActiveSound->m_pxAXVPB, &xAXPBAdpcm);

        // The loop context repeats the start context (ps / yn1 / yn2, not the header's lps / lyn1 / lyn2).
        xAXPBAdpcmLoop.loop_pred_scale = xLoadedSound->m_xADPCMHeader.ps;
        xAXPBAdpcmLoop.loop_yn1 = xLoadedSound->m_xADPCMHeader.yn1;
        xAXPBAdpcmLoop.loop_yn2 = xLoadedSound->m_xADPCMHeader.yn2;
        AXSetVoiceAdpcmLoop(xActiveSound->m_pxAXVPB, &xAXPBAdpcmLoop);

        AXSetVoiceType(xActiveSound->m_pxAXVPB, 0);
        AXSetVoiceSrcType(xActiveSound->m_pxAXVPB, 4);
        AXSetVoiceSrcRatio(xActiveSound->m_pxAXVPB, xLoadedSound->m_xADPCMHeader.sample_rate / 32000.0f);
        AXSetVoiceState(xActiveSound->m_pxAXVPB, 0);
        return true;
    }
    return false;
}

bool Asura_AX::PlaySound(int iSoundHandle, bool bLooping)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    Asura_AX_LoadedSound *xLoadedSound = &s_axLoadedSounds[xActiveSound->m_uLoadedSoundIndex];

    if (xActiveSound->m_pxAXVPB)
    {
        char *pcAddress = xLoadedSound->m_pcADPCMData;

        if (!pcAddress)
        {
            return false;
        }

        unsigned int uMRAMBufferStart = ((unsigned int)pcAddress - 0x80000000) * 2 + xLoadedSound->m_xADPCMHeader.sa;
        unsigned int uMRAMBufferEnd = ((unsigned int)pcAddress - 0x80000000) * 2 + xLoadedSound->m_xADPCMHeader.ea;

        _AXPBADDR xAXPBAddr;
        if (bLooping)
        {
            xAXPBAddr.loopFlag = 1;
            xAXPBAddr.loopAddressHi = (unsigned short)(uMRAMBufferStart >> 16);
            xAXPBAddr.loopAddressLo = (unsigned short)(uMRAMBufferStart & 0xffff);
        }
        else
        {
            // A one-shot sound loops on the silent zero buffer once it ends.
            xAXPBAddr.loopFlag = 0;
            xAXPBAddr.loopAddressHi = (unsigned short)(s_uZeroBuffer >> 16);
            xAXPBAddr.loopAddressLo = (unsigned short)(s_uZeroBuffer & 0xffff);
        }

        xAXPBAddr.format = 0;
        xAXPBAddr.endAddressHi = (unsigned short)(uMRAMBufferEnd >> 16);
        xAXPBAddr.endAddressLo = (unsigned short)(uMRAMBufferEnd & 0xffff);
        xAXPBAddr.currentAddressHi = (unsigned short)(uMRAMBufferStart >> 16);
        xAXPBAddr.currentAddressLo = (unsigned short)(uMRAMBufferStart & 0xffff);
        AXSetVoiceAddr(xActiveSound->m_pxAXVPB, &xAXPBAddr);
        AXSetVoiceState(xActiveSound->m_pxAXVPB, 1);

        xActiveSound->m_bIsPaused = false;

        return true;
    }
    return false;
}

// Mutes and stops the voice and marks the sound paused.
bool Asura_AX::PauseSound(int iSoundHandle)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    if (xActiveSound->m_pxAXVPB)
    {
        MIXMute(xActiveSound->m_pxAXVPB);
        AXSetVoiceState(xActiveSound->m_pxAXVPB, 0);
        xActiveSound->m_bIsPaused = true;
        return true;
    }
    return false;
}

// Restarts the voice unless its current address (pb.addr, in nibbles) is the zero buffer, i.e. a one-shot that had
// already ended. Either way the sound is no longer paused.
bool Asura_AX::UnpauseSound(int iSoundHandle)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    if (xActiveSound->m_pxAXVPB)
    {
        unsigned int uCurrentAddress = (xActiveSound->m_pxAXVPB->pb.addr.currentAddressHi << 16) +
                                       xActiveSound->m_pxAXVPB->pb.addr.currentAddressLo;
        if (uCurrentAddress != s_uZeroBuffer)
        {
            MIXUnMute(xActiveSound->m_pxAXVPB);
            AXSetVoiceState(xActiveSound->m_pxAXVPB, 1);
        }
        xActiveSound->m_bIsPaused = false;
        return true;
    }
    return false;
}

bool Asura_AX::DestroySound(int iSoundHandle)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];

    if (xActiveSound->m_pxAXVPB)
    {
        MIXReleaseChannel(xActiveSound->m_pxAXVPB);
        AXFreeVoice(xActiveSound->m_pxAXVPB);
        xActiveSound->m_pxAXVPB = 0;
    }
    return true;
}

bool Asura_AX::IsSoundPlaying(int iSoundHandle)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    if (xActiveSound->m_pxAXVPB)
    {
        // A paused sound still counts as playing; otherwise the voice state (1 = running) decides.
        return xActiveSound->m_bIsPaused ? true : xActiveSound->m_pxAXVPB->pb.state == 1;
    }
    return false;
}

// Both volume setters inline this. 0.0000158489 is 10^(-96 / 20): anything quieter is the -96 dB floor.
float Asura_AX::LinearVolumeToDecibels(float fVolume)
{
    if (fVolume > 0.0000158489f)
    {
        return 20.0f * log10f(fVolume);
    }
    return -96.0f;
}

// The mixer input is in tenths of a decibel; the sound-effect group level (SetSoundFXVolume, whole decibels) is added.
bool Asura_AX::SetVolume(int iSoundHandle, float fVolume)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    _AXVPB *pxAXVPB = xActiveSound->m_pxAXVPB;
    if (pxAXVPB)
    {
        MIXSetInput(pxAXVPB, (int)(10.0f * (s_iSoundFXVolume + LinearVolumeToDecibels(fVolume))));
        MIXUnMute(xActiveSound->m_pxAXVPB);
        return true;
    }
    return false;
}

// Sets the sound-effect group level that SetVolume adds.
void Asura_AX::SetSoundFXVolume(float fVolume)
{
    s_iSoundFXVolume = (int)LinearVolumeToDecibels(fVolume);
}

bool Asura_AX::SetPitch(int iSoundHandle, float fPitch)
{
    Asura_AX_ActiveSound *xActiveSound = &s_axActiveSounds[iSoundHandle];
    Asura_AX_LoadedSound *xLoadedSound = &s_axLoadedSounds[xActiveSound->m_uLoadedSoundIndex];
    if (xActiveSound->m_pxAXVPB)
    {
        float fSampleRatio = fPitch * xLoadedSound->m_xADPCMHeader.sample_rate * (1.0f / 32000.0f);
        AXSetVoiceSrcRatio(xActiveSound->m_pxAXVPB, fSampleRatio);
        return true;
    }
    return false;
}

bool Asura_AX::SetPan(int iSoundHandle, float fPan)
{
    if (s_axActiveSounds[iSoundHandle].m_pxAXVPB)
    {
        MIXSetPan(s_axActiveSounds[iSoundHandle].m_pxAXVPB, (int)(127.0f * fPan));
        return true;
    }
    return false;
}

bool Asura_AX::SetFade(int iSoundHandle, float fFade)
{
    if (s_axActiveSounds[iSoundHandle].m_pxAXVPB)
    {
        MIXSetSPan(s_axActiveSounds[iSoundHandle].m_pxAXVPB, (int)(127.0f * fFade));
        return true;
    }
    return false;
}
