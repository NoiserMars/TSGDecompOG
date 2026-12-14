// Sound events. An event picks one of its playables by playback type and randomises the play parameters between its
// limits.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Sound_Event.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_PrimeSearch.h"
#include "Asura_Random.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Sound_Event::Asura_Sound_Event(const char *szName)
    : m_uLastPlayedItem(0),
      m_pxPrimeSearch(0),
      m_fMinVol(1.0f),
      m_fMaxVol(1.0f),
      m_fMinPitch(1.0f),
      m_fMaxPitch(1.0f),
      m_fMinDelay(0.0f),
      m_fMaxDelay(0.0f),
      m_xSurroundPan(0.5f, 1.0f),
      m_fPriority(1.0f),
      m_ePlaybackType(ASURA_PT_CDPLAYERRANDOM),
      m_pxMixingChannel(0),
      m_pxVariableParams(0),
      m_bEventLooping(false),
      m_bEnvironmentalEffects(true),
      m_bPanOverride(false),
      m_e3dSoundType(ASURA_SOUND_POINT),
      m_fInnerRadius(5.0f),
      m_fOuterRadius(30.0f),
      m_uMaxInstances(0),
      m_uMinFreeVoices(0),
      m_uInstanceGroupID(0),
      m_fMaxOuterRadius(1.0e30f),
      m_uMappingCount(0)
{
    m_uHashID = Asura_GetHashID(szName);
    Asura_Sound_Event_Storage::s_xHandler.AddEventToTree(*this);
}

Asura_Sound_Event::~Asura_Sound_Event()
{
    delete m_pxPrimeSearch;
    delete m_pxVariableParams;
}

void Asura_Sound_Event::FillInPlayParams(Asura_Sound_PlayParams &xParams) const
{
    xParams.m_fVolume *= Asura_Random::GetFloat(m_fMinVol, m_fMaxVol);
    xParams.m_fPitch *= Asura_Random::GetFloat(m_fMinPitch, m_fMaxPitch);
    xParams.m_fDelay += Asura_Random::GetFloat(m_fMinDelay, m_fMaxDelay);
    if (m_bPanOverride) {
        if (xParams.m_bForcedPan) {
            xParams.m_xSurroundPan.m_fPan = 0.5f * (xParams.m_xSurroundPan.m_fPan + m_xSurroundPan.m_fPan); xParams.m_xSurroundPan.m_fFade = 0.5f * (xParams.m_xSurroundPan.m_fFade + m_xSurroundPan.m_fFade);
        } else {
            xParams.m_bForcedPan = true;
            xParams.m_xSurroundPan = m_xSurroundPan;
        }
    }
    if (!xParams.m_pxMixingChannel) {
        xParams.m_pxMixingChannel = m_pxMixingChannel;
    }
}

Asura_Sound_Playable *Asura_Sound_Event::GetPlayableSound() const
{
    if (m_xPlayableList.m_uArraySize == 0) {
        return 0;
    }
    switch (m_ePlaybackType) {
    case ASURA_PT_ALLSEQUENTIAL:
        m_uLastPlayedItem = 0;
        break;
    case ASURA_PT_ONEBYONE:
        m_uLastPlayedItem = (m_uLastPlayedItem + 1) % m_xPlayableList.m_uArraySize;
        break;
    case ASURA_PT_RANDOM:
        m_uLastPlayedItem = Asura_Random::GetInt(0, m_xPlayableList.m_uArraySize - 1);
        break;
    case ASURA_PT_CDPLAYERRANDOM:
        if (m_xPlayableList.m_uArraySize == 1) {
            m_uLastPlayedItem = 0;
        } else {
            if (m_pxPrimeSearch->m_iSearches == *m_pxPrimeSearch->m_piCurrentPrime) {
                m_pxPrimeSearch->Regenerate();
            }
            unsigned int uNextItem = m_pxPrimeSearch->GetNext();
            if (m_uLastPlayedItem == uNextItem) uNextItem = m_pxPrimeSearch->GetNext();
            m_uLastPlayedItem = uNextItem;
        }
        break;
    default:
        m_uLastPlayedItem = 0;
        break;
    }
    return m_xPlayableList[m_uLastPlayedItem];
}

Asura_Sound_Playable *Asura_Sound_Event::GetPlayableSound(unsigned int uIndex) const
{
    return (uIndex >= m_xPlayableList.m_uArraySize) ? 0 : m_xPlayableList[uIndex];
}

void Asura_Sound_Event::SetPlaybackType(ASURA_SOUND_PLAYBACK_TYPE eType)
{
    if (m_ePlaybackType == eType) {
        return;
    }
    if (m_ePlaybackType == ASURA_PT_CDPLAYERRANDOM) {
        delete m_pxPrimeSearch;
        m_pxPrimeSearch = 0;
    } else if (m_ePlaybackType == ASURA_PT_VARIABLE) {
        delete m_pxVariableParams;
        m_pxVariableParams = 0;
    }
    if (eType == ASURA_PT_CDPLAYERRANDOM) {
        if (m_xPlayableList.m_uArraySize) {
            m_pxPrimeSearch = new Asura_PrimeSearch(m_xPlayableList.m_uArraySize);
        }
    } else if (eType == ASURA_PT_VARIABLE) {
        m_pxVariableParams = new Asura_Sound_VariableParams;
        m_pxVariableParams->SetDefaults();
    }
    m_ePlaybackType = eType;
}

Asura_Sound_VariableParams *Asura_Sound_Event::GetVariableParams() const
{
    return m_pxVariableParams;
}

Asura_Sound_Sample::Asura_Sound_Sample(const char *szName)
    : m_eSoundID(ASURA_SID_NO_SOUND),
      m_fVolume(1.0f),
      m_fPitch(1.0f),
      m_bLooping(false),
      m_bPermanent(false)
{
    m_uHashID = Asura_GetHashID(szName);
    Asura_Sound_Event_Storage::s_xHandler.AddSampleToTree(*this);
}

Asura_Sound_Sample::~Asura_Sound_Sample()
{
    Asura_Sound_Event_Storage::s_xHandler.RemoveSampleFromTree(*this);
}
