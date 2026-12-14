// File info chunk. Header flag bit 0: the file has a per-language twin (".<two-letter language code>BE"), loaded when
// its name differs.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_FileInfo.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_LocalisedText.h"
#include "MSL_string.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_FileInfo::Process(int iFileHandle) const
{
    unsigned int uFileSize;
    if (Flags & 1) {
        char acLocalisedFilename[256];
        const char *szFilename = Asura_FileAccess::GetFilename(iFileHandle);
        strcpy(acLocalisedFilename, szFilename);
        char *pcDot = strrchr(acLocalisedFilename, '.');
        if (pcDot) {
            strcpy(pcDot + 1, Asura_LocalisedText::GetTwoCharCodeForCurLang());
            strcpy(pcDot + 3, "BE");
            if (strcmp(acLocalisedFilename, szFilename))
                LoadAsuraFile(acLocalisedFilename);
        }
    }
    Asura_FileAccess::ReadData(iFileHandle, &uFileSize, 4, false);
    if (Asura_ChunkLoading_System::s_iRecursionLevel == 0 && uFileSize)
        Asura_ChunkLoading_System::SetFileSize(uFileSize);
    if (Version == 1)
        Asura_FileAccess::SkipData(iFileHandle, 4);
    return true;
}
