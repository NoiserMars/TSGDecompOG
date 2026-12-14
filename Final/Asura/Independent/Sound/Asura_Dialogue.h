#ifndef ASURA_DIALOGUE_H
#define ASURA_DIALOGUE_H

// Dialogue lines, line templates and events, plus the storage that finds them by hash. An event is a group of lines
// and other events played in order, one by one or at random.
#include "Asura_TemplateHashTree.h"
#include "Asura_HeapArray.h"
#include "Asura_StaticMessageBlock.h"
class Asura_PrimeSearch;
class Asura_Chunk_Dialogue_Event;
class Asura_Chunk_Dialogue_Line;
class Asura_Chunk_Dialogue_Line_Template;
class Asura_Chunk_Dialogue_InGame;
// How an event chooses what to play next.
enum ASURA_DIALOGUE_PLAYBACK_TYPE {
    ASURA_DPT_ALLSEQUENTIAL, ASURA_DPT_ONEBYONE, ASURA_DPT_RANDOM, ASURA_DPT_CDPLAYERRANDOM
};
// Anything the dialogue system can play (line or event).
class Asura_Dialogue_Playable {
public:
    inline Asura_Dialogue_Playable(const char *pcName);
    virtual ~Asura_Dialogue_Playable();
    virtual bool IsLine() const = 0;
    bool IsEvent() const { return !IsLine(); }
    unsigned int GetHashID() const { return m_uHashID; }
    bool m_bPermanent;                           // 0x04
protected:
    unsigned int m_uHashID;                      // 0x08
};
// What a playable is.
enum ASURA_DIALOGUE_PLAYABLE_TYPE {
    ASURA_DIALOGUE_PLAYABLE_LINE, ASURA_DIALOGUE_PLAYABLE_EVENT
};
// Playable reference: type + hash.
class Asura_Dialogue_PlayableID {
public:
    ASURA_DIALOGUE_PLAYABLE_TYPE m_eType;        // 0x00
    unsigned int m_uHashID;                      // 0x04
};
// Message sent by an event: hash and the block of stored messages.
class Asura_Dialogue_Message {
public:
    Asura_Dialogue_Message() {}
    unsigned int m_uHashID;                      // 0x00
    Asura_StaticMessageBlock m_xMessageBlock;    // 0x04
};
typedef char DialogueMessageSize[sizeof(Asura_Dialogue_Message) == 12 ? 1 : -1];
// Dialogue event. List of playables with delays and weights, messages sent on start and end, replay delay, play
// probability, priority.
class Asura_Dialogue_Event : public Asura_Dialogue_Playable {
    friend class Asura_Chunk_Dialogue_Event;
    friend class Asura_Dialogue_Handler;
    friend class Asura_Chunk_Dialogue_InGame;
public:
    Asura_Dialogue_Event(const char *pcName);
    virtual ~Asura_Dialogue_Event();
    virtual bool IsLine() const { return false; }
    int GetPlayableIndex() const;
    const Asura_Dialogue_Playable *GetPlayable(unsigned int uIndex) const;
    // Rolls the event's play probability.
    bool CheckPlayProbability() const;
    // Sends the event's messages.
    void TriggerMessages(unsigned int uMessageID, unsigned int uSpeakerGuid, unsigned short usMessageBlockFromInstance,
                         unsigned int uStaticMessageHandler) const;
    // Stored message with this hash, or 0.
    const Asura_Dialogue_Message *GetMessageFromID(unsigned int uMessageID) const
    {
        if (uMessageID) {
            for (unsigned int u = 0; u < m_xMessageStore.m_uArraySize; u++) {
                if (uMessageID == m_xMessageStore[u]->m_uHashID)
                    return m_xMessageStore[u];
            }
        }
        return 0;
    }
    ASURA_DIALOGUE_PLAYBACK_TYPE m_ePlaybackType;                    // 0x0C
    Asura_HeapArray<const Asura_Dialogue_Playable *> m_xPlayableList; // 0x10
    Asura_HeapArray<float> m_xDelayList;                             // 0x18
private:
    Asura_HeapArray<unsigned char> m_xWeightsList;                   // 0x20
public:
    Asura_HeapArray<unsigned int> m_xStartMessageList;               // 0x28
    Asura_HeapArray<unsigned int> m_xEndMessageList;                 // 0x30
    unsigned int m_uInitialMessage;                                  // 0x38
    unsigned int m_uFinalMessage;                                    // 0x3C
private:
    Asura_HeapArray<Asura_Dialogue_Message *> m_xMessageStore;       // 0x40
    float m_fReplayDelayTime;                                        // 0x48
    unsigned char m_ucPlayProbability;                               // 0x4C
public:
    char m_cPriority;                                                // 0x4D
private:
    bool m_bGlobalEvent;                                             // 0x4E
    mutable unsigned int m_uLastPlayedItem;                                  // 0x50
    Asura_PrimeSearch *m_pxPrimeSearch;                              // 0x54
};
typedef char DialogueEventSize[sizeof(Asura_Dialogue_Event) == 0x58 ? 1 : -1];
typedef char DialogueEventPriority[(unsigned)&((Asura_Dialogue_Event *)0)->m_cPriority == 77 ? 1 : -1];
class Asura_Sound_Mixer_Channel;
// Sound settings shared by a group of lines: gain and range, voice-over and subtitle flags, mixer channel.
class Asura_Dialogue_Line_Template {
    friend class Asura_Chunk_Dialogue_Line_Template;
public:
    Asura_Dialogue_Line_Template(const char *szName);
    inline ~Asura_Dialogue_Line_Template();
    const Asura_Sound_Mixer_Channel *GetMixerChannel() const;
    unsigned int m_uHashID;                                          // 0x00
    float m_fGain;                                                   // 0x04
    float m_fInnerRange;                                             // 0x08
    float m_fOuterRange;                                             // 0x0C
    float m_fMinGain;                                                // 0x10
    bool m_bVoiceover;                                               // 0x14
    bool m_bNoWavForPSP;                                             // 0x15
    bool m_bNoSubtitle;                                              // 0x16
private:
    mutable const Asura_Sound_Mixer_Channel *m_pxMixingChannel;              // 0x18
    mutable unsigned int m_uMixerHash;                                       // 0x1C
public:
    bool m_bPermanent;                                               // 0x20
};
typedef char DialogueLineTemplateSize[sizeof(Asura_Dialogue_Line_Template) == 0x24 ? 1 : -1];
// One spoken line: character, text, template, sound and anim, sound length.
class Asura_Dialogue_Line : public Asura_Dialogue_Playable {
    friend class Asura_Chunk_Dialogue_Line;
public:
    Asura_Dialogue_Line(const char *szName);
    virtual ~Asura_Dialogue_Line();
    virtual bool IsLine() const { return true; }
    int GetSoundID() const;
    unsigned int GetCharacter() const { return m_xCharacterID; }
private:
    unsigned int m_xCharacterID;                                     // 0x0C
public:
    const wchar_t *m_wszText;                                        // 0x10
    const Asura_Dialogue_Line_Template *m_pxTemplate;                // 0x14
private:
    unsigned int m_uSoundHash;                                       // 0x18
public:
    unsigned int m_uAnimation;                                       // 0x1C
    float m_fSoundLength;                                            // 0x20
};
typedef char DialogueLineSize[sizeof(Asura_Dialogue_Line) == 0x24 ? 1 : -1];
// Loaded dialogue events, lines and line templates, in three hash trees.
class Asura_Dialogue_Handler {
    friend class Asura_Chunk_Dialogue_InGame;
    friend class Asura_Dialogue_Storage;
    friend class Asura_Dialogue_Event;
    friend class Asura_Dialogue_Line;
    friend class Asura_Dialogue_Line_Template;
public:
    // Deletes every event, line and line template.
    void Shutdown();
    // Deletes the events, lines and line templates loaded since the reset point.
    void Reset();
    // Marks every loaded event, line and line template permanent, so a reset keeps them.
    void SetResetPoint();
    const Asura_Dialogue_Event *FindEvent(unsigned int uHashID);
    const Asura_Dialogue_Line *FindLine(unsigned int uHashID);
    const Asura_Dialogue_Line_Template *FindLineTemplate(unsigned int uHashID);
    void ResetInGameState();
private:
    // Tree traversal callbacks.
    static void DeleteEvent(unsigned int uHash, Asura_Dialogue_Event **ppxEvent);
    static void DeleteLine(unsigned int uHash, Asura_Dialogue_Line **ppxLine);
    static void DeleteLineTemplate(unsigned int uHash, Asura_Dialogue_Line_Template **ppxTemplate);
    static void DeleteNonPermanentEvent(unsigned int uHash, Asura_Dialogue_Event **ppxEvent);
    static void DeleteNonPermanentLine(unsigned int uHash, Asura_Dialogue_Line **ppxLine);
    static void DeleteNonPermanentLineTemplate(unsigned int uHash, Asura_Dialogue_Line_Template **ppxTemplate);
    static void FlagEventAsPermanent(unsigned int uHash, Asura_Dialogue_Event **ppxEvent);
    static void FlagLineAsPermanent(unsigned int uHash, Asura_Dialogue_Line **ppxLine);
    static void FlagLineTemplateAsPermanent(unsigned int uHash, Asura_Dialogue_Line_Template **ppxTemplate);
    static void ResetInGameStateCallback(unsigned int uHash, Asura_Dialogue_Event **ppxEvent);
    Asura_TemplateHashTree<Asura_Dialogue_Event *> m_xEventTree;                // 0x00
    Asura_TemplateHashTree<Asura_Dialogue_Line *> m_xLineTree;                  // 0x18
    Asura_TemplateHashTree<Asura_Dialogue_Line_Template *> m_xLineTemplateTree; // 0x30
};
typedef char DialogueHandlerSize[sizeof(Asura_Dialogue_Handler) == 72 ? 1 : -1];
//-----------------------------------------------------------------------------
// Purpose: Static dialogue storage and its one handler.
//-----------------------------------------------------------------------------
class Asura_Dialogue_Storage {
public:
    static void Shutdown();
    static void Reset();
    static Asura_Dialogue_Handler s_xHandler;
};

#endif
