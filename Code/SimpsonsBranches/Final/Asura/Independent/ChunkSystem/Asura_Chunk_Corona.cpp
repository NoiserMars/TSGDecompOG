// Corona chunk (the level's coronas). Version 1 adds 4 skipped header bytes and 12 skipped bytes per corona; version 2
// a discarded name string; version 3 another 4 skipped bytes; version 4 the volumetric depth scale.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_Corona.h"
#include "Asura_FileAccess.h"
#include "Asura_Texture_Management.h"
#include "Asura_Corona_System.h"
#include "Asura_StaticCorona_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_Corona::Process(int iFileHandle) const
{
    int iFirstCorona = Asura_StaticCorona_System::s_xHandler.AllocateOnLoad(m_iNumberOfCoronas);
    if (Version > 0)
        Asura_FileAccess::SkipData(iFileHandle, 4);
    Asura_StaticCorona *pxCorona;
    for (int i = 0; i < m_iNumberOfCoronas; i++) {
        pxCorona = Asura_StaticCorona_System::s_xHandler.GetCorona(i + iFirstCorona);
        if (Version >= 1)
            Asura_FileAccess::SkipData(iFileHandle, 12);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_fRed, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_fGreen, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_fBlue, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_fRadius, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_iTextureID, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_xPosition, 12, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_xDirection, 12, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_uFlags, 4, false);
        if (Version >= 2)
            Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        if (Version >= 3)
            Asura_FileAccess::SkipData(iFileHandle, 4);
        if (Version >= 4)
            Asura_FileAccess::ReadData(iFileHandle, &pxCorona->m_fVolumetricDepthScale, 4, false);
        else
            pxCorona->m_fVolumetricDepthScale = Asura_Corona_System::GetDefaultVolumetricDepthScale();
        if (pxCorona->m_iTextureID != -1)
            pxCorona->m_iTextureID = Asura_Texture_Management::ConvertIndex(pxCorona->m_iTextureID);
        pxCorona->UpdateCorona();
    }
    return true;
}
