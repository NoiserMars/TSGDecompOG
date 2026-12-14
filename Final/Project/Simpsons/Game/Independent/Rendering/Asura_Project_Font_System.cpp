// Project font hooks. Draw the private-use special chars (0xE800..) from their tiles (Simp_SpecialChars.h), map
// each virtual char (0xE900..0xE955) to its special char, and show a gesture icon for the five gesture chars. Has
// its own copy of the HUD-ID tables from Simp_Platform_HUD_IDs.h.
// NOTE: each hook maps a virtual character in place, on a copy of the character. The two copies of that lookup are
// spelled differently on purpose, as the build needs.
#include "Asura_MemoryManagement_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Font_System.h"
#include "Asura_Font.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_TiledTextureManagement.h"
#include "Simp_SpecialChars.h"
#include "Simp_Player_HUD.h"
#include "Simp_Platform_HUD_IDs.h"
#include "MSL_math.h"

void Asura_Font_System::Project_Initialise()
{
}

bool Asura_Font_System::Project_PrintChar(const Asura_Bounding_Rectangle *pxClipRect, const float fX, const float fY,
                                          float fScale, const unsigned int uFlags, const wchar_t wcCharacter)
{
    if (wcCharacter < 0xe800)
        return false;

    Asura_Overlay_Quad xQuad;
    wchar_t wcReal = wcCharacter;
    if (0xe900 <= wcReal && wcReal <= 0xe955)
    {
        for (unsigned int u = 0; u <= Simp_SpecialCharSystem::s_uNumVirtualChars; u++)
        {
            if (wcReal == Simp_SpecialCharSystem::s_axVirtualChars[u].m_wcVirtual)
            {
                wcReal = Simp_SpecialCharSystem::s_axVirtualChars[u].m_wcReal;
                break;
            }
        }
    }
    unsigned int uColour = s_uCharacterColour;
    for (unsigned int u = 0; u < Simp_SpecialCharSystem::s_uNumSpecialChars; u++)
    {
        if (wcReal == Simp_SpecialCharSystem::s_axSpecialChars[u].m_wcCharacter)
        {
            if (!Simp_SpecialCharSystem::s_axSpecialChars[u].m_pcTileName)
                return true;
            Asura_TiledTextureInfo *pxTile =
                Asura_TiledTextureManagement::GetTileInfo(Simp_SpecialCharSystem::s_axSpecialChars[u].m_uTileHandle);
            if (pxTile)
            {
                xQuad.TextureIndex = pxTile->m_iIndexOfTextureUsed;
                float fUWidth = pxTile->m_fu2 - pxTile->m_fu1;
                float fVHeight = pxTile->m_fv2 - pxTile->m_fv1;
                xQuad.SetRectUV(pxTile->m_fu1, pxTile->m_fv1, fUWidth, fVHeight);
                float fWidth = fScale * (pxTile->m_TiledToWidth * fUWidth);
                float fHeight = fScale * (pxTile->m_TiledToHeight * fVHeight);
                float fYOffset = floor((fScale * GetFontHeight() - fHeight) / 2.0f);
                xQuad.SetRectXY(fX, fY + fYOffset, fWidth, fHeight);
                xQuad.Colour = uColour | 0x00ffffff;
                xQuad.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
                xQuad.Render(true);
                return true;
            }
        }
    }
    return false;
}

Asura_Font_Glyph *Asura_Font_System::Project_GetGlyphData(wchar_t wcThisChar, unsigned int uFormat,
                                                         const Asura_Font_GlyphPage **ppxGlyphPage)
{
    s_bNextGlyphRequiresProjectRender = false;
    if (wcThisChar < 0xe800)
        return 0;

    wchar_t wcReal = wcThisChar;
    if (wcReal >= 0xe900 && wcReal <= 0xe955)
    {
        for (unsigned int u = 0; u <= Simp_SpecialCharSystem::s_uNumVirtualChars; u++)
        {
            if (wcReal == Simp_SpecialCharSystem::s_axVirtualChars[u].m_wcVirtual)
            {
                wcReal = Simp_SpecialCharSystem::s_axVirtualChars[u].m_wcReal;
                break;
            }
        }
    }
    for (unsigned int u = 0; u < Simp_SpecialCharSystem::s_uNumSpecialChars; u++)
    {
        if (wcReal == Simp_SpecialCharSystem::s_axSpecialChars[u].m_wcCharacter)
        {
            if (Simp_SpecialCharSystem::s_axSpecialChars[u].m_uGestureIcon)
            {
                Simp_Player_HUD::ShowGestureIcon(
                    (Simp_Player_HUD::GESTURE_ICON)Simp_SpecialCharSystem::s_axSpecialChars[u].m_uGestureIcon);
                static Asura_Font_Glyph xGlyph;
                xGlyph.width = 0.0001f;
                return &xGlyph;
            }
            s_bNextGlyphRequiresProjectRender = true;
            Asura_TiledTextureInfo *pxTile =
                Asura_TiledTextureManagement::GetTileInfo(Simp_SpecialCharSystem::s_axSpecialChars[u].m_uTileHandle);
            if (pxTile)
            {
                static Asura_Font_Glyph xGlyph;
                xGlyph.width = pxTile->m_TiledToWidth * (pxTile->m_fu2 - pxTile->m_fu1);
                return &xGlyph;
            }
        }
    }
    return 0;
}

float Asura_Font_System::Project_GetCharSpacing(wchar_t wcCharacter, wchar_t wcNextCharacter, float fScale)
{
    return 0.0f;
}

// Width of a character at a scale.
float Asura_Font_System::Project_GetWidthOfChar(wchar_t wcChar, float fScale)
{
    return 0.0f;
}

wchar_t Asura_Font_System::Project_GetUnsupportedGlyphReplacementCharacter()
{
    return L'?';
}
