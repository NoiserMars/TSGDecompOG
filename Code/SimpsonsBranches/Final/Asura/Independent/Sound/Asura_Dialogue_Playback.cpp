// Dialogue playback. A playback object plays a dialogue event (or one line) through a chain of controllers, one per
// nested event level. Each controller: plays one playable of its event -> creates the line's sound, shows its
// subtitle -> waits the item's delay -> next item once sound and subtitle end. When the chain finishes, the playback
// object tells the instance that started it (ASURA_MSG_NOTIFYFINISHED).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Dialogue_Playback.h"
#include "Asura_Dialogue_System.h"
#include "Asura_mempool.h"
#include "Asura_Sound_System.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_CombinedList.h"   // Asura_Entity_Renderable::FindEntity
#include "MSL_wstring.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Controller pool: eight 48-byte controllers.
static Asura_Mempool g_xDialogueControllerMempool(sizeof(Asura_Dialogue_Controller), 8);

// Take a controller from the pool into a member, and return one to it.
static inline bool CreateController(Asura_Dialogue_Controller *&pxController)
{
    pxController = (Asura_Dialogue_Controller *)g_xDialogueControllerMempool.Allocate();
    if (pxController) {
        pxController->Initialise();
        return true;
    }
    return false;
}

static inline void DestroyController(Asura_Dialogue_Controller *&pxController)
{
    if (pxController) {
        pxController->Shutdown();
        g_xDialogueControllerMempool.Deallocate(pxController);
        pxController = 0;
    }
}

// Deletes and clears a pointer member.
template <class T> static inline void SafeDelete(T *&pxObject)
{
    if (pxObject) {
        delete pxObject;
        pxObject = 0;
    }
}

// No instance, no speaker; controller chain and character mapping released.
inline void Asura_Dialogue_PlaybackObject::Reset()
{
    m_bPlaying = false;
    m_uInstanceGuid = ASURA_GUID_UNREGISTERED;
    m_uInstanceHandlerID = 0;
    m_usMessageBlockFromInstance = 0xffff;
    m_uSpeakerGuid = ASURA_GUID_UNREGISTERED;
    if (m_pxFirstController)
        DestroyController(m_pxFirstController);
    if (m_pxCharacterMapping)
        SafeDelete(m_pxCharacterMapping);
}

// Always plays at 100, else a shared random draw in 1..100.
inline bool Asura_Dialogue_Event::CheckPlayProbability() const
{
    if (m_ucPlayProbability == 100)
        return true;
    return Asura_Random::GetInt(1, 100) <= m_ucPlayProbability;
}

Asura_Dialogue_PlaybackObject::Asura_Dialogue_PlaybackObject()
    : m_bNoExternalHandle(false), m_pxFirstController(0), m_pxCharacterMapping(0)
{
    Reset();
}

Asura_Dialogue_PlaybackObject::~Asura_Dialogue_PlaybackObject()
{
    Reset();
}

// The chain plays while its first controller is active. When it stops, the starting instance is notified and the
// object resets.
void Asura_Dialogue_PlaybackObject::Update()
{
    m_bPlaying = false;
    if (m_pxFirstController)
        m_bPlaying = m_pxFirstController->Update();

    if (!m_bPlaying) {
        if (m_uInstanceGuid != ASURA_GUID_UNREGISTERED && Asura_Network::s_pfnProject_ServerMessageHandler) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_NOTIFYFINISHED, 0, 0, 0);
            pxMessage->To = m_uInstanceGuid;
            pxMessage->From = ASURA_GUID_UNREGISTERED;
            Asura_Network::Send(pxMessage, true, true);
        }
        Reset();
    }
}

// Records the instance's details and a copy of the character mappings; the first controller then plays the event's
// chosen playable.
void Asura_Dialogue_PlaybackObject::Play(const Asura_Dialogue_Event *pxEvent,
                                         const Asura_Dialogue_CharacterMappingList *pxMappings, unsigned int uSpeakerGuid,
                                         unsigned short usMessageBlockFromInstance, unsigned int uInstanceGuid,
                                         unsigned int uInstanceHandlerID)
{
    m_uInstanceGuid = uInstanceGuid;
    m_uInstanceHandlerID = uInstanceHandlerID;
    m_usMessageBlockFromInstance = usMessageBlockFromInstance;
    m_uSpeakerGuid = uSpeakerGuid;

    if (pxMappings) {
        m_pxCharacterMapping = new Asura_Dialogue_CharacterMappingList;
        if (m_pxCharacterMapping) {
            unsigned int uNumMappings = pxMappings->m_xMappings.m_uArraySize;
            m_pxCharacterMapping->m_xMappings.SetSize(uNumMappings);
            for (unsigned int u = 0; u < uNumMappings; u++)
                m_pxCharacterMapping->m_xMappings.m_ptArray[u] = pxMappings->m_xMappings.m_ptArray[u];
        }
    }

    m_bPlaying = true;
    if (CreateController(m_pxFirstController)) {
        Asura_Dialogue_System::QueueStaticMessage(pxEvent, pxEvent->m_uInitialMessage, 999, this);
        m_pxFirstController->Play(pxEvent->GetPlayableIndex(), pxEvent, this);
    }
}

void Asura_Dialogue_PlaybackObject::Play(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid)
{
    m_bPlaying = true;
    if (CreateController(m_pxFirstController))
        m_pxFirstController->Play(pxLine, uSpeakerGuid, this);
}

void Asura_Dialogue_PlaybackObject::Stop()
{
    Reset();
}

// Plays playable iPlayableIndex of pxEvent. A nested event gets the next controller if its play probability allows; a
// line gets its speaker, start message, animation and sound.
void Asura_Dialogue_Controller::Play(int iPlayableIndex, const Asura_Dialogue_Event *pxEvent,
                                     Asura_Dialogue_PlaybackObject *pxOwner)
{
    if (iPlayableIndex < 0)
        return;

    const Asura_Dialogue_Playable *pxPlayable = pxEvent->GetPlayable(iPlayableIndex);
    m_uEndMessageID = pxEvent->m_xEndMessageList[iPlayableIndex];
    unsigned int uStartMessage = pxEvent->m_xStartMessageList[iPlayableIndex];
    m_pxEvent = pxEvent;
    m_pxOwner = pxOwner;
    m_fVolumeScale = 1.0f;

    if (pxPlayable->IsEvent()) {
        const Asura_Dialogue_Event *pxChildEvent = (const Asura_Dialogue_Event *)pxPlayable;
        if (pxChildEvent->CheckPlayProbability()) {
            if (CreateController(m_pxNextController)) {
                if (uStartMessage)
                    Asura_Dialogue_System::QueueStaticMessage(m_pxEvent, uStartMessage, m_uCurrentSpeaker, pxOwner);
                Asura_Dialogue_System::QueueStaticMessage(pxChildEvent, pxChildEvent->m_uInitialMessage, 999, pxOwner);
                m_pxNextController->Play(pxChildEvent->GetPlayableIndex(), pxChildEvent, pxOwner);
            }
        } else {
            m_uEndMessageID = 0;
        }
    } else {
        const Asura_Dialogue_Line *pxLine = (const Asura_Dialogue_Line *)pxPlayable;
        unsigned int uCharacter = pxLine->GetCharacter();
        m_uCurrentSpeaker = pxOwner->FindGuidFromCharacter(uCharacter);
        if (uStartMessage)
            Asura_Dialogue_System::QueueStaticMessage(m_pxEvent, uStartMessage, m_uCurrentSpeaker, pxOwner);
        if (m_uCurrentSpeaker != 999 && pxLine->m_uAnimation)
            Asura_Dialogue_System::TriggerAnimation(m_uCurrentSpeaker, pxLine->m_uAnimation);
        m_pxDialogueLine = pxLine;
        CreateSound(*pxLine);
    }
    m_bActive = true;
}

// The next controller's state while there is one, else the subtitle timer or the sound.
inline bool Asura_Dialogue_Controller::IsPlaying() const
{
    if (m_pxNextController)
        return m_pxNextController ? m_pxNextController->m_bActive : false;
    return m_fSubtitleTimer > 0.0f || Asura_Sound_System::SoundIsPlaying(m_iSoundSystemHandle);
}

// The speaker's renderable entity.
inline const Asura_Entity_Renderable *Asura_Dialogue_Controller::FindEntity() const
{
    return Asura_Entity_Renderable::FindEntity(m_uCurrentSpeaker);
}

// Returns whether the controller is still active. Playing: the sound follows the template's gain, the mixer and the
// speaker. Waiting: the item's delay counts down. Then the next item plays, or the event ends with its final message.
bool Asura_Dialogue_Controller::Update()
{
    if (m_pxNextController)
        m_pxNextController->Update();

    if (m_bActive) {
        if (IsPlaying()) {
            if (m_iSoundSystemHandle != -1) {
                float fVolume = m_fVolumeScale;
                const Asura_Dialogue_Line_Template *pxTemplate = m_pxDialogueLine->m_pxTemplate;
                if (pxTemplate)
                    fVolume *= pxTemplate->m_fGain *
                               Asura_Sound_Mixer_System::GetMixerVolume(pxTemplate->GetMixerChannel());
                Asura_Sound_System::SetSoundVolume(m_iSoundSystemHandle, fVolume);
                if (pxTemplate && !pxTemplate->m_bVoiceover) {
                    const Asura_Entity_Renderable *pxEntity = FindEntity();
                    if (pxEntity)
                        Asura_Sound_System::SetSoundPosition(m_iSoundSystemHandle, *pxEntity->GetCurrentPosition(),
                                                             Asura_Sound_System::s_b3dSoundEQDefault);
                }
            }
            m_fSubtitleTimer -= Asura_Timers::GetGameTimeSlice();
        } else if (m_fRemainingDelayTime) {
            m_fRemainingDelayTime -= Asura_Timers::GetFrameTime();
            if (m_fRemainingDelayTime <= 0.0f) {
                m_fRemainingDelayTime = 0.0f;
                StartPlaying();
            }
        } else {
            StopPlaying();
            if (m_pxEvent) {
                if (m_uEndMessageID)
                    Asura_Dialogue_System::QueueStaticMessage(m_pxEvent, m_uEndMessageID, m_uCurrentSpeaker, m_pxOwner);
                if (m_pxEvent->m_ePlaybackType == ASURA_DPT_ALLSEQUENTIAL) {
                    unsigned int uNextItem = m_uCurrentItem + 1;
                    if (uNextItem < m_pxEvent->m_xPlayableList.m_uArraySize) {
                        m_uCurrentItem = uNextItem;
                        Play(uNextItem, m_pxEvent, m_pxOwner);
                    } else {
                        m_bActive = false;
                    }
                } else {
                    m_bActive = false;
                }
                if (!m_bActive)
                    Asura_Dialogue_System::QueueStaticMessage(m_pxEvent, m_pxEvent->m_uFinalMessage, 999, m_pxOwner);
            } else {
                m_bActive = false;
            }
        }
    }
    return m_bActive;
}

// The line's recorded sound length, else one second per twelve characters, at least one second.
inline float Asura_Dialogue_Controller::CalculateSubtitleDuration(const Asura_Dialogue_Line *pxLine, const wchar_t *pwszText)
{
    float fDuration = pxLine->m_fSoundLength;
    if (fDuration)
        return fDuration;
    int iLength = wcslen(pwszText);
    if (1.0f > iLength / 12.0f)
        return 1.0f;
    return iLength / 12.0f;
}

// Plays the sound and shows the line's subtitle for the sound's length, or one second per twelve characters (at least
// one second) when the line has no recorded length.
void Asura_Dialogue_Controller::StartPlaying()
{
    bool bFailedToPlay = false;
    if (m_iSoundSystemHandle != -1)
        bFailedToPlay = !Asura_Sound_System::PlaySound(m_iSoundSystemHandle, false);
    if (!bFailedToPlay) {
        const Asura_Dialogue_Line *pxLine = m_pxDialogueLine;
        if (pxLine) {
            bool bNoSubtitle = pxLine->m_pxTemplate && pxLine->m_pxTemplate->m_bNoSubtitle;
            if (!bNoSubtitle && Asura_Dialogue_System::s_bShowSubtitles && pxLine->m_wszText && pxLine->m_wszText[0]) {
                float fDuration = CalculateSubtitleDuration(pxLine, pxLine->m_wszText);
                Asura_Dialogue_System::SetCurrentDialogueLine(pxLine, m_uCurrentSpeaker, fDuration);
                if (m_iSoundSystemHandle == -1)
                    m_fSubtitleTimer = fDuration;
            }
        }
    }
}

// Releases the rest of the chain, then the sound, the speaker's animation and the subtitle.
void Asura_Dialogue_Controller::StopPlaying()
{
    if (m_pxNextController)
        DestroyController(m_pxNextController);
    if (m_iSoundSystemHandle != -1)
        Asura_Sound_System::DestroySound(m_iSoundSystemHandle);
    if (m_pxDialogueLine) {
        if (m_uCurrentSpeaker != 999 && m_pxDialogueLine->m_uAnimation)
            Asura_Dialogue_System::TriggerAnimation(m_uCurrentSpeaker, 0);
        Asura_Dialogue_System::RemoveCurrentDialogueLine(m_pxDialogueLine);
    }
    m_fSubtitleTimer = 0.0f;
    m_bActive = false;
    m_fVolumeScale = 1.0f;
}

// Waits the item's delay, then plays the line's sound with the template's gain and mixer, position and range. No delay
// -> starts at once.
void Asura_Dialogue_Controller::CreateSound(const Asura_Dialogue_Line &xLine)
{
    const Asura_Dialogue_Line_Template *pxTemplate = xLine.m_pxTemplate;
    Asura_Sound_ID eSoundID = (Asura_Sound_ID)xLine.GetSoundID();
    if (m_pxEvent)
        m_fRemainingDelayTime = m_pxEvent->m_xDelayList[m_uCurrentItem];

    m_iSoundSystemHandle = Asura_Sound_System::CreateSound(eSoundID);
    if (m_iSoundSystemHandle != -1) {
        float fVolume = m_fVolumeScale;
        if (pxTemplate) {
            float fMixerVolumeScale = Asura_Sound_Mixer_System::GetMixerVolume(pxTemplate->GetMixerChannel());
            fVolume = pxTemplate->m_fGain * fMixerVolumeScale;
            bool bIgnoreGameSpeedPitch = Asura_Sound_Mixer_System::IsIgnoreGameSpeedPitch(pxTemplate->GetMixerChannel());
            if (bIgnoreGameSpeedPitch == true)
                Asura_Sound_System::SetSoundPitchUsesTimeScale(m_iSoundSystemHandle, !bIgnoreGameSpeedPitch, 1.0f);
        }
        Asura_Sound_System::SetSoundVolume(m_iSoundSystemHandle, fVolume);
        if (pxTemplate && !pxTemplate->m_bVoiceover) {
            const Asura_Entity_Renderable *pxEntity = FindEntity();
            if (pxEntity) {
                Asura_Sound_System::SetSoundPosition(m_iSoundSystemHandle, *pxEntity->GetCurrentPosition(),
                                                     Asura_Sound_System::s_b3dSoundEQDefault);
                Asura_Sound_System::SetSoundRadius(m_iSoundSystemHandle, pxTemplate->m_fInnerRange,
                                                   pxTemplate->m_fOuterRange);
            }
        }
    }

    if (0.0f == m_fRemainingDelayTime)
        StartPlaying();
}
