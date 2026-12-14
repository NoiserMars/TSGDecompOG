// FMV subtitles chunk. Version 0 replaces the subtitle table with a count and that many 12-byte records.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_FMVSubtitles.h"
#include "Asura_FileAccess.h"
#include "Asura_FMVSubtitles.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_FMVSubtitles::Process(int iFileHandle) const
{
    if (Version > 0)
        return false;
    Asura_FMVSubtitles::Shutdown();
    Asura_FileAccess::ReadData(iFileHandle, &Asura_FMVSubtitles::s_iNumSubtitles, 4, false);
    if (Asura_FMVSubtitles::s_iNumSubtitles == 0)
        return true;
    Asura_FMVSubtitles::s_pxSubtitles = new Asura_FMVSubtitle[Asura_FMVSubtitles::s_iNumSubtitles];
    Asura_FileAccess::ReadData(iFileHandle, Asura_FMVSubtitles::s_pxSubtitles,
                               Asura_FMVSubtitles::s_iNumSubtitles * sizeof(Asura_FMVSubtitle), false);
    return true;
}
