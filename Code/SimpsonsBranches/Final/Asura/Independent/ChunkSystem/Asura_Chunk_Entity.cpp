// Entity chunks. An entity chunk creates its server entity (unless client-only, or a live entity with that guid
// refuses to be overwritten), then its client entity (unless server-only); the game's own classes are tried first.
// Also the static message chunks (the level's message sets) and the in-game chunk that saves / restores the
// delayed-message queue.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Chunk_Entity.h"
#include "Asura_Chunk_StaticMessages.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Entity_System.h"
#include "Asura_CombinedList.h"
#include "Asura_Network.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Mem.h"
#include "Asura_StaticMessage.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_ServerEntity_TimeTrigger.h"
#include "Asura_ServerEntity_TimelineTrigger.h"
#include "Asura_ServerEntity_CutsceneController.h"
#include "Asura_ServerEntity_SplitterBlock.h"
#include "Asura_ServerEntity_CountedTrigger.h"
#include "Asura_ServerEntity_SoundController.h"
#include "Asura_ServerEntity_MusicTrigger.h"
#include "Asura_ServerEntity_MetaMusicTrigger.h"
#include "Asura_ServerEntity_FMVTrigger.h"
#include "Asura_ServerEntity_Template.h"
#include "Asura_ServerEntity_LookAtTrigger.h"
#include "Asura_ServerEntity_ClockTrigger.h"
#include "Asura_ServerEntity_PFX_Effect.h"
#include "Asura_ServerEntity_LogicTrigger.h"
#include "Asura_ServerEntity_ClientVolumeTrigger.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Asura_ServerEntity_EnvTextureAnimControl.h"
#include "Asura_ServerEntity_ProxyTrigger.h"
#include "Asura_ServerEntity_Node.h"
#include "Asura_ServerNode_OrientedNode.h"
#include "Asura_ServerNode_Spline.h"
#include "Asura_ServerNode_LiftNode.h"
#include "Asura_ServerNode_LiftSpline.h"
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_ServerNode_Coverpoint.h"
#include "Asura_ServerNode_GuardZone.h"
#include "Asura_ServerNode_GamesceneAttractor.h"
#include "Asura_ServerNode_GamesceneSpline.h"
#include "Asura_ServerEntity_DialogueTrigger.h"
#include "Asura_ServerEntity_Teleporter.h"
#include "Asura_ServerEntity_TeleportDestination.h"
#include "Asura_ServerEntity_ForceField_Conveyor.h"
#include "Asura_ServerEntity_AttractorController.h"
#include "Asura_ServerEntity_ConsoleVar.h"
#include "Asura_ServerEntity_StreamingBackgroundSoundController.h"
#include "Asura_ClientEntity_SoundController.h"
#include "Asura_ClientEntity_LookAtTrigger.h"
#include "Asura_ClientEntity_PFX_Effect.h"
#include "Asura_ClientEntity_ClientVolumeTrigger.h"
#include "Asura_ClientEntity_StartPoint.h"
#include "Asura_ClientEntity_ConsoleVar.h"

// Header inlines of the entity classes, defined here.
inline bool Asura_Entity::AllowOverwriteOnLoad() const { return false; }
inline bool Asura_Entity_Server::CanBeSavedToChunk() const { return false; }
inline bool Asura_Entity_Server::IsFilledFromChunkBuffer() const { return true; }
inline bool Asura_Entity_Server::IsChunkBufferServerOnly() const { return false; }

// Allocates iCount elements, or stores 0 for none.
template <class T> static inline void NewArray(T *&rpxArray, int iCount)
{
    if (!iCount)
        rpxArray = 0;
    else
        rpxArray = new T[iCount];
}

// Creates the entities a chunk describes.
bool Asura_Chunk_Entity::Process(const char *pcChunkBuffer) const
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    const char *pcChunkBufferStart = pcChunkBuffer;

    unsigned int uGuid = Guid;

    if (uGuid >= 200000)
        Asura_Entity_System::RegisterGameCreatedGuid(uGuid);

    if (Asura_Network::s_pfnProject_ServerMessageHandler && !(Flags & ChunkFlag_ClientOnly)) {
        bool bParseChunk = true;

        Asura_Entity_Server *pxEntity = Asura_Entity_Server::FindEntity(uGuid);
        if (pxEntity) {
            if (pxEntity->AllowOverwriteOnLoad()) {
                if (Classification != pxEntity->GetClassification())
                    bParseChunk = false;
            } else {
                bParseChunk = false;
            }
        }

        if (bParseChunk) {
            if (!Project_Process(pcChunkBuffer)) {
                switch (Classification) {
                case AsuraEntityClass_TimeTrigger:
                    new Asura_ServerEntity_TimeTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_TimelineTrigger:
                    new Asura_ServerEntity_TimelineTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_CutsceneController:
                    new Asura_ServerEntity_CutsceneController(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_SplitterBlock:
                    new Asura_ServerEntity_SplitterBlock(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_CountedTrigger:
                    new Asura_ServerEntity_CountedTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_SoundController:
                    new Asura_ServerEntity_SoundController(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_MusicTrigger:
                    new Asura_ServerEntity_MusicTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_MetaMusicTrigger:
                    new Asura_ServerEntity_MetaMusicTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_FMVTrigger:
                    new Asura_ServerEntity_FMVTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_Template:
                    new Asura_ServerEntity_Template(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_LookAtTrigger:
                    new Asura_ServerEntity_LookAtTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_ClockTrigger:
                    new Asura_ServerEntity_ClockTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_PFX_Effect:
                    new Asura_ServerEntity_PFX_Effect(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_LogicTrigger:
                    Asura_ServerEntity_LogicTrigger::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_ClientVolumeTrigger:
                    new Asura_ServerEntity_ClientVolumeTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_StartPoint:
                    Asura_ServerEntity_StartPoint::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_EnvTextureAnimControl:
                    Asura_ServerEntity_EnvTextureAnimControl::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_ProxyTrigger:
                    Asura_ServerEntity_ProxyTrigger::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_Node:
                    Asura_ServerEntity_Node::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_OrientedNode:
                    Asura_ServerNode_OrientedNode::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_Spline:
                    Asura_ServerNode_Spline::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_LiftNode:
                    Asura_ServerNode_LiftNode::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_LiftSpline:
                    Asura_ServerNode_LiftSpline::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_GamesceneNode:
                    Asura_ServerNode_GamesceneNode::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_CoverpointNode:
                    Asura_ServerNode_Coverpoint::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_GuardZone:
                    Asura_ServerNode_GuardZone::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_AttractorNode:
                    Asura_ServerNode_GamesceneAttractor::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_GamesceneSpline:
                    Asura_ServerNode_GamesceneSpline::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_DialogueTrigger:
                    Asura_ServerEntity_DialogueTrigger::CreateFromChunkBuffer(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_Teleporter: {
                    Asura_Entity_Server *pxServerEntity = Asura_ServerEntity_Teleporter::Create(Guid);
                    pxServerEntity->ReadFromChunkStream(xStream);
                    break;
                }
                case AsuraEntityClass_TeleportDestination: {
                    Asura_Entity_Server *pxServerEntity = Asura_ServerEntity_TeleportDestination::Create(Guid);
                    pxServerEntity->ReadFromChunkStream(xStream);
                    break;
                }
                case AsuraEntityClass_ForceField_Conveyor:
                    Asura_ServerEntity_ForceField_Conveyor::Create(Guid, xStream);
                    break;
                case AsuraEntityClass_AttractorController:
                    Asura_ServerEntity_AttractorController::Create(Guid, xStream);
                    break;
                case AsuraEntityClass_ConsoleVar: {
                    Asura_ServerEntity_ConsoleVar *pxConsoleVar = new Asura_ServerEntity_ConsoleVar(Guid);
                    pxConsoleVar->ReadFromChunkStream(xStream);
                    break;
                }
                case AsuraEntityClass_StreamingBackgroundSoundController:
                    Asura_ServerEntity_StreamingBackgroundSoundController::Create(Guid, xStream);
                    break;
                }
            }
        }
    }

    if (Classification == AsuraEntityClass_Glass && !Asura_Network::s_pfnProject_ServerMessageHandler)
        Project_Process(pcChunkBuffer);

    pcChunkBuffer = pcChunkBufferStart;
    if (Asura_Network::s_pfnProject_ClientMessageHandler && !(Flags & ChunkFlag_ServerOnly)) {
        bool bParseChunk = true;

        Asura_Entity_Client *pxClientEntity = Asura_Entity_Client::FindEntity(uGuid);
        if (pxClientEntity) {
            if (pxClientEntity->AllowOverwriteOnLoad()) {
                if (Classification != pxClientEntity->GetClassification())
                    bParseChunk = false;
            } else {
                bParseChunk = false;
            }
        }

        if (bParseChunk) {
            if (!Project_ProcessClientEntities(pcChunkBuffer)) {
                switch (Classification) {
                case AsuraEntityClass_SoundController:
                    Asura_Entity_System::SetNextClientGuid(uGuid);
                    new Asura_ClientEntity_SoundController(pcChunkBuffer);
                    break;
                case AsuraEntityClass_LookAtTrigger:
                    Asura_ClientEntity_LookAtTrigger::Create(uGuid);
                    break;
                case AsuraEntityClass_PFX_Effect:
                    Asura_Entity_System::SetNextClientGuid(uGuid);
                    new Asura_ClientEntity_PFX_Effect(pcChunkBuffer);
                    break;
                case AsuraEntityClass_ClientVolumeTrigger:
                    new Asura_ClientEntity_ClientVolumeTrigger(uGuid, pcChunkBuffer);
                    break;
                case AsuraEntityClass_StartPoint: {
                    Asura_Chunk_ChunkBuffer_Stream xClientStream(pcChunkBuffer);
                    Asura_ClientEntity_StartPoint::Create(uGuid, xClientStream);
                    break;
                }
                case AsuraEntityClass_ConsoleVar: {
                    Asura_Chunk_ChunkBuffer_Stream xClientStream(pcChunkBuffer);
                    Asura_ClientEntity_ConsoleVar::Create(uGuid, xClientStream);
                    break;
                }
                }
            }
        }
    }

    return true;
}

bool Asura_Chunk_Entity::Process(int iFileHandle) const
{
    int iBytesRemaining = Size - sizeof(Asura_Chunk_Entity);
    char *pcTempChunkBfr = Asura_ChunkLoading_System::Platform_GetTempChunkMemory(iBytesRemaining);

    Asura_FileAccess::ReadData(iFileHandle, pcTempChunkBfr, iBytesRemaining, false);
    Process(pcTempChunkBfr);

    Asura_ChunkLoading_System::Platform_ReturnTempChunkMemory(pcTempChunkBfr);

    return true;
}

// Writes an entity's chunk into a save block.
void Asura_Chunk_Entity::Create(Asura_Entity_Server *entity, Asura_ProtoSaveBlock &saveBlock)
{
    if (!entity->CanBeSavedToChunk())
        return;

    if (entity->IsFilledFromChunkBuffer()) {
        int chunkSize = entity->GetChunkBufferSize();
        if (!chunkSize)
            return;

        Asura_Chunk_Entity *chunk =
            (Asura_Chunk_Entity *)saveBlock.GetAccessPointer(chunkSize + sizeof(Asura_Chunk_Entity));
        if (!chunk)
            return;

        memset(chunk, 0, sizeof(Asura_Chunk_Entity));
        chunk->ID = 'ITNE';
        // NOTE: size worked out again here, as a signed sum.
        chunk->Size = chunkSize + (int)sizeof(Asura_Chunk_Entity);
        chunk->Version = CURRENT_CHUNK_VERSION;
        chunk->Flags = 0;
        if (entity->IsChunkBufferServerOnly())
            chunk->Flags |= ChunkFlag_ServerOnly;
        chunk->Guid = entity->Guid;
        chunk->Classification = entity->Classification;

        char *chunkBuffer = (char *)(chunk + 1);
        entity->FillInChunkBuffer(chunkBuffer);
    } else {
        Asura_Chunk_SaveBlock_Stream xStream(&saveBlock);
        unsigned int uChunkFlags = 0;
        if (entity->IsChunkBufferServerOnly())
            uChunkFlags |= ChunkFlag_ServerOnly;

        xStream.WriteChunk_Start('ITNE', CURRENT_CHUNK_VERSION, uChunkFlags);
        xStream << entity->Guid;
        xStream << entity->Classification;
        xStream.WritePadding((4 - xStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);

        entity->WriteToChunkStream(xStream);

        xStream.WriteChunk_End();
    }
}

bool Asura_Chunk_Entity_ToolsData::Process(int) const
{
    return false;
}

// Reads the level's static message sets.
bool Asura_Chunk_StaticMessages::Process(int iFileHandle)
{
    int iMaskedVersion = Version & 0xffff;

    int iMessageSet = 0;
    if (iMaskedVersion >= 2) {
        Asura_FileAccess::ReadData(iFileHandle, &iMessageSet, sizeof(int), false);
        if (iMessageSet >= ASURA_STATICMESSAGE_NUMSETS)
            return false;
    }

    bool bHasToolsData = Flags & ChunkFlag_HasToolsData;

    Asura_StaticMessageSet *xSet = &Asura_StaticMessage_System::s_xHandler.m_xMessageSet[iMessageSet];

    xSet->SetupStorageSpace(NumberOfMessageBlocks);
    if (NumberOfMessageBlocks) {
        Asura_FileAccess::ReadData(iFileHandle, xSet->m_pucNumberOfMessagesInBlock, NumberOfMessageBlocks, false);
        if (Version >= 0x10000)
            Asura_FileAccess::SkipData(iFileHandle, (4 - NumberOfMessageBlocks) & 3);
    }

    if (iMaskedVersion == 0) {
        for (int i = 0; i < xSet->m_usNumberOfMessageBlocks; i++) {
            if (xSet->m_pucNumberOfMessagesInBlock[i]) {
                Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
                NewArray(xSet->m_ppxMessagesInBlock[i], xSet->m_pucNumberOfMessagesInBlock[i]);
                Asura_ResourceAllocator::PopResource();

                Asura_StaticMessage *pxMessage = xSet->m_ppxMessagesInBlock[i];
                for (int j = 0; j < xSet->m_pucNumberOfMessagesInBlock[i]; j++, pxMessage++) {
                    pxMessage->m_usMsgID = 0; pxMessage->m_usDataSize = 0; pxMessage->m_uSendTo = 0; pxMessage->m_pData = 0; pxMessage->m_fDelay = 0.0f; pxMessage->m_fProbability = 1.0f; pxMessage->m_uFlags = 0;
                    Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_usMsgID, sizeof(unsigned short), false);
                    unsigned short temp;
                    Asura_FileAccess::ReadData(iFileHandle, &temp, sizeof(unsigned short), false);
                    Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_uSendTo, sizeof(unsigned int), false);
                }
            } else {
                xSet->m_ppxMessagesInBlock[i] = 0;
            }
        }
    } else {
        for (int i = 0; i < xSet->m_usNumberOfMessageBlocks; i++) {
            if (xSet->m_pucNumberOfMessagesInBlock[i]) {
                Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
                NewArray(xSet->m_ppxMessagesInBlock[i], xSet->m_pucNumberOfMessagesInBlock[i]);

                Asura_StaticMessage *pxMessage = xSet->m_ppxMessagesInBlock[i];
                for (int j = 0; j < xSet->m_pucNumberOfMessagesInBlock[i]; j++, pxMessage++) {
                    Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_usMsgID, sizeof(unsigned short), false);
                    Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_usDataSize, sizeof(unsigned short), false);
                    Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_uSendTo, sizeof(unsigned int), false);

                    if (iMaskedVersion >= 3)
                        Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_fDelay, sizeof(float), false);

                    if (iMaskedVersion >= 5)
                        Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_fProbability, sizeof(float), false);

                    if (iMaskedVersion >= 6)
                        Asura_FileAccess::ReadData(iFileHandle, &pxMessage->m_uFlags, sizeof(unsigned int), false);

                    if (bHasToolsData && iMaskedVersion >= 4)
                        Asura_FileAccess::SkipData(iFileHandle, 4);

                    if (pxMessage->m_usDataSize) {
                        unsigned int uSizeInChunk = (pxMessage->m_usDataSize + 3) & ~3;
                        Asura_ResourceAllocator::AllocateMemoryBlock<void>(pxMessage->m_pData, uSizeInChunk, 1,
                                                                           (ASURA_ALIGN_ID)4);
                        Asura_FileAccess::ReadData(iFileHandle, pxMessage->m_pData, uSizeInChunk, false);
                    } else {
                        pxMessage->m_pData = 0;
                    }
                }

                Asura_ResourceAllocator::PopResource();
            } else {
                xSet->m_ppxMessagesInBlock[i] = 0;
            }
        }
    }

    return true;
}

void Asura_Chunk_StaticMessages::ReadSingleMessageFromChunkStream(int iVersion, Asura_Chunk_Stream &xStream,
                                                                  Asura_StaticMessage *pxMessage, bool bHasToolsData)
{
    xStream >> pxMessage->m_usMsgID;
    xStream >> pxMessage->m_usDataSize;
    xStream >> pxMessage->m_uSendTo;
    xStream >> pxMessage->m_fDelay;
    xStream >> pxMessage->m_fProbability;

    if (iVersion >= 6)
        xStream >> pxMessage->m_uFlags;

    if (bHasToolsData)
        xStream.Skip(4);

    if (pxMessage->m_usDataSize) {
        unsigned int uSizeInChunk = (pxMessage->m_usDataSize + 3) & ~3;
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_STATIC_MESSAGE);
        Asura_ResourceAllocator::AllocateMemoryBlock<void>(pxMessage->m_pData, uSizeInChunk, 1, (ASURA_ALIGN_ID)4);
        Asura_ResourceAllocator::PopResource();
        xStream.Read(uSizeInChunk, pxMessage->m_pData);
    } else {
        pxMessage->m_pData = 0;
    }
}

// Reads the delayed-message queue's waiting messages from a save. Create writes the waiting messages, then the ones
// being sent.
inline bool Asura_Chunk_StaticMessages_InGame::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 1)
        return false;

    xStream >> Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessages;
    Asura_DelayedStaticMessage *pxDelayedMessage = Asura_StaticMessage_System::s_xHandler.m_xDelayedMessages;
    for (int i = 0; i < Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessages; i++, pxDelayedMessage++) {
        xStream >> pxDelayedMessage->m_usBlockID;
        xStream >> pxDelayedMessage->m_usMessageIndex;
        xStream >> pxDelayedMessage->m_fDelay;
        xStream >> pxDelayedMessage->m_uFromGuid;
    }
    return true;
}

bool Asura_Chunk_StaticMessages_InGame::Process(const char *pcChunkBuffer) const
{
    Asura_Chunk_Memory_Stream xStream((const unsigned char *)pcChunkBuffer, Size - 4);
    return Process(xStream);
}

void Asura_Chunk_StaticMessages_InGame::Create(Asura_Chunk_Stream &xStream)
{
    if (Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessages == 0 &&
        Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessagesBeingSent == 0)
        return;

    xStream.WriteChunk_Start('MGMS', 1, 0);

    xStream << Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessages +
                   Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessagesBeingSent;

    const Asura_DelayedStaticMessage *pxDelayedMessage = Asura_StaticMessage_System::s_xHandler.m_xDelayedMessages;
    for (int i = 0; i < Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessages; i++, pxDelayedMessage++) {
        xStream << pxDelayedMessage->m_usBlockID;
        xStream << pxDelayedMessage->m_usMessageIndex;
        xStream << pxDelayedMessage->m_fDelay;
        xStream << pxDelayedMessage->m_uFromGuid;
    }

    pxDelayedMessage = &Asura_StaticMessage_System::s_xHandler.m_xDelayedMessages[99];
    for (int i = 0; i < Asura_StaticMessage_System::s_xHandler.m_iNumDelayedMessagesBeingSent; i++, pxDelayedMessage--) {
        xStream << pxDelayedMessage->m_usBlockID;
        xStream << pxDelayedMessage->m_usMessageIndex;
        xStream << pxDelayedMessage->m_fDelay;
        xStream << pxDelayedMessage->m_uFromGuid;
    }

    xStream.WriteChunk_End();
}

void Asura_Chunk_StaticMessages_InGame::Create(Asura_ProtoSaveBlock &xSaveBlock)
{
    Asura_Chunk_SaveBlock_Stream xStream(&xSaveBlock);
    Create(xStream);
}
