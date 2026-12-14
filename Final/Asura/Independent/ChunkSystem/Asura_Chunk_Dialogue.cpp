// Dialogue chunks: the level's dialogue events (playables with delays, weights and messages, plus the stored messages
// they send), lines and line templates, and the in-game chunk that saves / restores the item each one-by-one event
// played last.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Dialogue.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Dialogue.h"
#include "Asura_Hash.h"
#include "Asura_PrimeSearch.h"
#include "Asura_StaticMessageBlock.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Reads a dialogue event.
bool Asura_Chunk_Dialogue_Event::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 4) {
        return false;
    }

    char acName[128];
    xStream.ReadString(acName, 128);

    if (Asura_Dialogue_Storage::s_xHandler.FindEvent(Asura_GetHashID(acName))) {
        return false;
    }

    Asura_Dialogue_Event *pxEvent = new Asura_Dialogue_Event(acName);

    int iTemp;
    xStream >> iTemp;
    pxEvent->m_ePlaybackType = (ASURA_DIALOGUE_PLAYBACK_TYPE)iTemp;
    xStream >> pxEvent->m_fReplayDelayTime;
    xStream >> pxEvent->m_ucPlayProbability;
    xStream >> pxEvent->m_cPriority;
    xStream >> pxEvent->m_bGlobalEvent;

    if (Version >= 1) {
        unsigned int uNumMessages;
        xStream >> uNumMessages;
        pxEvent->m_xMessageStore.SetSize(uNumMessages);
        for (unsigned int i = 0; i < uNumMessages; i++) {
            Asura_Dialogue_Message *pxMessage = new Asura_Dialogue_Message;
            pxEvent->m_xMessageStore[i] = pxMessage;
            xStream >> pxMessage->m_uHashID;
            xStream.ReadString(0);
            pxMessage->m_xMessageBlock.ReadFromChunkStream(xStream);
        }
    }

    if (Version >= 1) {
        xStream >> pxEvent->m_uInitialMessage;
    }
    if (Version >= 4) {
        xStream >> pxEvent->m_uFinalMessage;
    }

    unsigned int uNumPlayable;
    xStream >> uNumPlayable;
    if (uNumPlayable) {
        pxEvent->m_xPlayableList.SetSize(uNumPlayable);
        pxEvent->m_xDelayList.SetSize(uNumPlayable);
        pxEvent->m_xWeightsList.SetSize(uNumPlayable);
        pxEvent->m_xStartMessageList.SetSize(uNumPlayable);
        pxEvent->m_xEndMessageList.SetSize(uNumPlayable);

        unsigned int uIndex = 0;
        for (unsigned int i = 0; i < uNumPlayable; i++) {
            Asura_Dialogue_PlayableID xID;
            xStream >> xID.m_uHashID;
            xStream >> iTemp;
            xID.m_eType = (ASURA_DIALOGUE_PLAYABLE_TYPE)iTemp;

            float fDelay;
            xStream >> fDelay;

            unsigned char ucWeight;
            xStream >> ucWeight;

            unsigned int uStartMessageID = 0;
            unsigned int uEndMessageID = 0;
            if (Version >= 1) {
                xStream >> uStartMessageID;
            }
            if (Version >= 2) {
                xStream >> uEndMessageID;
            }
            if (Version >= 3) {
                xStream.ReadString(0);
            }

            const Asura_Dialogue_Playable *pxPlayable;
            if (xID.m_eType == ASURA_DIALOGUE_PLAYABLE_LINE) {
                pxPlayable = Asura_Dialogue_Storage::s_xHandler.FindLine(xID.m_uHashID);
            } else {
                pxPlayable = Asura_Dialogue_Storage::s_xHandler.FindEvent(xID.m_uHashID);
            }

            if (pxPlayable) {
                pxEvent->m_xPlayableList[uIndex] = pxPlayable;
                pxEvent->m_xDelayList[uIndex] = fDelay;
                pxEvent->m_xWeightsList[uIndex] = ucWeight;
                pxEvent->m_xStartMessageList[uIndex] = uStartMessageID;
                pxEvent->m_xEndMessageList[uIndex] = uEndMessageID;
                uIndex++;
            }
        }
        if (uIndex != uNumPlayable) {
            pxEvent->m_xPlayableList.Shrink(uIndex);
            pxEvent->m_xDelayList.Shrink(uIndex);
            pxEvent->m_xWeightsList.Shrink(uIndex);
            pxEvent->m_xStartMessageList.Shrink(uIndex);
            pxEvent->m_xEndMessageList.Shrink(uIndex);
        }
    }

    xStream.ReadString(0);

    if (pxEvent->m_ePlaybackType == ASURA_DPT_CDPLAYERRANDOM && pxEvent->m_xPlayableList.m_uArraySize) {
        pxEvent->m_pxPrimeSearch = new Asura_PrimeSearch(pxEvent->m_xPlayableList.m_uArraySize);
    }

    return true;
}

bool Asura_Chunk_Dialogue_Event::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    return Process(xStream);
}

// Reads a line template.
bool Asura_Chunk_Dialogue_Line_Template::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 2) {
        return false;
    }

    char acName[128];
    xStream.ReadString(acName, 128);

    if (Asura_Dialogue_Storage::s_xHandler.FindLineTemplate(Asura_GetHashID(acName))) {
        return false;
    }

    Asura_Dialogue_Line_Template *pxTemplate = new Asura_Dialogue_Line_Template(acName);

    char acMixerName[128];
    xStream.ReadString(acMixerName, 128);
    pxTemplate->m_uMixerHash = Asura_GetHashID(acMixerName);

    xStream >> pxTemplate->m_fGain;
    xStream >> pxTemplate->m_fInnerRange;
    xStream >> pxTemplate->m_fOuterRange;
    xStream >> pxTemplate->m_fMinGain;
    xStream >> pxTemplate->m_bVoiceover;
    xStream >> pxTemplate->m_bNoWavForPSP;
    if (Version >= 1) {
        xStream >> pxTemplate->m_bNoSubtitle;
    }

    unsigned short usJunk;
    xStream >> usJunk;
    xStream >> usJunk;

    if (Version >= 2) {
        bool bJunk;
        xStream >> bJunk;
    }

    return true;
}

bool Asura_Chunk_Dialogue_Line_Template::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    return Process(xStream);
}

// Reads a line.
bool Asura_Chunk_Dialogue_Line::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 2) {
        return false;
    }

    char acName[128];
    xStream.ReadString(acName, 128);

    if (Asura_Dialogue_Storage::s_xHandler.FindLine(Asura_GetHashID(acName))) {
        return false;
    }

    Asura_Dialogue_Line *pxLine = new Asura_Dialogue_Line(acName);

    xStream >> pxLine->m_xCharacterID;
    unsigned int uTemplateHash;
    xStream >> uTemplateHash;
    xStream >> pxLine->m_uSoundHash;
    if (Version >= 1) {
        xStream >> pxLine->m_uAnimation;
    }
    if (Version >= 2) {
        xStream >> pxLine->m_fSoundLength;
    }

    pxLine->m_pxTemplate = Asura_Dialogue_Storage::s_xHandler.FindLineTemplate(uTemplateHash);

    int iLength;
    xStream >> iLength;
    wchar_t *pwszText = iLength ? new wchar_t[iLength] : 0;
    for (int i = 0; i < iLength; i++) {
        xStream >> pwszText[i];
    }
    pxLine->m_wszText = pwszText;

    return true;
}

bool Asura_Chunk_Dialogue_Line::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    return Process(xStream);
}

// Restores the item each saved event played last.
bool Asura_Chunk_Dialogue_InGame::Process(const char *pcChunkBuffer) const
{
    unsigned int uLastPlayedItem;
    unsigned int uHash;
    unsigned int uNumEvents;
    unsigned int i;
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_Dialogue_Handler &xHandler = Asura_Dialogue_Storage::s_xHandler;
    if (Version > 0) {
        return false;
    }

    xStream >> uNumEvents;
    for (i = 0; i < uNumEvents; i++) {
        xStream >> uHash;
        xStream >> uLastPlayedItem;
        Asura_Dialogue_Event *pxEvent =
            const_cast<Asura_Dialogue_Event *>(xHandler.FindEvent(uHash));
        if (pxEvent) {
            pxEvent->m_uLastPlayedItem = uLastPlayedItem;
        }
    }
    return true;
}

// Writes the in-game chunk: number of one-by-one events, then each one's hash and last-played item.
void Asura_Chunk_Dialogue_InGame::Create(Asura_Chunk_Stream &xStream)
{
    Asura_TemplateHashTree<Asura_Dialogue_Event *> &xTree = Asura_Dialogue_Storage::s_xHandler.m_xEventTree;
    unsigned int uNumEvents = 0;
    xTree.Traverse(CountEventsToSaveCallback, &uNumEvents);
    if (uNumEvents) {
        xStream.WriteChunk_Start(0x47494C44, 0, 0);
        xStream << uNumEvents;
        xTree.Traverse(SaveEventCallback, &xStream);
        xStream.WriteChunk_End();
    }
}

void Asura_Chunk_Dialogue_InGame::Create(Asura_ProtoSaveBlock *pxSaveBlock)
{
    Asura_Chunk_SaveBlock_Stream xStream(pxSaveBlock);
    Create(xStream);
}

bool Asura_Chunk_Dialogue_InGame::CountEventsToSaveCallback(unsigned int uHash, Asura_Dialogue_Event **ppxEvent,
                                                            void *pCount)
{
    if ((*ppxEvent)->m_ePlaybackType == ASURA_DPT_ONEBYONE) {
        (*(unsigned int *)pCount)++;
    }
    return true;
}

bool Asura_Chunk_Dialogue_InGame::SaveEventCallback(unsigned int uHash, Asura_Dialogue_Event **ppxEvent,
                                                    void *pStream)
{
    if ((*ppxEvent)->m_ePlaybackType == ASURA_DPT_ONEBYONE) {
        Asura_Chunk_Stream *pxStream = (Asura_Chunk_Stream *)pStream;
        *pxStream << (*ppxEvent)->GetHashID();
        *pxStream << (*ppxEvent)->m_uLastPlayedItem;
    }
    return true;
}
