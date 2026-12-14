#ifndef ASURA_DIALOGUE_SYSTEM_H
#define ASURA_DIALOGUE_SYSTEM_H

// Plays dialogue events and lines through playback objects named by handle; shows subtitles and queues the events'
// static messages.

class Asura_Dialogue_Event;
class Asura_Dialogue_Line;
class Asura_Dialogue_PlaybackObject;
class Asura_Dialogue_CharacterMappingList;
class Asura_Message;
class Asura_Tracking_Handle_List;

// Queued static message of a dialogue event (queue holds eight).
class Asura_Dialogue_StaticMessage_QueueEntry {
public:
    const Asura_Dialogue_Event *m_pxEvent;                           // 0x00
    unsigned int m_uMessageID;                                       // 0x04
    unsigned int m_uSpeakerGuid;                                     // 0x08
    unsigned short m_usMessageBlockFromInstance;                     // 0x0C
    unsigned int m_uStaticMessageHandler;                            // 0x10
};
typedef char AsuraDialogueStaticMessageQueueEntrySize[sizeof(Asura_Dialogue_StaticMessage_QueueEntry) == 20 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Static dialogue service.
//-----------------------------------------------------------------------------
// Playback objects and their handle list, current subtitle line + timer, the project's subtitle and anim hooks, the
// static message queue.
class Asura_Dialogue_System {
public:
    static void RenderSubtitles();
    static void HandleMessage(const Asura_Message *pxMessage);
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Update();
    static Asura_Dialogue_Event *FindEvent(unsigned int uHashID);
    static void PlayEvent(const Asura_Dialogue_Event *pxEvent, unsigned int uSpeakerGuid, int *piHandleOut);
    static void Stop(int &iHandleRef);
    static bool IsPlaying(int iHandle);
    static void StopAll();
    static void QueueStaticMessage(const Asura_Dialogue_Event *pxEvent, unsigned int uMessageID, unsigned int uSpeakerGuid,
                                   const Asura_Dialogue_PlaybackObject *pxPlaybackObject);
    static void TriggerAnimation(unsigned int uSpeaker, unsigned int uAnimation);
    static void SetCurrentDialogueLine(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid, float fDuration);
    static void RemoveCurrentDialogueLine(const Asura_Dialogue_Line *pxLine);
    // Inlined helpers, defined in Asura_Dialogue_System.cpp.
    static inline void PlayEvent(const Asura_Dialogue_Event *pxEvent, const Asura_Dialogue_CharacterMappingList *pxMapping,
                                 unsigned int uSpeakerGuid, int *piHandleOut, unsigned short usMessageBlockFromInstance,
                                 unsigned int uInstanceGuid, unsigned int uInstanceHandlerID);
    static inline void PlayLine(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid, int *piHandleOut);
private:
    static inline void TriggerQueuedMessages();
    static inline void UpdatePlaybackObject(int iHandle);
    static inline void StopAllWithNoExternalHandleCallback(int iHandle);
    static inline void StopAllCallback(int iHandle);

    static Asura_Dialogue_PlaybackObject *s_pxPlaybackObjectList;
    static Asura_Tracking_Handle_List *s_pxPlaybackObjectHandleList;
    static const Asura_Dialogue_Line *s_pxCurrentDialogueLine;
    static unsigned int s_uSpeakerGuid;
    static float s_fSubtitleDuration;
    static float s_fSubtitleTimer;
    static int s_iSubtitleLength;
    static bool s_bSplitSubtitle;
public:
    static bool s_bPaused;
    static bool s_bShowSubtitles;
    static void SetProjectRenderSubtitles(void (*pfnRenderSubtitles)(const wchar_t *wszText))
    {
        s_pfnProjectRenderSubtitles = pfnRenderSubtitles;
    }
private:
    static void (*s_pfnProjectRenderSubtitles)(const wchar_t *wszText);
    static void (*s_pfnProjectTriggerAnimation)(unsigned int uSpeaker, unsigned int uAnimation);
    static void (*s_pfnProjectPostSetCurrentDialogueLine)(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid);
    static void (*s_pfnProjectPostRemoveCurrentDialogueLine)(const Asura_Dialogue_Line *pxLine);
    static Asura_Dialogue_StaticMessage_QueueEntry s_axStaticMessageQueue[8];
    static unsigned int s_uStaticMessageQueue_FirstEntry;
    static unsigned int s_uStaticMessageQueue_NumEntries;
};

#endif
