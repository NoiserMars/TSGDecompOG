#ifndef ASURA_SOUND_EVENT_H
#define ASURA_SOUND_EVENT_H

// Sound events. Playables (samples, and events made of other playables), play params, instance limits.
// An event is refused if:
//   fewer than m_uMinFreeVoices voices are free;
//   it's beyond m_fMaxOuterRadius;
//   m_uMaxInstances already play in its instance group (0 = default limit; group 0 = the event's hash).
#include "Asura_HeapArray.h"
#include "Asura_Sound_Mixer_System.h"   // Asura_SurroundPan
#include "Asura_Sound_System.h"         // Asura_Sound_ID

class Asura_PrimeSearch;
// Play params: volume, pitch, delay, surround pan, mixing channel.
class Asura_Sound_PlayParams {
public:
    // Full volume and pitch, no delay, no forced pan, no mixing channel. Pan left untouched.
    void Initialise()
    {
        m_fVolume = 1.0f;
        m_fPitch = 1.0f;
        m_fDelay = 0.0f;
        m_bForcedPan = false;
        m_pxMixingChannel = 0;
    }
    float m_fVolume;                                    // 0x00
    float m_fPitch;                                     // 0x04
    float m_fDelay;                                     // 0x08
    Asura_SurroundPan m_xSurroundPan;                   // 0x0C
    bool m_bForcedPan;                                  // 0x14
    Asura_Sound_Mixer_Channel *m_pxMixingChannel;       // 0x18
};
typedef char AsuraSoundPlayParamsSize[sizeof(Asura_Sound_PlayParams) == 0x1c ? 1 : -1];
// Variable-playback event: random intervals and change times.
class Asura_Sound_VariableParams {
public:
    // All intervals and change times = 1.
    void SetDefaults()
    {
        m_fMinInterval = 1.0f; m_fMaxInterval = 1.0f; m_fMinVolumeChangeTime = 1.0f;
        m_fMaxVolumeChangeTime = 1.0f; m_fMinPitchChangeTime = 1.0f; m_fMaxPitchChangeTime = 1.0f;
    }
    float m_fMinInterval;                               // 0x00
    float m_fMaxInterval;                               // 0x04
    float m_fMinVolumeChangeTime;                       // 0x08
    float m_fMaxVolumeChangeTime;                       // 0x0C
    float m_fMinPitchChangeTime;                        // 0x10
    float m_fMaxPitchChangeTime;                        // 0x14
};
typedef char AsuraSoundVariableParamsSize[sizeof(Asura_Sound_VariableParams) == 0x18 ? 1 : -1];

enum ASURA_SOUND_PLAYBACK_TYPE {
    ASURA_PT_SIMULTANEOUS = 0,
    ASURA_PT_ALLSEQUENTIAL = 1,
    ASURA_PT_ONEBYONE = 2,
    ASURA_PT_RANDOM = 3,
    ASURA_PT_CDPLAYERRANDOM = 4,
    ASURA_PT_VARIABLE = 5
};

enum ASURA_3DSOUND_TYPE {
    ASURA_SOUND_POINT = 0,
    ASURA_SOUND_SOLID = 1,
    ASURA_SOUND_NOPAN = 2,
    ASURA_SOUND_DIRECT = 3,
    ASURA_SOUND_RANDOMPOS = 4
};

// Playable type: sample or another event.
enum ASURA_SOUND_PLAYABLE_TYPE {
    ASURA_SOUND_PLAYABLE_SAMPLE = 0,
    ASURA_SOUND_PLAYABLE_EVENT = 1
};
// Reference to one of an event's playables: type + hash.
class Asura_Sound_PlayableID {
public:
    ASURA_SOUND_PLAYABLE_TYPE m_eType;                  // 0x00
    unsigned int m_uHashID;                             // 0x04
};
typedef char AsuraSoundPlayableIDSize[sizeof(Asura_Sound_PlayableID) == 8 ? 1 : -1];
// Playable base (sample or event).
class Asura_Sound_Playable {
public:
    virtual ~Asura_Sound_Playable() {}
    virtual void FillInPlayParams(Asura_Sound_PlayParams &xParams) const = 0;
    virtual bool IsMetaEvent() const = 0;
    virtual bool IsSample() const = 0;
};
// Sample: sound, volume, pitch, loop flag, stays-loaded flag.
class Asura_Sound_Sample : public Asura_Sound_Playable {
public:
    Asura_Sound_Sample(const char *szName);
    virtual ~Asura_Sound_Sample();
    virtual void FillInPlayParams(Asura_Sound_PlayParams &xParams) const
    {
        xParams.m_fVolume *= m_fVolume;
        xParams.m_fPitch *= m_fPitch;
    }
    virtual bool IsMetaEvent() const { return false; }
    virtual bool IsSample() const { return true; }

    Asura_Sound_ID m_eSoundID;                                                        // 0x04
    float m_fVolume;                                                                  // 0x08
    float m_fPitch;                                                                   // 0x0C
    bool m_bLooping;                                                                  // 0x10
    unsigned int m_uHashID;                                                           // 0x14
    bool m_bPermanent;                                                                // 0x18
};
typedef char AsuraSoundSampleSize[sizeof(Asura_Sound_Sample) == 0x1c ? 1 : -1];
//-----------------------------------------------------------------------------
// Purpose: Sound event. Playables list, played according to the playback type.
//-----------------------------------------------------------------------------
// Random volume / pitch / delay ranges, pan, priority, mixing channel, 3D type and radii, instance limits.
class Asura_Sound_Event : public Asura_Sound_Playable {
public:
    Asura_Sound_Event(const char *szName);
    virtual ~Asura_Sound_Event();
    virtual void FillInPlayParams(Asura_Sound_PlayParams &xParams) const;
    Asura_Sound_Playable *GetPlayableSound() const;
    Asura_Sound_Playable *GetPlayableSound(unsigned int uIndex) const;
    void SetPlaybackType(ASURA_SOUND_PLAYBACK_TYPE eType);
    Asura_Sound_VariableParams *GetVariableParams() const;
    virtual bool IsMetaEvent() const { return m_bIsMetaEvent; }
    virtual bool IsSample() const { return false; }
    unsigned int GetNumPlayables() const { return m_xPlayableList.m_uArraySize; }
    bool IsEndlessPlayback() const { return m_bEndlessPlayback; }
    ASURA_SOUND_PLAYBACK_TYPE GetPlaybackType() const { return m_ePlaybackType; }
    float GetMinVolume() const { return m_fMinVol; }
    float GetMaxVolume() const { return m_fMaxVol; }
    float GetMinPitch() const { return m_fMinPitch; }
    float GetMaxPitch() const { return m_fMaxPitch; }
    ASURA_3DSOUND_TYPE Get3dSoundType() const { return m_e3dSoundType; }
    float GetInnerRadius() const { return m_fInnerRadius; }
    float GetOuterRadius() const { return m_fOuterRadius; }
    bool IsLooping() const { return m_bEventLooping; }
    // Instance group = m_uInstanceGroupID, or the event's hash if that's 0.
    unsigned int GetInstanceGroupID() const;

    Asura_HeapArray<Asura_Sound_Playable *> m_xPlayableList;                         // 0x04
    bool m_bIsMetaEvent;                                                              // 0x0C
    bool m_bEndlessPlayback;                                                          // 0x0D
    // NOTE: mutable, since the const GetPlayableSound advances it.
    mutable unsigned int m_uLastPlayedItem;                                           // 0x10
    Asura_PrimeSearch *m_pxPrimeSearch;                                               // 0x14
    float m_fMinVol, m_fMaxVol, m_fMinPitch, m_fMaxPitch, m_fMinDelay, m_fMaxDelay;   // 0x18..0x2C
    Asura_SurroundPan m_xSurroundPan;                                                 // 0x30
    float m_fPriority;                                                                // 0x38
    ASURA_SOUND_PLAYBACK_TYPE m_ePlaybackType;                                        // 0x3C
    Asura_Sound_Mixer_Channel *m_pxMixingChannel;                                     // 0x40
    Asura_Sound_VariableParams *m_pxVariableParams;                                   // 0x44
    bool m_bEventLooping;                                                             // 0x48
    bool m_bEnvironmentalEffects;                                                     // 0x49
    bool m_bPanOverride;                                                              // 0x4A
    ASURA_3DSOUND_TYPE m_e3dSoundType;                                                // 0x4C
    float m_fInnerRadius;                                                             // 0x50
    float m_fOuterRadius;                                                             // 0x54
    unsigned int m_uMaxInstances;                                                     // 0x58
    unsigned int m_uMinFreeVoices;                                                    // 0x5C
    unsigned int m_uInstanceGroupID;                                                  // 0x60
    float m_fMaxOuterRadius;                                                          // 0x64 1e30 means no limit
    unsigned int m_uHashID;                                                           // 0x68
    unsigned int m_uMappingCount;                                                     // 0x6C
};

// Layout checks
typedef char AsuraSoundEventSize[sizeof(Asura_Sound_Event) == 0x70 ? 1 : -1];
typedef char AsuraSoundEventHash[(unsigned)&((Asura_Sound_Event *)0)->m_uHashID == 104 ? 1 : -1];
typedef char AsuraSoundEventEndless[(unsigned)&((Asura_Sound_Event *)0)->m_bEndlessPlayback == 13 ? 1 : -1];

#endif
