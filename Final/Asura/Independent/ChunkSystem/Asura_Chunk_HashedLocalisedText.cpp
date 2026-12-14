// Hashed localised text chunk: a page of strings keyed by hash. Version 0 uses the default page and gets the string
// size from the chunk size; later versions carry both, plus a trailing padding word that's skipped.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_HashedLocalisedText.h"
#include "Asura_FileAccess.h"
#include "Asura_HashedLocalisedText.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_HashedLocalisedText::Process(int iFileHandle) const
{
    unsigned int uPageID;
    unsigned int uSizeForStrings;
    Asura_HashedLocalisedText_Page *pxPage;
    wchar_t *wszString;

    if (m_iNumberOfStrings == 0)
        return false;
    uPageID = 0x25C2AF8A;    // "Cutscene"
    if (Version >= 1) {
        Asura_FileAccess::ReadData(iFileHandle, &uPageID, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &uSizeForStrings, 4, false);
    } else {
        uSizeForStrings = Size - sizeof(Asura_Chunk_HashedLocalisedText);
        uSizeForStrings -= m_iNumberOfStrings * 8;
    }
    pxPage = Asura_HashedLocalisedText::AllocateStorage(uPageID, m_iNumberOfStrings, uSizeForStrings);
    if (!pxPage)
        return false;
    wszString = (wchar_t *)pxPage->m_pcStringBuffer;
    for (int i = 0; i < m_iNumberOfStrings; i++) {
        unsigned int uHash;
        int iLength;
        Asura_FileAccess::ReadData(iFileHandle, &uHash, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &iLength, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, wszString, iLength * 2, false);
        pxPage->AddString(uHash, wszString);
        wszString += iLength;
    }
    if (Version >= 1) {
        int iPadding;
        Asura_FileAccess::ReadData(iFileHandle, &iPadding, 4, false);
        Asura_FileAccess::SkipData(iFileHandle, iPadding);
    }
    return true;
}
