// Dialogue system. Events and lines play on two playback objects tracked by handle; the current line shows as a
// subtitle (split lines revealed a row at a time as it plays). Messages: 74 / 75 play a line without / with the
// sender as speaker, 80 clears the current line, 129 triggers a dialogue event.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Dialogue_System.h"
#include "Asura_Dialogue.h"
#include "Asura_Dialogue_Playback.h"
#include "Asura_ServerEntity_DialogueTrigger.h"
#include "Asura_Handle.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Font_System.h"
#include "Asura_Bounding_Rectangle.h"
#include "MSL_wstring.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Message 129's payload (12 bytes), followed by m_uNumMappings character mappings.
class Asura_DialogueTrigger_MessageHeader {
public:
    unsigned int m_uEventID;
    unsigned int m_uNumMappings;
    unsigned short m_usMessageBlock;
};

Asura_Dialogue_PlaybackObject *Asura_Dialogue_System::s_pxPlaybackObjectList;
Asura_Tracking_Handle_List *Asura_Dialogue_System::s_pxPlaybackObjectHandleList;
const Asura_Dialogue_Line *Asura_Dialogue_System::s_pxCurrentDialogueLine;
unsigned int Asura_Dialogue_System::s_uSpeakerGuid = 999;
float Asura_Dialogue_System::s_fSubtitleDuration;
float Asura_Dialogue_System::s_fSubtitleTimer;
int Asura_Dialogue_System::s_iSubtitleLength;
bool Asura_Dialogue_System::s_bSplitSubtitle;
bool Asura_Dialogue_System::s_bPaused;
bool Asura_Dialogue_System::s_bShowSubtitles = true;
void (*Asura_Dialogue_System::s_pfnProjectRenderSubtitles)(const wchar_t *wszText);
void (*Asura_Dialogue_System::s_pfnProjectTriggerAnimation)(unsigned int uSpeaker, unsigned int uAnimation);
void (*Asura_Dialogue_System::s_pfnProjectPostSetCurrentDialogueLine)(const Asura_Dialogue_Line *pxLine,
                                                                       unsigned int uSpeakerGuid);
void (*Asura_Dialogue_System::s_pfnProjectPostRemoveCurrentDialogueLine)(const Asura_Dialogue_Line *pxLine);
Asura_Dialogue_StaticMessage_QueueEntry Asura_Dialogue_System::s_axStaticMessageQueue[8];
unsigned int Asura_Dialogue_System::s_uStaticMessageQueue_FirstEntry;
unsigned int Asura_Dialogue_System::s_uStaticMessageQueue_NumEntries;

// Header inlines defined here, as in Asura_Sound_Event_System.cpp and Asura_Dialogue_Playback.cpp.
inline void Asura_Tracking_Handle_List::Traverse(void (*function)(int))
{
    for (int i = Position - 1; i >= 0; --i)
        function(List[i]);
}

inline bool Asura_Dialogue_Event::CheckPlayProbability() const
{
    if (m_ucPlayProbability == 100)
        return true;
    return Asura_Random::GetInt(1, 100) <= m_ucPlayProbability;
}

inline void Asura_Dialogue_System::TriggerQueuedMessages()
{
    while (s_uStaticMessageQueue_NumEntries) {
        Asura_Dialogue_StaticMessage_QueueEntry &rxEntry = s_axStaticMessageQueue[s_uStaticMessageQueue_FirstEntry];
        if (++s_uStaticMessageQueue_FirstEntry == 8)
            s_uStaticMessageQueue_FirstEntry = 0;
        --s_uStaticMessageQueue_NumEntries;
        rxEntry.m_pxEvent->TriggerMessages(rxEntry.m_uMessageID, rxEntry.m_uSpeakerGuid,
                                           rxEntry.m_usMessageBlockFromInstance, rxEntry.m_uStaticMessageHandler);
    }
}

inline void Asura_Dialogue_System::UpdatePlaybackObject(int iHandle)
{
    Asura_Dialogue_PlaybackObject &rxPlaybackObject = s_pxPlaybackObjectList[iHandle];
    rxPlaybackObject.Update();
    if (!rxPlaybackObject.IsPlaying() && rxPlaybackObject.NoExternalHandle()) {
        rxPlaybackObject.Stop();
        s_pxPlaybackObjectHandleList->ReleaseHandle(iHandle);
    }
}

inline void Asura_Dialogue_System::StopAllWithNoExternalHandleCallback(int iHandle)
{
    Asura_Dialogue_PlaybackObject *pxList = s_pxPlaybackObjectList;
    if (pxList[iHandle].NoExternalHandle() && iHandle != -1) {
        pxList[iHandle].Stop();
        s_pxPlaybackObjectHandleList->ReleaseHandle(iHandle);
    }
}

inline void Asura_Dialogue_System::StopAllCallback(int iHandle)
{
    s_pxPlaybackObjectList[iHandle].Stop();
}

inline void Asura_Dialogue_System::PlayEvent(const Asura_Dialogue_Event *pxEvent,
                                             const Asura_Dialogue_CharacterMappingList *pxMapping, unsigned int uSpeakerGuid,
                                             int *piHandleOut, unsigned short usMessageBlockFromInstance,
                                             unsigned int uInstanceGuid, unsigned int uInstanceHandlerID)
{
    if (!pxEvent || !pxEvent->CheckPlayProbability()) {
        if (piHandleOut)
            *piHandleOut = -1;
        return;
    }
    {
        int iHandle;
        bool bGotHandle = s_pxPlaybackObjectHandleList->GetNewHandle(iHandle);
        if (piHandleOut)
            *piHandleOut = iHandle;
        if (bGotHandle) {
            s_pxPlaybackObjectList[iHandle].Play(pxEvent, pxMapping, uSpeakerGuid, usMessageBlockFromInstance,
                                                 uInstanceGuid, uInstanceHandlerID);
            s_pxPlaybackObjectList[iHandle].SetHasExternalHandle(piHandleOut != 0);
            TriggerQueuedMessages();
        }
    }
}

inline void Asura_Dialogue_System::PlayLine(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid, int *piHandleOut)
{
    if (pxLine) {
        int iHandle;
        bool bGotHandle = s_pxPlaybackObjectHandleList->GetNewHandle(iHandle);
        if (piHandleOut)
            *piHandleOut = iHandle;
        if (bGotHandle) {
            s_pxPlaybackObjectList[iHandle].Play(pxLine, uSpeakerGuid);
            s_pxPlaybackObjectList[iHandle].SetHasExternalHandle(piHandleOut != 0);
            TriggerQueuedMessages();
        }
    }
}

void Asura_Dialogue_System::Initialise()
{
    s_pxPlaybackObjectList = new Asura_Dialogue_PlaybackObject[2];
    s_pxPlaybackObjectHandleList = new Asura_Tracking_Handle_List(2);
}

void Asura_Dialogue_System::Reset()
{
    s_pxPlaybackObjectHandleList->Traverse(StopAllWithNoExternalHandleCallback);
    Asura_Dialogue_Storage::Reset();
    s_uStaticMessageQueue_NumEntries = 0;
}

void Asura_Dialogue_System::Shutdown()
{
    s_pxPlaybackObjectHandleList->Traverse(StopAllWithNoExternalHandleCallback);
    delete[] s_pxPlaybackObjectList;
    s_pxPlaybackObjectList = 0;
    delete s_pxPlaybackObjectHandleList;
    s_pxPlaybackObjectHandleList = 0;
    Asura_Dialogue_Storage::Shutdown();
    s_uStaticMessageQueue_NumEntries = 0;
}

void Asura_Dialogue_System::Update()
{
    if (s_bPaused)
        return;
    s_pxPlaybackObjectHandleList->Traverse(UpdatePlaybackObject);
    TriggerQueuedMessages();
}

Asura_Dialogue_Event *Asura_Dialogue_System::FindEvent(unsigned int uHashID)
{
    return (Asura_Dialogue_Event *)Asura_Dialogue_Storage::s_xHandler.FindEvent(uHashID);
}

void Asura_Dialogue_System::PlayEvent(const Asura_Dialogue_Event *pxEvent, unsigned int uSpeakerGuid, int *piHandleOut)
{
    PlayEvent(pxEvent, 0, uSpeakerGuid, piHandleOut, 0xffff, 999, 0);
}

void Asura_Dialogue_System::Stop(int &iHandleRef)
{
    if (iHandleRef != -1) {
        s_pxPlaybackObjectList[iHandleRef].Stop();
        s_pxPlaybackObjectHandleList->ReleaseHandle(iHandleRef);
        iHandleRef = -1;
    }
}

bool Asura_Dialogue_System::IsPlaying(int iHandle)
{
    return s_pxPlaybackObjectList[iHandle].IsPlaying();
}

void Asura_Dialogue_System::StopAll()
{
    s_pxPlaybackObjectHandleList->Traverse(StopAllCallback);
}

void Asura_Dialogue_System::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_DIALOGUE_TRIGGER: {
        const Asura_DialogueTrigger_MessageHeader *pxData = (const Asura_DialogueTrigger_MessageHeader *)pxMessage->m_pData;
        const Asura_Dialogue_CharacterMapping *pxMapping = (const Asura_Dialogue_CharacterMapping *)(pxData + 1);
        const Asura_Dialogue_Event *pxEvent = Asura_Dialogue_Storage::s_xHandler.FindEvent(pxData->m_uEventID);
        if (pxEvent) {
            Asura_Dialogue_CharacterMappingList xList;
            xList.m_xMappings.SetSize(pxData->m_uNumMappings);
            for (unsigned int i = 0; i < pxData->m_uNumMappings; ++i)
                xList.m_xMappings[i] = pxMapping[i];
            PlayEvent(pxEvent, &xList, 999, 0, pxData->m_usMessageBlock, pxMessage->From, 0);
        }
        break;
    }
    case ASURA_MSG_DIALOGUE_PLAYLINE:
    case ASURA_MSG_DIALOGUE_PLAYLINEONENTITY: {
        const Asura_Dialogue_Line *pxLine = Asura_Dialogue_Storage::s_xHandler.FindLine(*(const unsigned int *)pxMessage->m_pData);
        if (pxLine)
            PlayLine(pxLine, pxMessage->m_usMsgID == ASURA_MSG_DIALOGUE_PLAYLINEONENTITY ? pxMessage->From : 999, 0);
        break;
    }
    case ASURA_MSG_DIALOGUE_CANCELSUBTITLE:
        s_pxCurrentDialogueLine = 0;
        break;
    }
}

void Asura_Dialogue_System::SetCurrentDialogueLine(const Asura_Dialogue_Line *pxLine, unsigned int uSpeakerGuid, float fDuration)
{
    s_pxCurrentDialogueLine = pxLine;
    s_uSpeakerGuid = uSpeakerGuid;
    s_fSubtitleDuration = fDuration;
    s_fSubtitleTimer = 0.0f;
    s_iSubtitleLength = 0;
    s_bSplitSubtitle = false;
    if (pxLine) {
        const wchar_t *wszText = pxLine->m_wszText;
        if (wszText) {
            s_iSubtitleLength = wcslen(wszText);
            s_bSplitSubtitle = wcschr(wszText, L'\n') != 0;
        }
    }
    if (s_pfnProjectPostSetCurrentDialogueLine)
        s_pfnProjectPostSetCurrentDialogueLine(pxLine, uSpeakerGuid);
}

void Asura_Dialogue_System::RemoveCurrentDialogueLine(const Asura_Dialogue_Line *pxLine)
{
    if (pxLine == s_pxCurrentDialogueLine) {
        s_pxCurrentDialogueLine = 0;
        s_uSpeakerGuid = 999;
        if (s_pfnProjectPostRemoveCurrentDialogueLine)
            s_pfnProjectPostRemoveCurrentDialogueLine(pxLine);
    }
}

void Asura_Dialogue_System::RenderSubtitles()
{
    if (!s_pxCurrentDialogueLine || !s_iSubtitleLength)
        return;
    const wchar_t *wszText = s_pxCurrentDialogueLine->m_wszText;
    if (!wszText)
        return;
    s_fSubtitleTimer += Asura_Timers::GetGameTimeSlice();
    if (s_fSubtitleTimer >= s_fSubtitleDuration)
        return;

    if (s_bSplitSubtitle) {
        float fPos = s_fSubtitleTimer * (float)s_iSubtitleLength / s_fSubtitleDuration;
        int iCurrentPos = (int)(fPos > 0.0f ? fPos + 0.5f : fPos - 0.5f);
        if (iCurrentPos >= s_iSubtitleLength)
            return;
        const wchar_t *pwcStart = &wszText[iCurrentPos];
        while (iCurrentPos > 0) {
            if (*pwcStart == L'\n')
                break;
            --pwcStart;
            --iCurrentPos;
        }
        while (*pwcStart == L'\n')
            ++pwcStart;

        wchar_t awcBuffer[256];
        const wchar_t *pwcSource = pwcStart;
        wchar_t *pwcDest = awcBuffer;
        int iPos = 0;
        while (*pwcSource != 0 && *pwcSource != L'\n') {
            if (iPos >= 255)
                break;
            *pwcDest++ = *pwcSource++;
            iPos++;
        }
        *pwcDest = 0;

        if (s_pfnProjectRenderSubtitles) {
            s_pfnProjectRenderSubtitles(awcBuffer);
        } else {
            Asura_Bounding_Rectangle xRect;
            xRect.MinX = 0.06f;
            xRect.MaxX = 0.94f;
            xRect.MinY = 0.0f;
            xRect.MaxY = 0.125f;
            Asura_Font_System::SetFont(0);
            Asura_Font_System::Print(xRect, 0.0f, 0.0f, 0.75f, 0.9f, 0xffffffff, 197, awcBuffer);
        }
    } else {
        if (s_pfnProjectRenderSubtitles) {
            s_pfnProjectRenderSubtitles(wszText);
        } else {
            Asura_Bounding_Rectangle xRect;
            xRect.MinX = 0.06f;
            xRect.MaxX = 0.94f;
            xRect.MinY = 0.0f;
            xRect.MaxY = 0.125f;
            Asura_Font_System::SetFont(0);
            Asura_Font_System::Print(xRect, 0.0f, 0.0f, 0.75f, 0.9f, 0xffffffff, 197, wszText);
        }
    }
}

void Asura_Dialogue_System::TriggerAnimation(unsigned int uSpeaker, unsigned int uAnimation)
{
    if (s_pfnProjectTriggerAnimation)
        s_pfnProjectTriggerAnimation(uSpeaker, uAnimation);
}

void Asura_Dialogue_System::QueueStaticMessage(const Asura_Dialogue_Event *pxEvent, unsigned int uMessageID,
                                               unsigned int uSpeakerGuid, const Asura_Dialogue_PlaybackObject *pxPlaybackObject)
{
    if (!uMessageID)
        return;
    if (s_uStaticMessageQueue_NumEntries >= 8)
        return;
    unsigned int uIndex = (s_uStaticMessageQueue_FirstEntry + s_uStaticMessageQueue_NumEntries++) & 7;
    s_axStaticMessageQueue[uIndex].m_pxEvent = pxEvent;
    s_axStaticMessageQueue[uIndex].m_uMessageID = uMessageID;
    s_axStaticMessageQueue[uIndex].m_uSpeakerGuid = uSpeakerGuid;
    s_axStaticMessageQueue[uIndex].m_usMessageBlockFromInstance = pxPlaybackObject->GetMessageBlockFromInstance();
    s_axStaticMessageQueue[uIndex].m_uStaticMessageHandler = 0;
}
