// Font chunks. Version 3 font chunks name the font after its texture file (under "\fonts\", extension cut), then the
// height and glyph pages, each with a texture (loaded into the current reset group if not yet known) and a glyph
// table. A font the font system refuses is deleted; a failed allocation deletes the font and fails the chunk. The
// kerning chunk adds the font's kerning table.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Font.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Font.h"
#include "Asura_Font_System.h"
#include "Asura_Hash.h"
#include "Asura_Texture_Management.h"

#include "Asura_String.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_Font::Process(int fileHandle) const
{
    Asura_Font *pxFont = new Asura_Font;
    if (Version == 3) {
        Asura_Chunk_File_Stream xStream(fileHandle);
        char acTextureFileName[100];
        xStream.Read(100, acTextureFileName);
        Asura_PrintfToBfr(pxFont->m_szFileName, "\\fonts\\%s", 100, true, acTextureFileName);
        int iStrLen = 0;
        for (;;) {
            if (pxFont->m_szFileName[iStrLen] == '.' || pxFont->m_szFileName[iStrLen] == 0)
                break;
            iStrLen++;
        }
        pxFont->m_szFileName[iStrLen] = 0;
        xStream >> pxFont->m_fFontHeight;
        xStream >> pxFont->m_uNumGlyphPages;
        pxFont->m_pxGlyphPages = new Asura_Font_GlyphPage[pxFont->m_uNumGlyphPages];
        if (!pxFont->m_pxGlyphPages) {
            delete pxFont;
            return false;
        }
        for (unsigned int uPage = 0; uPage < pxFont->m_uNumGlyphPages; uPage++) {
            Asura_Font_GlyphPage &xThisPage = pxFont->m_pxGlyphPages[uPage];
            xStream.Read(100, xThisPage.m_acTextureFileName);
            xStream >> xThisPage.m_iFontTextureIndex;
            int iNastyPointerPad;
            xStream >> iNastyPointerPad;
            xStream >> xThisPage.m_wcRangeMin;
            xStream >> xThisPage.m_wcRangeMax;
            xStream >> xThisPage.m_uTexWidth;
            xStream >> xThisPage.m_uTexHeight;
            xStream >> xThisPage.m_uNumChars;
            xThisPage.m_iFontTextureIndex =
                Asura_Texture_Management::GetIndexFromHashID(Asura_GetHashID_IgnoreExtension(xThisPage.m_acTextureFileName));
            if (xThisPage.m_iFontTextureIndex == -1)
                xThisPage.m_iFontTextureIndex = Asura_Texture_Management::AddTextureWithResetGroup(
                    xThisPage.m_acTextureFileName, Asura_Texture_Management::s_uCurResetGroup, 0);
            xThisPage.m_pxGlyphArray = new Asura_Font_Glyph[xThisPage.m_uNumChars];
            if (!xThisPage.m_pxGlyphArray) {
                delete pxFont;
                return false;
            }
            xStream.Read(xThisPage.m_uNumChars * sizeof(Asura_Font_Glyph), xThisPage.m_pxGlyphArray);
        }
    } else {
        return false;
    }
    if (!Asura_Font_System::StoreFontDetails(pxFont))
        delete pxFont;
    return true;
}

bool Asura_Chunk_Font_Kerning::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    unsigned int uNumEntries;
    xStream >> uNumEntries;
    Asura_Font_KerningData *pxKerningData = new Asura_Font_KerningData[uNumEntries];
    xStream.Read(uNumEntries * sizeof(Asura_Font_KerningData), pxKerningData);
    if (!Asura_Font_System::StoreKerningData(pxKerningData, uNumEntries))
        delete[] pxKerningData;
    return true;
}
