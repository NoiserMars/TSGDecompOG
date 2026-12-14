#ifndef ASURA_SOUND_MIXER_H
#define ASURA_SOUND_MIXER_H

// Sound mixer. Channels (volume, surround pan, mute, solo), presets of channel settings, and the mixer system.

// Surround pan position plus its fade.
class Asura_SurroundPan {
public:
    Asura_SurroundPan() {}
    Asura_SurroundPan(float fPan, float fFade) : m_fPan(fPan), m_fFade(fFade) {}
    float m_fPan;     // 0x00
    float m_fFade;    // 0x04
};
// Mixer channel settings: volume, surround pan, and the muted / soloed / ignores-game-speed-pitch flags.
class Asura_Sound_Mixer_Channel_Settings {
public:
    Asura_Sound_Mixer_Channel_Settings();
    float m_fVolume;                       // 0x00
    Asura_SurroundPan m_xSurroundPan;      // 0x04
    bool m_bPanOverride;                   // 0x0C
    bool m_bMute;                          // 0x0D
    bool m_bSolo;                          // 0x0E
    bool m_bIgnoreGameSpeedPitch;          // 0x0F
};
// Mixer channel. Settings, the channel it outputs to, current volume, and solo / mute / volume fades.
class Asura_Sound_Mixer_Channel {
public:
    Asura_Sound_Mixer_Channel(const char *pcName);
    unsigned int GetHashID() const { return m_uHashID; }
    void SetVolume(float fVolume);
    void SetSolo(bool bSolo);
    void SetMute(bool bMute);
    void SetOutputMixerName(const char *pcOutputMixerName);
    void Set(const Asura_Sound_Mixer_Channel_Settings &xSettings, float fFadeTime);
    // Steps the solo, mute and volume fades by the frame time.
    void UpdateFade();
    // Current volume, worked out once per frame stamp through the output channel.
    void Update(float fNonSoloScale, unsigned int uFrameStamp);
    Asura_Sound_Mixer_Channel_Settings m_xSettings;   // 0x00
    Asura_Sound_Mixer_Channel *m_pxOutput;            // 0x10
    float m_fCurrentVolume;                           // 0x14
    unsigned int m_uUpdateFrameStamp;                 // 0x18
    bool m_bFadeToSolo;                               // 0x1C
    float m_fSoloFadeTimer;                           // 0x20
    bool m_bFadeToMute;                               // 0x24
    float m_fMuteFadeTimer;                           // 0x28
    float m_fFadeStartVolume;                         // 0x2C
    float m_fFadeEndVolume;                           // 0x30
    float m_fVolumeFadeTimer;                         // 0x34
    float m_fFadeDuration;                            // 0x38
    unsigned int m_uHashID;                           // 0x3C
};
// Layout checks
typedef char SoundMixerSettingsSize[sizeof(Asura_Sound_Mixer_Channel_Settings) == 16 ? 1 : -1];
typedef char SoundMixerChannelSize[sizeof(Asura_Sound_Mixer_Channel) == 64 ? 1 : -1];
typedef char SoundMixerFadeEndOffset[(unsigned int)&((Asura_Sound_Mixer_Channel *)0)->m_fFadeEndVolume == 48 ? 1 : -1];
typedef char SoundMixerFadeTimerOffset[(unsigned int)&((Asura_Sound_Mixer_Channel *)0)->m_fVolumeFadeTimer == 52 ? 1 : -1];

#include "Asura_HeapArray.h"
// Settings one preset gives one channel.
class Asura_Sound_Mixer_ChannelPreset {
public:
    const Asura_Sound_Mixer_Channel_Settings &GetSettings() const { return m_xSettings; }
    unsigned int GetChannelHashID() const { return m_uChannelHashID; }
    Asura_Sound_Mixer_Channel_Settings m_xSettings;     // 0x00
    unsigned int m_uChannelHashID;                      // 0x10
};
typedef char SoundMixerChannelPresetSize[sizeof(Asura_Sound_Mixer_ChannelPreset) == 20 ? 1 : -1];
// Mixer preset: settings for a set of channels plus a master volume.
class Asura_Sound_Mixer_Preset {
public:
    Asura_Sound_Mixer_Preset(const char *pcName);
    ~Asura_Sound_Mixer_Preset();
    // Frees the channel settings.
    void Reset()
    {
        for (unsigned int u = 0; u < m_xChannelsArray.m_uArraySize; u++)
            delete m_xChannelsArray[u];
        m_xChannelsArray.Clear();
    }
    unsigned int GetHashID() const { return m_uHashID; }
    unsigned int GetNumChannels() const { return m_xChannelsArray.m_uArraySize; }
    Asura_Sound_Mixer_ChannelPreset *GetChannel(unsigned int u) { return m_xChannelsArray[u]; }
    Asura_HeapArray<Asura_Sound_Mixer_ChannelPreset *> m_xChannelsArray;   // 0x00
    float m_fMasterVolume;                                                 // 0x08
private:
    unsigned int m_uHashID;                                                // 0x0C
};
typedef char SoundMixerPresetSize[sizeof(Asura_Sound_Mixer_Preset) == 16 ? 1 : -1];
// The mixer: every channel and the master volume.
class Asura_Sound_Mixer {
public:
    Asura_Sound_Mixer() : m_fMasterVolume(1.0f), m_uNumSolo(0), m_uUpdateFrameStamp(0), m_bChanged(true) {}
    ~Asura_Sound_Mixer() {}
    // Steps every channel's fades and works out each channel's volume; false when nothing changed.
    bool Update();
    void AddSolo()
    {
        m_uNumSolo++;
        m_bChanged = true;
    }
    void RemoveSolo()
    {
        m_uNumSolo--;
        m_bChanged = true;
    }
    void SetChanged() { m_bChanged = true; }
    float GetMixerVolume(const Asura_Sound_Mixer_Channel *pxChannel)
    {
        return pxChannel ? pxChannel->m_fCurrentVolume : m_fMasterVolume;
    }
    Asura_HeapArray<Asura_Sound_Mixer_Channel *> m_xChannelsArray;         // 0x00
    float m_fMasterVolume;                                                 // 0x08
private:
    unsigned int m_uNumSolo;                                               // 0x0C
    unsigned int m_uUpdateFrameStamp;                                      // 0x10
    bool m_bChanged;                                                       // 0x14
};
typedef char SoundMixerSize[sizeof(Asura_Sound_Mixer) == 24 ? 1 : -1];
//-----------------------------------------------------------------------------
// Purpose: Mixer system. Finds channels, applies presets with a fade, gives a channel's mixed volume.
//-----------------------------------------------------------------------------
class Asura_Sound_Mixer_System {
public:
    static void Initialise();
    static bool Update();
    static void Reset();
    static void Shutdown();
private:
    static void DeleteChannel(unsigned int uHash, Asura_Sound_Mixer_Channel **ppxChannel);
    static void DeletePreset(unsigned int uHash, Asura_Sound_Mixer_Preset **ppxPreset);
    static Asura_Sound_Mixer_Preset *FindPresetInternal(unsigned int uHashID);
public:
    static Asura_Sound_Mixer_Channel *FindChannelInternal(unsigned int uHash);
    static bool SetPreset(unsigned int uHash, float fFadeTime);
    static bool IsIgnoreGameSpeedPitch(const Asura_Sound_Mixer_Channel *const pxChannel);
    static float GetMixerVolume(const Asura_Sound_Mixer_Channel *const pxChannel);
    static void SetChanged();
    static Asura_Sound_Mixer *s_pxInstance;
};
// Mixer-preset message: preset to apply and fade time.
class Asura_Message_SoundMixerPreset {
public:
    unsigned int m_uHashID;     // 0x00
    float m_fFadeTime;          // 0x04
};
// The channel setters apply at once and mark the mixer changed.
inline void Asura_Sound_Mixer_Channel::SetVolume(float fVolume)
{
    m_xSettings.m_fVolume = fVolume;
    m_fFadeEndVolume = fVolume;
    m_fVolumeFadeTimer = 1.0f;
    Asura_Sound_Mixer_System::s_pxInstance->SetChanged();
}
inline void Asura_Sound_Mixer_Channel::SetSolo(bool bSolo)
{
    if (m_xSettings.m_bSolo != bSolo) {
        m_xSettings.m_bSolo = bSolo;
        if (bSolo)
            Asura_Sound_Mixer_System::s_pxInstance->AddSolo();
        else
            Asura_Sound_Mixer_System::s_pxInstance->RemoveSolo();
        m_bFadeToSolo = bSolo;
        m_fSoloFadeTimer = bSolo ? 0.0f : 1.0f;
    }
}
inline void Asura_Sound_Mixer_Channel::SetMute(bool bMute)
{
    m_xSettings.m_bMute = bMute;
    m_bFadeToMute = bMute;
    m_fMuteFadeTimer = bMute ? 0.0f : 1.0f;
    Asura_Sound_Mixer_System::s_pxInstance->SetChanged();
}
typedef char AsuraMessageSoundMixerPresetSize[sizeof(Asura_Message_SoundMixerPreset) == 8 ? 1 : -1];

#endif
