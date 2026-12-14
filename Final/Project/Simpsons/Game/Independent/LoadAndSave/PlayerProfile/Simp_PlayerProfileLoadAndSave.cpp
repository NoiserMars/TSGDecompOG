// Player profile save/load. Each operation records its operation state and clears the retry flag. Saves write
// the header and profile chunks into the save block before handing it to the platform half.
#include "Asura_MemoryManagement_System.h"
#include "Simp_PlayerProfileLoadAndSave.h"
#include "Asura_ProtoSaveBlock.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Chunk_Loaders.h"
#include "Simp_Chunk_LoadSave_Header.h"
#include "Simp_Menus.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The last result and the operation flags.
SIMP_LOADSAVE_RESULT Simp_PlayerProfileLoadAndSave::s_eResult;
bool Simp_PlayerProfileLoadAndSave::s_bNeedAutosavePrompt;
LOAD_SAVE_OPERATION_STATE Simp_PlayerProfileLoadAndSave::s_bLoadSaveOperationState;
int Simp_PlayerProfileLoadAndSave::s_iProfileSlotIndex = -1;
unsigned int Simp_PlayerProfileLoadAndSave::s_uReadingProfileNumber;
bool Simp_PlayerProfileLoadAndSave::s_bRetryOperation;

void Simp_PlayerProfileLoadAndSave::Initialise()
{
    Platform_Initialise();
}

void Simp_PlayerProfileLoadAndSave::Shutdown()
{
    Platform_Shutdown();
}

void Simp_PlayerProfileLoadAndSave::Startup(Asura_StaticSaveBlock &xSaveBlock)
{
    s_bLoadSaveOperationState = LSOS_DIRECTORY_COMPLETE;
    Platform_BeginStartup(xSaveBlock);
}

// The save block keeps its contents: the chunks get appended for the platform save, then truncated away again.
void Simp_PlayerProfileLoadAndSave::ManualSave(Asura_StaticSaveBlock &xSaveBlock)
{
    s_bLoadSaveOperationState = LSOS_LOAD_COMPLETE;
    s_bRetryOperation = false;
    unsigned int uSpaceUsed = xSaveBlock.m_uSpaceUsed;
    Asura_Chunk_SaveBlock_Stream xChunkStream(&xSaveBlock);
    Simp_Chunk_LoadSave_Header::WriteToChunkStream(xChunkStream);
    Simp_Chunk_PlayerProfile::WriteToChunkStream(xChunkStream);
    xSaveBlock.AddAsuraTerminator();
    Platform_BeginManualSave(xSaveBlock);
    xSaveBlock.Truncate(uSpaceUsed);
}

// Autosave off -> nothing to do. While the player still has to be asked, the autosave is a manual save.
// NOTE: both branches are written out in full, as the build needs.
void Simp_PlayerProfileLoadAndSave::Autosave(Asura_StaticSaveBlock &xSaveBlock)
{
    if (!Simp_Menus::s_bAutosaveOn)
    {
        s_eResult = SIMP_LOADSAVE_NOTNEEDED;
    }
    else if (s_bNeedAutosavePrompt)
    {
        s_bLoadSaveOperationState = LSOS_LOAD_COMPLETE;
        s_bRetryOperation = false;
        unsigned int uSpaceUsed = xSaveBlock.m_uSpaceUsed;
        Asura_Chunk_SaveBlock_Stream xChunkStream(&xSaveBlock);
        Simp_Chunk_LoadSave_Header::WriteToChunkStream(xChunkStream);
        Simp_Chunk_PlayerProfile::WriteToChunkStream(xChunkStream);
        xSaveBlock.AddAsuraTerminator();
        Platform_BeginManualSave(xSaveBlock);
        xSaveBlock.Truncate(uSpaceUsed);
    }
    else
    {
        s_bLoadSaveOperationState = LSOS_SAVE_COMPLETE;
        s_bRetryOperation = false;
        unsigned int uSpaceUsed = xSaveBlock.m_uSpaceUsed;
        Asura_Chunk_SaveBlock_Stream xChunkStream(&xSaveBlock);
        Simp_Chunk_LoadSave_Header::WriteToChunkStream(xChunkStream);
        Simp_Chunk_PlayerProfile::WriteToChunkStream(xChunkStream);
        xSaveBlock.AddAsuraTerminator();
        Platform_BeginAutosave(xSaveBlock);
        xSaveBlock.Truncate(uSpaceUsed);
    }
}

void Simp_PlayerProfileLoadAndSave::Load(Asura_StaticSaveBlock &xSaveBlock)
{
    s_bLoadSaveOperationState = LSOS_BUSY;
    s_bRetryOperation = false;
    Platform_BeginLoad(xSaveBlock);
}

void Simp_PlayerProfileLoadAndSave::GetDirectory(Asura_StaticSaveBlock &xSaveBlock)
{
    s_bLoadSaveOperationState = LSOS_DELETE_COMPLETE;
    s_bRetryOperation = false;
    Platform_BeginGetDirectory(xSaveBlock);
}

void Simp_PlayerProfileLoadAndSave::Delete()
{
    s_bLoadSaveOperationState = LSOS_FAILED;
    s_bRetryOperation = false;
    Platform_BeginDelete();
}

wchar_t *Simp_PlayerProfileLoadAndSave::GetProfileDateTimeText(unsigned int uProfile)
{
    return Platform_GetProfileDateTimeText(uProfile);
}

wchar_t *Simp_PlayerProfileLoadAndSave::GetProfileName(unsigned int uProfile)
{
    return Platform_GetProfileName(uProfile);
}

wchar_t *Simp_PlayerProfileLoadAndSave::GetProfileDescription(unsigned int uProfile)
{
    return Platform_GetProfileDescription(uProfile);
}

void Simp_PlayerProfileLoadAndSave::SetProfileDateTime(unsigned int uProfile, Asura_Time xTime)
{
    Platform_SetProfileDateTime(uProfile, xTime);
}

void Simp_PlayerProfileLoadAndSave::SetProfileName(unsigned int uProfile, wchar_t *pwcName)
{
    Platform_SetProfileName(uProfile, pwcName);
}

void Simp_PlayerProfileLoadAndSave::SetProfileDescription(unsigned int uProfile, wchar_t *pwcDescription)
{
    Platform_SetProfileDescription(uProfile, pwcDescription);
}
