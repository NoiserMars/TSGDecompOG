// Sound mixer: channel and preset trees, the mixer system, mixer channels and presets.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_Timers.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Every channel and every preset, by name hash.
static Asura_TemplateHashTree<Asura_Sound_Mixer_Channel *> g_xMixerChannelTree;
static Asura_TemplateHashTree<Asura_Sound_Mixer_Preset *> g_xMixerPresetTree;
Asura_Sound_Mixer *Asura_Sound_Mixer_System::s_pxInstance;

// Set during shutdown; the deleters then leave the trees to be freed whole.
static bool g_bShuttingDown;

void Asura_Sound_Mixer_System::Initialise()
{
    s_pxInstance = new Asura_Sound_Mixer;
}

bool Asura_Sound_Mixer_System::Update()
{
    return s_pxInstance->Update();
}

void Asura_Sound_Mixer_System::Reset()
{
    // The "Default" preset, at once.
    SetPreset(0x5c13d641, 0.0f);    // "Default"; "default"
}

void Asura_Sound_Mixer_System::Shutdown()
{
    g_bShuttingDown = true;
    g_xMixerPresetTree.Traverse(DeletePreset);
    g_xMixerPresetTree.Reset();
    g_xMixerChannelTree.Traverse(DeleteChannel);
    g_xMixerChannelTree.Reset();
    g_bShuttingDown = false;
    delete s_pxInstance;
    s_pxInstance = 0;
}

void Asura_Sound_Mixer_System::DeleteChannel(unsigned int uHash, Asura_Sound_Mixer_Channel **ppxChannel)
{
    Asura_Sound_Mixer_Channel *pxChannel = *ppxChannel;
    if (pxChannel) {
        if (!g_bShuttingDown)
            g_xMixerChannelTree.DeleteNodeByHash(pxChannel->GetHashID());
        delete pxChannel;
    }
}

void Asura_Sound_Mixer_System::DeletePreset(unsigned int uHash, Asura_Sound_Mixer_Preset **ppxPreset)
{
    delete *ppxPreset;
}

Asura_Sound_Mixer_Channel *Asura_Sound_Mixer_System::FindChannelInternal(unsigned int uHash)
{
    Asura_Sound_Mixer_Channel **ppxChannel = g_xMixerChannelTree.GetDataByHash(uHash, true);
    return ppxChannel ? *ppxChannel : 0;
}

Asura_Sound_Mixer_Preset *Asura_Sound_Mixer_System::FindPresetInternal(unsigned int uHashID)
{
    Asura_Sound_Mixer_Preset **ppxPreset = g_xMixerPresetTree.GetDataByHash(uHashID, true);
    return ppxPreset ? *ppxPreset : 0;
}

bool Asura_Sound_Mixer_System::SetPreset(unsigned int uHash, float fFadeTime)
{
    Asura_Sound_Mixer_Preset *pxPreset = FindPresetInternal(uHash);
    if (pxPreset) {
        for (unsigned int u = 0; u < pxPreset->GetNumChannels(); u++) {
            const Asura_Sound_Mixer_ChannelPreset *pxChannelPreset = pxPreset->GetChannel(u);
            Asura_Sound_Mixer_Channel *pxChannel = FindChannelInternal(pxChannelPreset->GetChannelHashID());
            if (pxChannel)
                pxChannel->Set(pxChannelPreset->GetSettings(), fFadeTime);
        }
        return true;
    }
    return false;
}

bool Asura_Sound_Mixer_System::IsIgnoreGameSpeedPitch(const Asura_Sound_Mixer_Channel *const pxChannel)
{
    return pxChannel ? pxChannel->m_xSettings.m_bIgnoreGameSpeedPitch : false;
}

float Asura_Sound_Mixer_System::GetMixerVolume(const Asura_Sound_Mixer_Channel *const pxChannel)
{
    return s_pxInstance->GetMixerVolume(pxChannel);
}

void Asura_Sound_Mixer_System::SetChanged()
{
    s_pxInstance->SetChanged();
}

bool Asura_Sound_Mixer::Update()
{
    if (!m_bChanged)
        return false;
    float fNonSoloScale = 1.0f;
    m_bChanged = false;
    for (unsigned int u = 0; u < m_xChannelsArray.m_uArraySize; u++) {
        m_xChannelsArray[u]->UpdateFade();
        if (m_xChannelsArray[u]->m_fSoloFadeTimer < fNonSoloScale)
            fNonSoloScale = m_xChannelsArray[u]->m_fSoloFadeTimer;
    }
    m_uUpdateFrameStamp++;
    for (unsigned int u = 0; u < m_xChannelsArray.m_uArraySize; u++) {
        m_xChannelsArray[u]->Update(fNonSoloScale, m_uUpdateFrameStamp);
        m_xChannelsArray[u]->m_fCurrentVolume *= m_fMasterVolume;
    }
    return true;
}

Asura_Sound_Mixer_Channel_Settings::Asura_Sound_Mixer_Channel_Settings()
    : m_fVolume(1.0f), m_xSurroundPan(0.5f, 1.0f), m_bPanOverride(false), m_bMute(false), m_bSolo(false),
      m_bIgnoreGameSpeedPitch(false)
{
}

Asura_Sound_Mixer_Channel::Asura_Sound_Mixer_Channel(const char *pcName)
    : m_pxOutput(0), m_fCurrentVolume(1.0f), m_uUpdateFrameStamp(0), m_bFadeToSolo(false), m_fSoloFadeTimer(1.0f),
      m_bFadeToMute(false), m_fMuteFadeTimer(1.0f), m_fFadeStartVolume(1.0f), m_fFadeEndVolume(1.0f),
      m_fVolumeFadeTimer(1.0f), m_fFadeDuration(0.0f)
{
    m_uHashID = Asura_GetHashID(pcName);
    g_xMixerChannelTree.AddNode(m_uHashID, this);
}

void Asura_Sound_Mixer_Channel::UpdateFade()
{
    if (!m_fFadeDuration)
        return;
    bool bChanged = false;
    float fTime = Asura_Timers::GetFrameTime() / m_fFadeDuration;
    if (m_bFadeToSolo) {
        if (0.0f != m_fSoloFadeTimer) {
            m_fSoloFadeTimer -= fTime;
            if (m_fSoloFadeTimer <= 0.0f) {
                m_fSoloFadeTimer = 0.0f;
                if (!m_xSettings.m_bSolo) {
                    m_xSettings.m_bSolo = true;
                    Asura_Sound_Mixer_System::s_pxInstance->AddSolo();
                }
            }
            bChanged = true;
        }
    } else {
        if (1.0f != m_fSoloFadeTimer) {
            m_fSoloFadeTimer += fTime;
            if (m_fSoloFadeTimer > 1.0f)
                m_fSoloFadeTimer = 1.0f;
            if (m_xSettings.m_bSolo && m_fSoloFadeTimer > 0.0f) {
                m_xSettings.m_bSolo = false;
                Asura_Sound_Mixer_System::s_pxInstance->RemoveSolo();
            }
            bChanged = true;
        }
    }
    if (m_bFadeToMute) {
        if (0.0f != m_fMuteFadeTimer) {
            m_fMuteFadeTimer -= fTime;
            if (m_fMuteFadeTimer <= 0.0f) {
                m_fMuteFadeTimer = 0.0f;
                if (!m_xSettings.m_bMute)
                    m_xSettings.m_bMute = true;
            }
            bChanged = true;
        }
    } else {
        if (1.0f != m_fMuteFadeTimer) {
            m_fMuteFadeTimer += fTime;
            if (m_fMuteFadeTimer > 1.0f)
                m_fMuteFadeTimer = 1.0f;
            if (m_xSettings.m_bMute && m_fMuteFadeTimer > 0.0f)
                m_xSettings.m_bMute = false;
            bChanged = true;
        }
    }
    if (1.0f != m_fVolumeFadeTimer) {
        m_fVolumeFadeTimer += fTime;
        if (m_fVolumeFadeTimer > 1.0f)
            m_fVolumeFadeTimer = 1.0f;
        bChanged = true;
        m_xSettings.m_fVolume =
            m_fFadeStartVolume * (1.0f - m_fVolumeFadeTimer) + m_fFadeEndVolume * m_fVolumeFadeTimer;
    }
    if (bChanged)
        Asura_Sound_Mixer_System::s_pxInstance->SetChanged();
    else
        m_fFadeDuration = 0.0f;
}

void Asura_Sound_Mixer_Channel::Update(float fNonSoloScale, unsigned int uFrameStamp)
{
    if (m_uUpdateFrameStamp != uFrameStamp) {
        m_uUpdateFrameStamp = uFrameStamp;
        if (m_xSettings.m_bMute) {
            m_fCurrentVolume = 0.0f;
        } else {
            m_fCurrentVolume = m_xSettings.m_fVolume;
            if (m_pxOutput) {
                m_pxOutput->Update(fNonSoloScale, uFrameStamp);
                m_fCurrentVolume *= m_pxOutput->m_fCurrentVolume;
            }
            m_fCurrentVolume *= m_fMuteFadeTimer;
            float fSoloScale = fNonSoloScale + (1.0f - m_fSoloFadeTimer);
            m_fCurrentVolume *= fSoloScale;
        }
    }
}

void Asura_Sound_Mixer_Channel::Set(const Asura_Sound_Mixer_Channel_Settings &xSettings, float fFadeTime)
{
    m_xSettings.m_xSurroundPan = xSettings.m_xSurroundPan;
    m_xSettings.m_bPanOverride = xSettings.m_bPanOverride;
    m_xSettings.m_bIgnoreGameSpeedPitch = xSettings.m_bIgnoreGameSpeedPitch;
    m_fFadeDuration = fFadeTime;
    if (fFadeTime) {
        m_bFadeToSolo = xSettings.m_bSolo;
        m_bFadeToMute = xSettings.m_bMute;
        m_fFadeStartVolume = m_xSettings.m_fVolume;
        m_fFadeEndVolume = xSettings.m_fVolume;
        m_fVolumeFadeTimer = 0.0f;
    } else {
        SetSolo(xSettings.m_bSolo);
        SetMute(xSettings.m_bMute);
        SetVolume(xSettings.m_fVolume);
    }
    Asura_Sound_Mixer_System::s_pxInstance->SetChanged();
}

void Asura_Sound_Mixer_Channel::SetOutputMixerName(const char *pcOutputMixerName)
{
    m_pxOutput = Asura_Sound_Mixer_System::FindChannelInternal(Asura_GetHashID(pcOutputMixerName));
    Asura_Sound_Mixer_System::s_pxInstance->SetChanged();
}

Asura_Sound_Mixer_Preset::Asura_Sound_Mixer_Preset(const char *pcName) : m_fMasterVolume(0.0f)
{
    m_uHashID = Asura_GetHashID(pcName);
    g_xMixerPresetTree.AddNode(m_uHashID, this);
}

Asura_Sound_Mixer_Preset::~Asura_Sound_Mixer_Preset()
{
    Reset();
    if (!g_bShuttingDown)
        g_xMixerPresetTree.DeleteNodeByHash(m_uHashID);
}
