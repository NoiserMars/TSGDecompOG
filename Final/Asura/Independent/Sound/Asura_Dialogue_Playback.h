#ifndef ASURA_DIALOGUE_PLAYBACK_H
#define ASURA_DIALOGUE_PLAYBACK_H

// Playback object that plays an event or line for a speaker, and the controllers that play each item. Controllers
// come from a pool of eight in Asura_Dialogue_Playback.cpp.
#include "Asura_Dialogue.h"
#include "Asura_ServerEntity_DialogueTrigger.h"   // Asura_Dialogue_CharacterMappingList

class Asura_Entity_Renderable;
class Asura_Dialogue_Controller;

// Plays one dialogue event or line. Chain of controllers, character mapping (character -> entity GUID), speaker, and
// the instance that started it.
class Asura_Dialogue_PlaybackObject {
public:
    Asura_Dialogue_PlaybackObject();
    ~Asura_Dialogue_PlaybackObject();
    void Update();
    void Play(const Asura_Dialogue_Event *pxEvent, const Asura_Dialogue_CharacterMappingList *pxMappings,
              unsigned int uSpeakerGuid, unsigned short usMessageBlockFromInstance, unsigned int uInstanceGuid,
              unsigned int uInstanceHandlerID);
    void Play(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid);
    void Stop();
    // GUID of the entity speaking for a character. Speaker if there's no mapping, 999 if the character isn't mapped.
    unsigned int FindGuidFromCharacter(unsigned int uCharacter) const
    {
        if (!m_pxCharacterMapping)
            return m_uSpeakerGuid;
        for (unsigned int u = 0; u < m_pxCharacterMapping->m_xMappings.m_uArraySize; u++) {
            const Asura_Dialogue_CharacterMapping &xMapping = m_pxCharacterMapping->m_xMappings[u];
            if (xMapping.m_uCharacterHashID == uCharacter)
                return xMapping.m_uCharacterGuid;
        }
        return 999;
    }
    bool NoExternalHandle() const { return m_bNoExternalHandle; }
    void SetHasExternalHandle(bool bHasExternalHandle) { m_bNoExternalHandle = !bHasExternalHandle; }
    bool IsPlaying() const { return m_bPlaying; }
    unsigned short GetMessageBlockFromInstance() const { return m_usMessageBlockFromInstance; }
private:
    void Reset();

    bool m_bNoExternalHandle;                                                           // 0x00
    bool m_bPlaying;                                                                    // 0x01
    Asura_Dialogue_Controller *m_pxFirstController;                                     // 0x04
    Asura_Dialogue_CharacterMappingList *m_pxCharacterMapping;                          // 0x08
    unsigned int m_uSpeakerGuid;                                                        // 0x0C
    unsigned short m_usMessageBlockFromInstance;                                        // 0x10
    unsigned int m_uInstanceGuid;                                                       // 0x14
    unsigned int m_uInstanceHandlerID;                                                  // 0x18
};
typedef char DialoguePlaybackObjectSize[sizeof(Asura_Dialogue_PlaybackObject) == 0x1c ? 1 : -1];

// Plays one item of an event (or one line): sound, delay before it, subtitle timer, end message, link to the next
// controller.
class Asura_Dialogue_Controller {
public:
    // Pooled controllers are set up / released through Initialise and Shutdown, never constructed.
    void Initialise()
    {
        m_pxEvent = 0;
        m_pxOwner = 0;
        m_pxDialogueLine = 0;
        m_uCurrentSpeaker = 999;
        m_bActive = false;
        m_fRemainingDelayTime = 0.0f;
        m_uCurrentItem = 0;
        m_uEndMessageID = 0;
        m_iSoundSystemHandle = -1;
        m_pxNextController = 0;
        m_fSubtitleTimer = 0.0f;
        m_fVolumeScale = 1.0f;
    }
    void Shutdown() { StopPlaying(); }
    void Play(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid, Asura_Dialogue_PlaybackObject *pxOwner)
    {
        if (!pxLine)
            return;
        m_pxOwner = pxOwner;
        m_uCurrentSpeaker = uSpeakerGuid;
        m_pxDialogueLine = pxLine;
        m_fVolumeScale = 1.0f;
        CreateSound(*pxLine);
        m_bActive = true;
    }
    void Play(int iPlayableIndex, const Asura_Dialogue_Event *pxEvent, Asura_Dialogue_PlaybackObject *pxOwner);
    bool Update();
private:
    void StartPlaying();
    void StopPlaying();
    void CreateSound(const Asura_Dialogue_Line &xLine);
    bool IsPlaying() const;
    const Asura_Entity_Renderable *FindEntity() const;
    float CalculateSubtitleDuration(const Asura_Dialogue_Line *pxLine, const wchar_t *pwszText);

    const Asura_Dialogue_Event *m_pxEvent;                                              // 0x00
    Asura_Dialogue_PlaybackObject *m_pxOwner;                                           // 0x04
    const Asura_Dialogue_Line *m_pxDialogueLine;                                        // 0x08
    unsigned int m_uCurrentSpeaker;                                                     // 0x0C
    bool m_bActive;                                                                     // 0x10
    float m_fRemainingDelayTime;                                                        // 0x14
    unsigned int m_uCurrentItem;                                                        // 0x18
    unsigned int m_uEndMessageID;                                                       // 0x1C
    int m_iSoundSystemHandle;                                                           // 0x20
    Asura_Dialogue_Controller *m_pxNextController;                                      // 0x24
    float m_fSubtitleTimer;                                                             // 0x28
    float m_fVolumeScale;                                                               // 0x2C
};
typedef char DialogueControllerSize[sizeof(Asura_Dialogue_Controller) == 0x30 ? 1 : -1];

#endif
