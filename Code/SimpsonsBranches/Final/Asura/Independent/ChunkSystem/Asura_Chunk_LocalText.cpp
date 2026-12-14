// Local text chunks (versions 3 and 4). Version 4 records its language and only the current language's text is
// loaded. String lengths count characters plus the terminator.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_LocalText.h"
#include "Asura_FileAccess.h"
#include "Asura_LocalisedText.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_LocalText::Process(int fileHandle) const
{
    unsigned int uBytesForLanguageNumber;
    Asura_LocalisedText_Language eLang;
    unsigned int uSizeForStrings;
    char *pcTextBuffer;
    wchar_t *wszBuffer;

    if (Version > 4)
        return false;
    if (Version < 3)
        return false;
    uBytesForLanguageNumber = 0;
    eLang = Asura_LocalisedText::GetCurrentLanguage();
    if (Version >= 4) {
        int iLang;
        Asura_FileAccess::ReadData(fileHandle, &iLang, 4, false);
        eLang = (Asura_LocalisedText_Language)iLang;
        uBytesForLanguageNumber = 4;
    }
    if (eLang != Asura_LocalisedText::GetCurrentLanguage())
        return false;
    if (!Asura_LocalisedText::AllocateStringPtrArray(NumEntries))
        return false;
    uSizeForStrings = Size - sizeof(Asura_Chunk_LocalText);
    uSizeForStrings -= NumEntries * 4;
    uSizeForStrings -= uBytesForLanguageNumber;
    pcTextBuffer = Asura_LocalisedText::AllocateStringBuffer(uSizeForStrings);
    if (!pcTextBuffer)
        return false;
    wszBuffer = (wchar_t *)pcTextBuffer;
    for (int i = 0; i < NumEntries; i++) {
        int iLength;
        Asura_FileAccess::ReadData(fileHandle, &iLength, 4, false);
        Asura_FileAccess::ReadData(fileHandle, wszBuffer, iLength * 2, false);
        wszBuffer[iLength - 1] = 0;
        Asura_LocalisedText::AddString(i, wszBuffer);
        wszBuffer += iLength;
    }
    return true;
}

bool Asura_Chunk_LocalText_Page::Process(int iFileHandle) const
{
    return false;
}
