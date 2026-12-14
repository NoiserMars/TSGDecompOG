// Sound event chunks: sound samples, events (playables, variable parameters, mixer channel), event-name mappings,
// mixer channels and presets, the level's phonons, and global settings (default instance limit). Mixer hash 0xBF8D2A62
// is "Master", preset hash 0x5C13D641 is "Default".
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_SoundEvent.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Hash.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Mixer_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Phonon.h"
#include "Asura_Phonon_System.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Reads a sound sample.
bool Asura_Chunk_SoundEvent_Sample::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 3) {
        return false;
    }

    char acName[128];
    xStream.ReadString(acName, 128);

    if (Asura_Sound_Event_Storage::s_xHandler.FindSample(Asura_GetHashID(acName))) {
        return false;
    }

    Asura_Sound_Sample *pxSample = new Asura_Sound_Sample(acName);

    unsigned int uWavHash;
    xStream >> uWavHash;

    xStream.ReadString(0);

    if (uWavHash) {
        pxSample->m_eSoundID = Asura_Sound_System::GetSoundIDFromHash(uWavHash);
    }

    xStream >> pxSample->m_fVolume;
    xStream >> pxSample->m_fPitch;
    xStream >> pxSample->m_fVolume;
    xStream >> pxSample->m_bLooping;

    xStream.ReadString(0);
    xStream.ReadString(0);

    if (Version >= 1) {
        int iNumPlatforms;
        xStream >> iNumPlatforms;
        int iSizeInBytes = iNumPlatforms * 8;
        if (iSizeInBytes > 0) {
            xStream.Skip(iSizeInBytes);
        }
    }

    if (Version >= 2) {
        xStream.ReadString(0);
    }

    if (Version >= 3) {
        bool bJunk;
        xStream >> bJunk;
    }

    return true;
}

bool Asura_Chunk_SoundEvent_Sample::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    return Process(xStream);
}

// Reads a sound event.
bool Asura_Chunk_SoundEvent_Event::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 5) {
        return false;
    }

    char acName[128];
    xStream.ReadString(acName, 128);

    if (Asura_Sound_Event_Storage::s_xHandler.FindEvent(Asura_GetHashID(acName))) {
        return false;
    }

    Asura_Sound_Event *pxEvent = new Asura_Sound_Event(acName);

    xStream >> pxEvent->m_fMinVol;
    xStream >> pxEvent->m_fMaxVol;
    xStream >> pxEvent->m_fMinPitch;
    xStream >> pxEvent->m_fMaxPitch;
    xStream >> pxEvent->m_fMinDelay;
    xStream >> pxEvent->m_fMaxDelay;
    xStream >> pxEvent->m_xSurroundPan.m_fPan;
    xStream >> pxEvent->m_xSurroundPan.m_fFade;
    xStream >> pxEvent->m_fPriority;

    int iTemp;
    xStream >> iTemp;
    ASURA_SOUND_PLAYBACK_TYPE ePlaybackType = (ASURA_SOUND_PLAYBACK_TYPE)iTemp;
    xStream >> pxEvent->m_bEventLooping;
    xStream >> pxEvent->m_bEnvironmentalEffects;
    xStream >> pxEvent->m_bPanOverride;
    if (Version >= 1) {
        xStream >> pxEvent->m_bEndlessPlayback;
    }

    xStream >> iTemp;
    pxEvent->m_e3dSoundType = (ASURA_3DSOUND_TYPE)iTemp;
    xStream >> pxEvent->m_fInnerRadius;
    xStream >> pxEvent->m_fOuterRadius;

    unsigned int uNumPlayable;
    xStream >> uNumPlayable;
    if (uNumPlayable) {
        pxEvent->m_xPlayableList.SetSize(uNumPlayable);

        unsigned int uIndex = 0;
        for (unsigned int i = 0; i < uNumPlayable; i++) {
            Asura_Sound_PlayableID xID;
            xStream >> xID.m_uHashID;
            xStream >> iTemp;
            xID.m_eType = (ASURA_SOUND_PLAYABLE_TYPE)iTemp;

            Asura_Sound_Playable *pxPlayable;
            if (xID.m_eType == ASURA_SOUND_PLAYABLE_SAMPLE) {
                pxPlayable = Asura_Sound_Event_Storage::s_xHandler.FindSample(xID.m_uHashID);
            } else {
                pxPlayable = Asura_Sound_Event_Storage::s_xHandler.FindEvent(xID.m_uHashID);
            }

            if (pxPlayable) {
                pxEvent->m_xPlayableList[uIndex++] = pxPlayable;
            }
        }
        if (uIndex != uNumPlayable) {
            pxEvent->m_xPlayableList.Shrink(uIndex);
        }
    }

    pxEvent->SetPlaybackType(ASURA_PT_ONEBYONE);
    pxEvent->SetPlaybackType(ePlaybackType);

    if (pxEvent->m_ePlaybackType == ASURA_PT_VARIABLE) {
        xStream >> pxEvent->m_pxVariableParams->m_fMinInterval;
        xStream >> pxEvent->m_pxVariableParams->m_fMaxInterval;
        xStream >> pxEvent->m_pxVariableParams->m_fMinVolumeChangeTime;
        xStream >> pxEvent->m_pxVariableParams->m_fMaxVolumeChangeTime;
        xStream >> pxEvent->m_pxVariableParams->m_fMinPitchChangeTime;
        xStream >> pxEvent->m_pxVariableParams->m_fMaxPitchChangeTime;
    }

    char szMixerName[128];
    xStream.ReadString(szMixerName, 128);

    unsigned int uMixerHash = Asura_GetHashID(szMixerName);
    if (uMixerHash != 0xbf8d2a62) {    // "Master"
        pxEvent->m_pxMixingChannel = Asura_Sound_Mixer_System::FindChannelInternal(uMixerHash);
    }

    xStream.ReadString(0);
    xStream.ReadString(0);

    bool bJunk;
    xStream >> bJunk;

    if (Version >= 2) {
        bool bJunk2;
        xStream >> bJunk2;
    }

    if (Version >= 3) {
        xStream.ReadString(0);
    }

    if (Version >= 5) {
        xStream >> pxEvent->m_fMaxOuterRadius;
        xStream >> pxEvent->m_uMaxInstances;
        xStream >> pxEvent->m_uMinFreeVoices;
        xStream >> pxEvent->m_uInstanceGroupID;
        xStream.ReadString(0);
    }

    return true;
}

bool Asura_Chunk_SoundEvent_Event::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    return Process(xStream);
}

// Reads the event-name mappings.
bool Asura_Chunk_SoundEvent_Mapping::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    if (Version > 0) {
        return false;
    }
    xStream.ReadString(0);
    unsigned int uNewHash;
    unsigned int uEventHash;
    xStream >> uEventHash;
    xStream >> uNewHash;
    Asura_Sound_Event_Storage::s_xHandler.AddEventMappingToTree(uEventHash, uNewHash);
    return true;
}

// Reads the mixer's channels and presets.
bool Asura_Chunk_SoundEvent_Mixer::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 1) {
        return false;
    }

    Asura_Sound_Mixer *pxMixerInstance = Asura_Sound_Mixer_System::s_pxInstance;
    if (pxMixerInstance->m_xChannelsArray.m_uArraySize) {
        return false;
    }

    xStream >> pxMixerInstance->m_fMasterVolume;

    unsigned int uNumChannels;
    xStream >> uNumChannels;

    pxMixerInstance->m_xChannelsArray.Clear();
    pxMixerInstance->m_xChannelsArray.SetSize(uNumChannels);

    for (unsigned int i = 0; i < uNumChannels; i++) {
        char acName[128];
        xStream.ReadString(acName, 128);

        Asura_Sound_Mixer_Channel *pxChannel = new Asura_Sound_Mixer_Channel(acName);
        pxMixerInstance->m_xChannelsArray[i] = pxChannel;

        char szOutputMixer[128];
        xStream.ReadString(szOutputMixer, 128);
        pxChannel->SetOutputMixerName(szOutputMixer);

        Asura_Sound_Mixer_Channel_Settings xSettings;

        xStream >> xSettings.m_fVolume;
        xStream >> xSettings.m_xSurroundPan.m_fPan;
        xStream >> xSettings.m_xSurroundPan.m_fFade;
        xStream >> xSettings.m_bPanOverride;
        xStream >> xSettings.m_bMute;
        xStream >> xSettings.m_bSolo;

        if (Version == 0) {
            xSettings.m_bIgnoreGameSpeedPitch = false;
        }
        if (Version >= 1) {
            xStream >> xSettings.m_bIgnoreGameSpeedPitch;
        }

        pxChannel->Set(xSettings, 0.0f);
    }

    unsigned int uNumberOfPresets;
    xStream >> uNumberOfPresets;
    for (unsigned int u = 0; u < uNumberOfPresets; u++) {
        char acName[128];
        xStream.ReadString(acName, 128);

        Asura_Sound_Mixer_Preset *pxPreset = new Asura_Sound_Mixer_Preset(acName);

        xStream >> pxPreset->m_fMasterVolume;

        unsigned int uNumChannels;
        xStream >> uNumChannels;
        pxPreset->m_xChannelsArray.SetSize(uNumChannels);

        for (unsigned int uChannel = 0; uChannel < uNumChannels; uChannel++) {
            pxPreset->m_xChannelsArray[uChannel] = new Asura_Sound_Mixer_ChannelPreset;

            xStream.ReadString(0);

            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_uChannelHashID;
            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_fVolume;
            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_xSurroundPan.m_fPan;
            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_xSurroundPan.m_fFade;
            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_bPanOverride;
            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_bMute;
            xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_bSolo;

            if (Version == 0) {
                pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_bIgnoreGameSpeedPitch = false;
            }
            if (Version >= 1) {
                xStream >> pxPreset->m_xChannelsArray[uChannel]->m_xSettings.m_bIgnoreGameSpeedPitch;
            }
        }
    }

    Asura_Sound_Mixer_System::SetPreset(0x5c13d641, 0.0f);    // "Default"; "default"

    return true;
}

bool Asura_Chunk_SoundEvent_Mixer::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    return Process(xStream);
}

// Reads one phonon.
void Asura_Chunk_SoundEvent_Phonon::ProcessSinglePhonon(Asura_Phonon *pxPhonon, Asura_Chunk_Stream &xStream) const
{
    bool bChunkFlag = Flags & 1;
    unsigned int uEventHashID;
    xStream >> uEventHashID;

    if (uEventHashID) {
        pxPhonon->m_pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(uEventHashID);
    }

    xStream >> pxPhonon->m_xPosition;

    xStream >> pxPhonon->m_bUseOrient;
    xStream >> pxPhonon->m_xOrient;

    xStream >> pxPhonon->m_fInnerRadius;
    xStream >> pxPhonon->m_fOuterRadius;
    xStream >> pxPhonon->m_xInnerCuboidRadius;
    xStream >> pxPhonon->m_xOuterCuboidRadius;

    xStream >> pxPhonon->m_bUseCuboidFalloff;
    xStream >> pxPhonon->m_bStartsActive;
    xStream >> pxPhonon->m_bRetriggerable;

    xStream >> pxPhonon->m_bUseBoundingBox;
    xStream >> pxPhonon->m_bInvertBoundingBox;
    xStream >> pxPhonon->m_xBoundingBox.m_xBox;

    if (Version >= 1) {
        xStream >> pxPhonon->m_xBoundingBox.m_xOrient;
    } else {
        pxPhonon->m_xBoundingBox.m_xOrient = Asura_Maths::IdentityQuat;
    }

    xStream >> pxPhonon->m_bUseRetriggerRadius;
    xStream >> pxPhonon->m_fRetriggerRadius;

    xStream >> pxPhonon->m_bUseRetriggerBoundingBox;
    xStream >> pxPhonon->m_xRetriggerBoundingBox;

    if (bChunkFlag) {
        xStream.Skip(8);
        xStream.ReadString(0);
    }

    pxPhonon->m_bIsActive = pxPhonon->m_bStartsActive;
    pxPhonon->m_bHasChanged = true;

    pxPhonon->CalculateLargestRadius();
}

bool Asura_Chunk_SoundEvent_Phonon::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    if (Version > 1) {
        return false;
    }
    unsigned int uGuid;
    int iNumPhonons;
    xStream >> iNumPhonons;
    for (int i = 0; i < iNumPhonons; i++) {
        xStream >> uGuid;
        Asura_Phonon *pxPhonon = Asura_Phonon_System::s_xHandler.AllocatePhonon(uGuid);
        if (pxPhonon) {
            ProcessSinglePhonon(pxPhonon, xStream);
        }
    }
    return true;
}

// Reads the global sound settings.
bool Asura_Chunk_SoundEvent_GlobalSettings::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    if (Version > 0) {
        return false;
    }
    unsigned int uDefaultMaxInstances;
    xStream >> uDefaultMaxInstances;
    Asura_Sound_Event_System::s_uDefaultMaxInstances = uDefaultMaxInstances;
    return true;
}
