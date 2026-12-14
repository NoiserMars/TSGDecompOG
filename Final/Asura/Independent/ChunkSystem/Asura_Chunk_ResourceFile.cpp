// Resource chunk: names an embedded file and loads it by type. Platform data; texture (added to the current reset
// group, flagged with the chunk's sub type, loaded unless already loaded); sound; sound properties; sound ID mappings;
// or another Asura file (with the current language code and a "BE" extension if the chunk asks for it).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_ResourceFile.h"
#include "Asura_FileAccess.h"
#include "Asura_Texture_Management.h"
#include "Asura_Sound_System.h"
#include "Asura_LocalisedText.h"
#include "Asura_ChunkLoading_System.h"

extern "C" char *strcpy(char *pcDestination, const char *pcSource);
extern "C" char *strrchr(const char *pcString, int iCharacter);
extern "C" unsigned long strlen(const char *pcString);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Sound ID mapping table: each entry points a new sound ID at an existing sound; flags from version 1.
inline bool Asura_Chunk_ResourceFile::LoadSoundMappingsFromResource(int iFileHandle)
{
    int iVersion;
    int iNumberOfMappings;
    Asura_Sound_ID eNewSoundID;
    Asura_Sound_ID eExistingSoundID;
    unsigned int uMappingFlags;
    Asura_FileAccess::ReadData(iFileHandle, &iVersion, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &iNumberOfMappings, 4, false);
    uMappingFlags = 0;
    for (int i = 0; i < iNumberOfMappings; i++) {
        Asura_FileAccess::ReadData(iFileHandle, &eNewSoundID, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &eExistingSoundID, 4, false);
        if (iVersion >= 1)
            Asura_FileAccess::ReadData(iFileHandle, &uMappingFlags, 4, false);
        Asura_Sound_System::LoadSoundIDMapping(eNewSoundID, eExistingSoundID, uMappingFlags);
    }
    return true;
}

// Adds the named texture to the current reset group and the chunk's sub type to its flags; loads it from the file
// unless already loaded (data then skipped).
inline void Asura_Texture_Management::LoadTextureFromResourceFile(int fileHandle, int fileSize, const char *szFileName,
                                                                  int iTextureFlagsToAdd, unsigned int uChunkFlags)
{
    while (*szFileName == ' ')
        szFileName++;
    int iIndex = AddTextureWithResetGroup(szFileName + 9, s_uCurResetGroup, 0);
    if (iIndex >= 0) {
        if (iTextureFlagsToAdd)
            AddTextureFlags(iIndex, iTextureFlagsToAdd);
        if (IsTextureLoaded(iIndex)) {
            Asura_FileAccess::SkipData(fileHandle, fileSize);
        } else {
            Loaded[iIndex] = s_uCurResetGroup;
            Platform_LoadTextureFromResource(fileHandle, fileSize, iIndex, uChunkFlags);
        }
    }
}

bool Asura_Chunk_ResourceFile::Process(int fileHandle)
{
    const char *filename = Asura_FileAccess::ReadString(fileHandle, 0, 0);
    bool bProcessedEntireChunk;
    switch (Type) {
    case 0:
        bProcessedEntireChunk = Platform_Process(fileHandle, filename);
        break;
    case 1:
        bProcessedEntireChunk = false;
        break;
    case 2:
        if (FileSize)
            Asura_Texture_Management::LoadTextureFromResourceFile(fileHandle, FileSize, filename, SubType, Flags);
        bProcessedEntireChunk = true;
        break;
    case 3:
        bProcessedEntireChunk = Asura_Sound_System::LoadSoundFromResourceFile(fileHandle, FileSize, SubType, filename);
        break;
    case 4:
        bProcessedEntireChunk = LoadSoundPropertiesFromResource(fileHandle);
        break;
    case 5:
        bProcessedEntireChunk = LoadSoundMappingsFromResource(fileHandle);
        break;
    case 6: {
        char szFilename[200];
        bProcessedEntireChunk = true;
        strcpy(szFilename, filename);
        if (Flags & 1) {
            char *pcExtension = strrchr(szFilename, '.');
            if (!pcExtension) {
                pcExtension = szFilename + strlen(szFilename);
                *pcExtension = '.';
            }
            strcpy(pcExtension + 1, Asura_LocalisedText::GetTwoCharCodeForCurLang());
            strcpy(pcExtension + 3, "BE");
        }
        LoadAsuraFile(szFilename);
        break;
    }
    default:
        bProcessedEntireChunk = false;
        break;
    }
    return bProcessedEntireChunk;
}

// Per-sound overrides: pitch and volume scales, default inner and outer radii. Negative keeps the sound's own setting.
bool Asura_Chunk_ResourceFile::LoadSoundPropertiesFromResource(int iFileHandle)
{
    int iVersion;
    Asura_FileAccess::ReadData(iFileHandle, &iVersion, 4, false);
    int iNumberOfSounds;
    Asura_FileAccess::ReadData(iFileHandle, &iNumberOfSounds, 4, false);
    int iSoundID;
    float fDefaultInnerRadius, fDefaultOuterRadius, fPitchScale, fVolumeScale;
    for (int i = 0; i < iNumberOfSounds; i++) {
        Asura_FileAccess::ReadData(iFileHandle, &iSoundID, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fPitchScale, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fVolumeScale, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fDefaultInnerRadius, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fDefaultOuterRadius, 4, false);
        Asura_SoundProperties *pxProperties = Asura_Sound_System::GetSoundPropertiesByID((Asura_Sound_ID)iSoundID);
        if (pxProperties) {
            if (fPitchScale >= 0.0f)
                pxProperties->m_fPitchScale = fPitchScale;
            if (fVolumeScale >= 0.0f)
                pxProperties->m_fVolumeScale = fVolumeScale;
            if (fDefaultInnerRadius >= 0.0f)
                pxProperties->m_fDefaultInnerRadius = fDefaultInnerRadius;
            if (fDefaultOuterRadius >= 0.0f)
                pxProperties->m_fDefaultOuterRadius = fDefaultOuterRadius;
        }
    }
    return true;
}
