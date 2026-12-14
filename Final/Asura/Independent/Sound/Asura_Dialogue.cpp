// Dialogue storage. Events, lines and line templates register by hash in the handler's three trees on creation and
// leave them on destruction. The reset point marks everything loaded so far as permanent; a reset deletes the rest.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Dialogue.h"
#include "Asura_Dialogue_System.h"
#include "Asura_PrimeSearch.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_String.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Set while the storage shuts down; the playables then leave the trees to the reset that follows.
static bool g_bShuttingDown;

Asura_Dialogue_Handler Asura_Dialogue_Storage::s_xHandler;

inline Asura_Dialogue_Playable::Asura_Dialogue_Playable(const char *pcName)
{
    m_bPermanent = false;
    m_uHashID = Asura_GetHashID(pcName);
}

inline Asura_Dialogue_Line_Template::~Asura_Dialogue_Line_Template()
{
    if (!g_bShuttingDown)
        Asura_Dialogue_Storage::s_xHandler.m_xLineTemplateTree.DeleteNodeByHash(m_uHashID);
}

void Asura_Dialogue_Storage::Shutdown()
{
    g_bShuttingDown = true;
    s_xHandler.Shutdown();
    g_bShuttingDown = false;
}

void Asura_Dialogue_Storage::Reset()
{
    Asura_Dialogue_Handler &xHandler = s_xHandler;
    xHandler.Reset();
}

void Asura_Dialogue_Handler::Shutdown()
{
    m_xEventTree.Traverse(DeleteEvent);
    m_xEventTree.Reset();
    m_xLineTree.Traverse(DeleteLine);
    m_xLineTree.Reset();
    m_xLineTemplateTree.Traverse(DeleteLineTemplate);
    m_xLineTemplateTree.Reset();
}

void Asura_Dialogue_Handler::Reset()
{
    m_xEventTree.Traverse(DeleteNonPermanentEvent);
    m_xLineTree.Traverse(DeleteNonPermanentLine);
    m_xLineTemplateTree.Traverse(DeleteNonPermanentLineTemplate);
}

void Asura_Dialogue_Handler::SetResetPoint()
{
    m_xEventTree.Traverse(FlagEventAsPermanent);
    m_xLineTree.Traverse(FlagLineAsPermanent);
    m_xLineTemplateTree.Traverse(FlagLineTemplateAsPermanent);
}

void Asura_Dialogue_Handler::DeleteEvent(unsigned int uHash, Asura_Dialogue_Event **ppxEvent)
{
    delete *ppxEvent;
}

void Asura_Dialogue_Handler::DeleteLine(unsigned int uHash, Asura_Dialogue_Line **ppxLine)
{
    delete *ppxLine;
}

void Asura_Dialogue_Handler::DeleteLineTemplate(unsigned int uHash, Asura_Dialogue_Line_Template **ppxTemplate)
{
    delete *ppxTemplate;
}

void Asura_Dialogue_Handler::DeleteNonPermanentEvent(unsigned int uHash, Asura_Dialogue_Event **ppxEvent)
{
    if (!(*ppxEvent)->m_bPermanent)
        delete *ppxEvent;
}

void Asura_Dialogue_Handler::DeleteNonPermanentLine(unsigned int uHash, Asura_Dialogue_Line **ppxLine)
{
    if (!(*ppxLine)->m_bPermanent)
        delete *ppxLine;
}

void Asura_Dialogue_Handler::DeleteNonPermanentLineTemplate(unsigned int uHash,
                                                            Asura_Dialogue_Line_Template **ppxTemplate)
{
    if (!(*ppxTemplate)->m_bPermanent)
        delete *ppxTemplate;
}

void Asura_Dialogue_Handler::FlagEventAsPermanent(unsigned int uHash, Asura_Dialogue_Event **ppxEvent)
{
    (*ppxEvent)->m_bPermanent = true;
}

void Asura_Dialogue_Handler::FlagLineAsPermanent(unsigned int uHash, Asura_Dialogue_Line **ppxLine)
{
    (*ppxLine)->m_bPermanent = true;
}

void Asura_Dialogue_Handler::FlagLineTemplateAsPermanent(unsigned int uHash,
                                                         Asura_Dialogue_Line_Template **ppxTemplate)
{
    (*ppxTemplate)->m_bPermanent = true;
}

const Asura_Dialogue_Event *Asura_Dialogue_Handler::FindEvent(unsigned int uHashID)
{
    Asura_Dialogue_Event **ppxEvent = m_xEventTree.GetDataByHash(uHashID, true);
    return ppxEvent ? *ppxEvent : 0;
}

const Asura_Dialogue_Line *Asura_Dialogue_Handler::FindLine(unsigned int uHashID)
{
    Asura_Dialogue_Line **ppxLine = m_xLineTree.GetDataByHash(uHashID, true);
    return ppxLine ? *ppxLine : 0;
}

const Asura_Dialogue_Line_Template *Asura_Dialogue_Handler::FindLineTemplate(unsigned int uHashID)
{
    Asura_Dialogue_Line_Template **ppxLineTemplate = m_xLineTemplateTree.GetDataByHash(uHashID, true);
    return ppxLineTemplate ? *ppxLineTemplate : 0;
}

void Asura_Dialogue_Handler::ResetInGameState()
{
    m_xEventTree.Traverse(ResetInGameStateCallback);
}

void Asura_Dialogue_Handler::ResetInGameStateCallback(unsigned int uHash, Asura_Dialogue_Event **ppxEvent)
{
    (*ppxEvent)->m_uLastPlayedItem = 0xFFFFFFFF;
}

Asura_Dialogue_Event::Asura_Dialogue_Event(const char *pcName)
    : Asura_Dialogue_Playable(pcName), m_ePlaybackType(ASURA_DPT_CDPLAYERRANDOM), m_uInitialMessage(0),
      m_uFinalMessage(0), m_fReplayDelayTime(0.0f), m_ucPlayProbability(100), m_cPriority(100), m_bGlobalEvent(false),
      m_uLastPlayedItem(0xFFFFFFFF), m_pxPrimeSearch(0)
{
    Asura_Dialogue_Event *pxThis = this;
    Asura_Dialogue_Storage::s_xHandler.m_xEventTree.AddNode(m_uHashID, pxThis);
}

inline Asura_Dialogue_Playable::~Asura_Dialogue_Playable()
{
}

Asura_Dialogue_Event::~Asura_Dialogue_Event()
{
    unsigned int uHashID;
    for (unsigned int i = 0; i < m_xMessageStore.m_uArraySize; i++)
        delete m_xMessageStore[i];
    delete m_pxPrimeSearch;
    if (!g_bShuttingDown) {
        uHashID = m_uHashID;
        Asura_Dialogue_Storage::s_xHandler.m_xEventTree.DeleteNodeByHash(uHashID);
    }
}

int Asura_Dialogue_Event::GetPlayableIndex() const
{
    unsigned int uNumPlayables = m_xPlayableList.m_uArraySize;
    if (!uNumPlayables)
        return -1;
    switch (m_ePlaybackType) {
    case ASURA_DPT_ALLSEQUENTIAL:
        m_uLastPlayedItem = 0;
        break;
    case ASURA_DPT_ONEBYONE:
        m_uLastPlayedItem = (m_uLastPlayedItem + 1) % uNumPlayables;
        break;
    case ASURA_DPT_RANDOM: {
        unsigned int uTotalWeight = 0;
        for (unsigned int u = 0; u < uNumPlayables; u++)
            uTotalWeight += m_xWeightsList[u];
        if (!uTotalWeight) {
            m_uLastPlayedItem = Asura_Random::GetIntU() % uNumPlayables;
        } else {
            int iRandom = Asura_Random::GetIntU() % uTotalWeight;
            for (unsigned int u = 0; u < uNumPlayables; u++) {
                iRandom -= m_xWeightsList[u];
                if (iRandom < 0) {
                    m_uLastPlayedItem = u;
                    break;
                }
            }
        }
        break;
    }
    case ASURA_DPT_CDPLAYERRANDOM:
        if (uNumPlayables == 1) {
            m_uLastPlayedItem = 0;
        } else {
            if (m_pxPrimeSearch->m_iSearches == *m_pxPrimeSearch->m_piCurrentPrime)
                m_pxPrimeSearch->Regenerate();
            unsigned int uNext = m_pxPrimeSearch->GetNext();
            if (m_uLastPlayedItem == uNext)
                uNext = m_pxPrimeSearch->GetNext();
            m_uLastPlayedItem = uNext;
        }
        break;
    default:
        m_uLastPlayedItem = 0;
        break;
    }
    return m_uLastPlayedItem;
}

const Asura_Dialogue_Playable *Asura_Dialogue_Event::GetPlayable(unsigned int uIndex) const
{
    if (uIndex >= m_xPlayableList.m_uArraySize)
        return 0;
    return m_xPlayableList[uIndex];
}

void Asura_Dialogue_Event::TriggerMessages(unsigned int uMessageID, unsigned int uSpeakerGuid,
                                           unsigned short usMessageBlockFromInstance,
                                           unsigned int uStaticMessageHandler) const
{
    if (uMessageID && Asura_Network::s_pfnProject_ServerMessageHandler) {
        const Asura_Dialogue_Message *pxMessage = GetMessageFromID(uMessageID);
        if (pxMessage)
            pxMessage->m_xMessageBlock.SendMessagesForDialogueSystem(uSpeakerGuid, usMessageBlockFromInstance,
                                                                     &Asura_StaticMessage_System::s_xHandler);
    }
}

Asura_Dialogue_Line::Asura_Dialogue_Line(const char *szName) : Asura_Dialogue_Playable(szName)
{
    m_xCharacterID = 0;
    m_wszText = 0;
    m_pxTemplate = 0;
    m_uSoundHash = 0;
    m_uAnimation = 0;
    m_fSoundLength = 0.0f;
    {
        Asura_String xTemp("sounds/dialogue/english/");
        xTemp += szName;
        xTemp += ".wav";
        m_uSoundHash = Asura_GetHashID(xTemp.GetString());
    }
    Asura_Dialogue_Line *pxThis = this;
    Asura_Dialogue_Storage::s_xHandler.m_xLineTree.AddNode(m_uHashID, pxThis);
}

Asura_Dialogue_Line::~Asura_Dialogue_Line()
{
    Asura_Dialogue_System::RemoveCurrentDialogueLine(this);
    if (!g_bShuttingDown)
        Asura_Dialogue_Storage::s_xHandler.m_xLineTree.DeleteNodeByHash(m_uHashID);
    delete[] m_wszText;
}

int Asura_Dialogue_Line::GetSoundID() const
{
    return Asura_Sound_System::GetSoundIDFromHash(m_uSoundHash);
}

Asura_Dialogue_Line_Template::Asura_Dialogue_Line_Template(const char *szName)
{
    m_fGain = 1.0f;
    m_fInnerRange = 5.0f;
    m_fOuterRange = 30.0f;
    m_fMinGain = 0.0f;
    m_bVoiceover = false;
    m_bNoWavForPSP = false;
    m_bNoSubtitle = false;
    m_pxMixingChannel = 0;
    m_uMixerHash = 0;
    m_bPermanent = false;
    m_uHashID = Asura_GetHashID(szName);
    Asura_Dialogue_Line_Template *pxThis = this;
    Asura_Dialogue_Storage::s_xHandler.m_xLineTemplateTree.AddNode(m_uHashID, pxThis);
}

const Asura_Sound_Mixer_Channel *Asura_Dialogue_Line_Template::GetMixerChannel() const
{
    if (m_pxMixingChannel)
        return m_pxMixingChannel;
    if (m_uMixerHash) {
        m_pxMixingChannel = Asura_Sound_Mixer_System::FindChannelInternal(m_uMixerHash);
        if (!m_pxMixingChannel)
            m_uMixerHash = 0;
    }
    return m_pxMixingChannel;
}
