// Memory card save/load: main and mid-level save blocks, checkpoint saves + teleport back to each player's respawn
// point, save header and player profile chunks, profile names and dates for the menus.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first. It comes
// before the HUD tables of Simp_Platform_HUD_IDs.h, so it's constructed before them.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_LoadAndSave.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Asura_ProtoSaveBlock.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Chunk_LoadSave_Header.h"
#include "Simp_Chunk_PlayerProfile.h"
#include "Simp_Game_Core.h"
#include "Simp_Settings.h"
#include "Simp_Menus.h"
#include "Simp_Player_HUD.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_Respawn.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Teleport_Messages.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_String.h"
#include "MSL_string.h"
#include "Asura_Mem.h"
#include "Asura_Guid.h"

// Save header chunk ID ("lshd", stored byte-reversed like the engine's other chunk IDs).
const int SIMP_CHUNK_LOADSAVE_HEADER = 0x6468736c;

Asura_StaticSaveBlock *Simp_LoadAndSave::s_pxMainSaveBlock;
Asura_StaticSaveBlock *Simp_LoadAndSave::s_pxMidLevelSaveBlock;
bool Simp_LoadAndSave::s_bDoneSave;
bool Simp_LoadAndSave::s_bGameInProgress;
bool Simp_LoadAndSave::s_bHasMidLevelSave;
bool Simp_LoadAndSave::s_bSaveReturnsToCheckpoint;
bool Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint;
bool Simp_LoadAndSave::s_bIsGameLoadedCallback;
char Simp_LoadAndSave::s_szLevelFileName[64];

// The chunks a save block holds after its Asura terminator (profile, then load/save header). Null unless the
// block starts with the chunk-file signature.
static inline const char *FindTrailingChunks(const Asura_ProtoSaveBlock &xSaveBlock)
{
    const char *pcChunkBuffer = xSaveBlock.m_pcStart;
    if (strnicmp(pcChunkBuffer, "Asura   ", 8))
        return 0;
    const Asura_Chunk_Header *pxChunk = (const Asura_Chunk_Header *)(pcChunkBuffer + 8);
    while (pxChunk->ID)
        pxChunk = (const Asura_Chunk_Header *)((const char *)pxChunk + pxChunk->Size);
    return (const char *)(pxChunk + 1);
}

// Reads the save header chunk that follows the block's Asura chunks. False if there isn't one.
inline bool Simp_LoadAndSave::RestoreHeader(Asura_StaticSaveBlock &xSaveBlock)
{
    const char *pcChunkBuffer = FindTrailingChunks(xSaveBlock);
    if (pcChunkBuffer && ((const Asura_Chunk_Header *)pcChunkBuffer)->ID == SIMP_CHUNK_LOADSAVE_HEADER) {
        const Simp_Chunk_LoadSave_Header *pxHeader = (const Simp_Chunk_LoadSave_Header *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Chunk_Header);
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
        pxHeader->ReadFromChunkStream(xStream);
    } else {
        return false;
    }
    return true;
}

void Simp_LoadAndSave::Initialise()
{
    if (!s_pxMainSaveBlock) {
        s_pxMainSaveBlock = new Asura_StaticSaveBlock(0x40000);
        s_pxMainSaveBlock->Clear(true);
        s_pxMainSaveBlock->AddAsuraTerminator();
    }
    if (!s_pxMidLevelSaveBlock) {
        s_pxMidLevelSaveBlock = new Asura_StaticSaveBlock(0x40000);
        s_pxMidLevelSaveBlock->Clear(true);
        s_pxMidLevelSaveBlock->AddAsuraTerminator();
    }

    s_bDoneSave = false;
    s_bHasMidLevelSave = false;
    s_bGameInProgress = false;

    Simp_PlayerProfileLoadAndSave::Initialise();
}

void Simp_LoadAndSave::Shutdown()
{
    Simp_PlayerProfileLoadAndSave::Shutdown();

    if (s_pxMainSaveBlock) {
        delete s_pxMainSaveBlock;
        s_pxMainSaveBlock = 0;
    }
    if (s_pxMidLevelSaveBlock) {
        delete s_pxMidLevelSaveBlock;
        s_pxMidLevelSaveBlock = 0;
    }

    s_bDoneSave = false;
    s_bHasMidLevelSave = false;
}

void Simp_LoadAndSave::DoMemCardStartup()
{
    Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = -1;
    Simp_PlayerProfileLoadAndSave::Startup(*s_pxMidLevelSaveBlock);
}

void Simp_LoadAndSave::DoMemCardSave()
{
    if (Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex == -1)
        Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = 0;
    Simp_PlayerProfileLoadAndSave::ManualSave(*s_pxMidLevelSaveBlock);
    Simp_Menus::s_bForceOptionsAutosave = false;
}

void Simp_LoadAndSave::DoMemCardAutosave()
{
    if (Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex == -1)
        Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = 0;
    Simp_PlayerProfileLoadAndSave::Autosave(*s_pxMidLevelSaveBlock);
    Simp_Menus::s_bForceOptionsAutosave = false;
}

void Simp_LoadAndSave::DoMemCardLoad()
{
    if (Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex == -1)
        Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = 0;
    if (s_pxMidLevelSaveBlock)
        Simp_PlayerProfileLoadAndSave::Load(*s_pxMidLevelSaveBlock);
}

void Simp_LoadAndSave::DoMemCardDelete()
{
    Simp_PlayerProfileLoadAndSave::Delete();
}

void Simp_LoadAndSave::DoMemCardGetDirectory()
{
    if (s_pxMidLevelSaveBlock)
        Simp_PlayerProfileLoadAndSave::GetDirectory(*s_pxMidLevelSaveBlock);
}

void Simp_LoadAndSave::DoSave(bool bCheckpoint, bool bAutosave, bool bForce)
{
    if (!s_pxMainSaveBlock)
        return;
    if (bCheckpoint && Simp_Settings::IsWiiMoment())
        return;

    s_bSaveReturnsToCheckpoint = bAutosave;
    if (!bCheckpoint && !Simp_Settings::IsWiiMoment() && !Simp_Menus::s_bReplayingEpisode)
        strcpy(s_szLevelFileName, Simp_Settings::s_acLevelName);

    Simp_Game_Core::SaveToBlock(bCheckpoint ? s_pxMidLevelSaveBlock : s_pxMainSaveBlock);

    if (!Simp_Settings::IsWiiMoment() && bForce)
        Simp_Player_HUD::NotifyHUDOfCheckpoint();

    s_bDoneSave = true;

    if (!s_bIsLoadingSavedCheckpoint && !Simp_Settings::IsWiiMoment() && !bCheckpoint) {
        unsigned int uSize = s_pxMainSaveBlock->m_uSpaceUsed;
        s_pxMidLevelSaveBlock->Clear(false);
        memcpy(s_pxMidLevelSaveBlock->GetAccessPointer(uSize), s_pxMainSaveBlock->m_pcStart, uSize);
        s_bHasMidLevelSave = true;
    }
}

void Simp_LoadAndSave::DoLoad(bool bCheckpoint)
{
    if (!s_pxMainSaveBlock)
        return;
    if (bCheckpoint && Simp_Settings::IsWiiMoment())
        return;

    Simp_Game_Core::ResetForceEnableControls();

    bool bUseMidLevelSave = bCheckpoint && s_bHasMidLevelSave;
    Asura_StaticSaveBlock *pxSaveBlock = bUseMidLevelSave ? s_pxMidLevelSaveBlock : s_pxMainSaveBlock;
    if (s_bSaveReturnsToCheckpoint)
        DoCheckpointLoad(*pxSaveBlock);
    else
        DoNonCheckpointLoad(*pxSaveBlock);
}

void Simp_LoadAndSave::DoRestoreCheckpoint()
{
    if (s_bHasMidLevelSave && s_bIsLoadingSavedCheckpoint && !Simp_Settings::IsWiiMoment()) {
        Simp_Game_Core::SetLoadingCheckpointData(true);
        Asura_StaticSaveBlock *pxSaveBlock = s_pxMidLevelSaveBlock;
        if (s_bSaveReturnsToCheckpoint)
            DoCheckpointLoad(*pxSaveBlock);
        else
            DoNonCheckpointLoad(*pxSaveBlock);
        Simp_Game_Core::SetLoadingCheckpointData(false);
    }
    s_bIsLoadingSavedCheckpoint = false;
}

bool Simp_LoadAndSave::GameLoadedCallback(Asura_StaticSaveBlock &xSaveBlock)
{
    s_bIsGameLoadedCallback = true;
    if (RestoreHeader(xSaveBlock)) {
        s_bGameInProgress = true;
        DoNonCheckpointLoad(xSaveBlock);
        s_bIsGameLoadedCallback = false;
        s_bHasMidLevelSave = true;
        xSaveBlock.Truncate(FindTrailingChunks(xSaveBlock) - xSaveBlock.m_pcStart);
        return true;
    }
    s_bIsGameLoadedCallback = false;
    return false;
}

bool Simp_LoadAndSave::RestoreCurrentHeader()
{
    if (s_bHasMidLevelSave)
        return RestoreHeader(*s_pxMidLevelSaveBlock);
    return false;
}

// Teleports every player to its respawn point once the level state has loaded.
void Simp_LoadAndSave::DoCheckpointLoad(const Asura_ProtoSaveBlock &xSaveBlock)
{
    bool bSuccess = Simp_Game_Core::LoadFromBlock(&xSaveBlock);
    if (bSuccess) {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done(); xIt.Next()) {
            Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer) {
                Simp_ServerEntity_Respawn *pxRespawn = Simp_ServerEntity_Respawn::FindEntity(pxPlayer->m_uRespawnGuid);
                if (pxRespawn) {
                    Asura_Message *pxTeleportMsg = Asura_Network::CreateMessage(ASURA_MSGID_TELEPORT, sizeof(Asura_Message_Teleport), 0, 0);
                    if (pxTeleportMsg) {
                        void *pvData = pxTeleportMsg->GetData();
                        if (pvData) {
                            ((Asura_Message_Teleport *)pvData)->SetOrientation(pxRespawn->GetOrientation());
                            ((Asura_Message_Teleport *)pvData)->SetPosition(pxRespawn->GetPosition());
                        }
                        pxTeleportMsg->From = ASURA_GUID_SERVER;
                        pxTeleportMsg->To = pxPlayer->Guid;
                        Asura_Network::Send(pxTeleportMsg, true, true);
                    }
                }
            }
        }
    }
}

void Simp_LoadAndSave::DoNonCheckpointLoad(const Asura_ProtoSaveBlock &xSaveBlock)
{
    const char *pcChunkBuffer = FindTrailingChunks(xSaveBlock);
    const Asura_Chunk_Header *pxChunk = (const Asura_Chunk_Header *)pcChunkBuffer;
    if (!pcChunkBuffer) {
        return;
    }
    {
        while (pxChunk->ID) {
            pcChunkBuffer = (const char *)(pxChunk + 1);
            switch (pxChunk->ID) {
            case SIMP_CHUNK_PLAYERPROFILE: {
                Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
                ((const Simp_Chunk_PlayerProfile *)pxChunk)->ReadFromChunkStream(xStream);
                break;
            }
            case SIMP_CHUNK_LOADSAVE_HEADER: {
                Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
                ((const Simp_Chunk_LoadSave_Header *)pxChunk)->ReadFromChunkStream(xStream);
                break;
            }
            }
            pcChunkBuffer = (const char *)pxChunk + pxChunk->Size;
            pxChunk = (const Asura_Chunk_Header *)pcChunkBuffer;
        }
    }
}

bool Simp_LoadAndSave::LoadDataValidationFunction(const void *pData, unsigned int uSize, unsigned int uVersion)
{
    return true;
}

wchar_t *Simp_LoadAndSave::GetProfileDateTimeText(unsigned int uProfile)
{
    return Simp_PlayerProfileLoadAndSave::GetProfileDateTimeText(uProfile);
}

wchar_t *Simp_LoadAndSave::GetProfileName(unsigned int uProfile)
{
    return Simp_PlayerProfileLoadAndSave::GetProfileName(uProfile);
}

wchar_t *Simp_LoadAndSave::GetProfileDescription(unsigned int uProfile)
{
    return Simp_PlayerProfileLoadAndSave::GetProfileDescription(uProfile);
}

void Simp_LoadAndSave::SetProfileDateTime(unsigned int uProfile, Asura_Time xTime)
{
    Simp_PlayerProfileLoadAndSave::SetProfileDateTime(uProfile, xTime);
}

void Simp_LoadAndSave::SetProfileName(unsigned int uProfile, wchar_t *pwcName)
{
    Simp_PlayerProfileLoadAndSave::SetProfileName(uProfile, pwcName);
}

void Simp_LoadAndSave::SetProfileDescription(unsigned int uProfile, wchar_t *pwcDescription)
{
    Simp_PlayerProfileLoadAndSave::SetProfileDescription(uProfile, pwcDescription);
}

void Simp_LoadAndSave::SetLevelFileName(const char *pcFileName)
{
    strcpy(s_szLevelFileName, pcFileName);
}

bool Simp_LoadAndSave::IsBusy()
{
    return Simp_PlayerProfileLoadAndSave::s_eResult == SIMP_LOADSAVE_IN_PROGRESS ||
           Simp_PlayerProfileLoadAndSave::s_bRetryOperation;
}

LOAD_SAVE_OPERATION_STATE Simp_LoadAndSave::GetLoadSaveOperationState()
{
    return Simp_PlayerProfileLoadAndSave::s_bLoadSaveOperationState;
}

// The checkpoint save no longer applies, so the level file name goes back to the episode's file.
void Simp_LoadAndSave::InvalidateCheckpointSave()
{
    int iEpisode = Simp_Menus::FindEpisodeIndexFromName(s_szLevelFileName);
    if (iEpisode != -1) {
        Asura_String xFilename;
        Simp_Menus::GetLevelFilenameFromNumber(iEpisode, xFilename);
        strcpy(s_szLevelFileName, xFilename.Buffer);
    }
    s_bHasMidLevelSave = false;
    s_bSaveReturnsToCheckpoint = false;
}
