#ifndef ASURA_FONT_SYSTEM_H
#define ASURA_FONT_SYSTEM_H

// Loaded fonts and the text printing functions: characters, strings, wrapped / justified text in a rectangle, drop
// shadows.
#include "Asura_Overlay_Quad.h"   // ASURA_TRANSLUCENCY_MODE

// Print call format bits. NOTE: 0x8000 is a third, unnamed shadow bit; any of 0xe000 draws a shadow.
enum ASURA_TEXTFORMAT_ID {
    ASURA_TEXTFORMAT_RELATIVEPOSITION = 1,         // the clip rectangle is scaled to pixels
    ASURA_TEXTFORMAT_CENTREJUSTIFIED = 4,          // each line is centred in the free width
    ASURA_TEXTFORMAT_RIGHTJUSTIFIED = 8,           // each line is moved right by all of the free width
    ASURA_TEXTFORMAT_VERTICALBOTTOMJUSTIFIED = 32, // the text is moved down by all of the free height
    ASURA_TEXTFORMAT_VERTICALCENTREJUSTIFIED = 64, // the text is moved down by half of the free height
    ASURA_TEXTFORMAT_WORDWRAP = 128,               // lines wrap at the rectangle width
    ASURA_TEXTFORMAT_RELATIVETORECT = 256,         // the rectangle origin is added
    ASURA_TEXTFORMAT_DONTRENDER = 1024,            // the glyphs are not drawn
    ASURA_TEXTFORMAT_FULLYJUSTIFIED = 2048,        // free width is spread over the line (not a paragraph's last)
    ASURA_TEXTFORMAT_FORMATSTRING = 4096,          // the string is formatted first
    ASURA_TEXTFORMAT_DROPSHADOWS = 8192,           // a drop shadow is drawn
    ASURA_TEXTFORMAT_LIGHTDROPSHADOWS = 16384      // the shadow is lighter (alpha 64 instead of 160)
};

class Asura_Font;
union Asura_Font_KerningData;
class Asura_Bounding_Rectangle;
class Asura_Font_Glyph;
class Asura_Font_GlyphPage;

//-----------------------------------------------------------------------------
// Purpose: Static font service.
//-----------------------------------------------------------------------------
// Two loaded fonts, current font, colours, format, shadow offsets, and the project's glyph and spacing hooks.
class Asura_Font_System {
    static void Project_Initialise();
    static bool Project_PrintChar(const Asura_Bounding_Rectangle *pxClipRect, const float fX, const float fY, float fScale, const unsigned int uFlags,
                                  const wchar_t wcCharacter);
public:
    static Asura_Font_Glyph *Project_GetGlyphData(wchar_t wcThisChar, unsigned int uFormat, const Asura_Font_GlyphPage **ppxGlyphPage);
private:
    static float Project_GetCharSpacing(wchar_t wcCharacter, wchar_t wcNextCharacter, float fScale);
    static float Project_GetWidthOfChar(wchar_t wcChar, float fScale);
public:
    static wchar_t Project_GetUnsupportedGlyphReplacementCharacter();
    static void Initialise();
    static void Shutdown();
    static float GetWidthOfChar(wchar_t wChar, float fScale);
    static float GetWidthOfString(const wchar_t *wszStr, float fScale, unsigned int uNumCharsToCount);
    static bool PrintChar(const Asura_Bounding_Rectangle *pxPixelRect, float fStartX, float fStartY, const float fScale, const unsigned int uColour,
                          const Asura_Font_Glyph *pxThisGlyph, const Asura_Font_GlyphPage *pxGlyphPage);
    static void Print(const float x, const float y, const float fScale, const unsigned int colour, const unsigned int format,
                      const wchar_t *string, ...);
    static void Print(const float x, const float y, const float fScale, const unsigned int colour, const unsigned int format,
                      const char *string, ...);
    static bool Print(const Asura_Bounding_Rectangle &, const float, const float, const float, const float,
                      const unsigned int, const unsigned int, const wchar_t *, ...);
private:
    static float GetPlatformYScaleFactor();
    static float GetInlinedScaleFactor(const wchar_t *pcString);
    static void GetPixelClipRectAndScaleOffsets(Asura_Bounding_Rectangle &xClipPixelRect, float &fXOffset, float &fYOffset,
                                                const Asura_Bounding_Rectangle *pxClipRect, const unsigned int uFormat);
public:
    static wchar_t *FindSplitPoint(const wchar_t *wszString, float fMaxWidth, float fScale, float &fLineWidth, int &iNumWords);
private:
    static wchar_t *FindSplitPoint_Unscaled(const wchar_t *wszString, float fMaxWidth, float fScale, float *pfLineWidth,
                                            int *piNumWordsInLine, bool *pbNeedHyphen);
    static float GetTextHeight(const wchar_t *wszString, const unsigned int uFormat, const float fCharacterHeight, const float fRectWidthPixels, const float fScale, const float fLineHeight);
public:
    static bool PrintLongString(const wchar_t *pcString, const Asura_Bounding_Rectangle *pxClipRect, float fXOffset,
                                float fYOffset, const float fLineSpacing, float fScale, const unsigned int uColour,
                                const unsigned int uFormat);
    static float GetHeightOfText(const wchar_t *pcString, const Asura_Bounding_Rectangle *pxClipRect,
                                 const float fLineSpacing, float fScale, const unsigned int uFormat);
    static bool Print(const Asura_Bounding_Rectangle &, const float, const float, const float, const float,
                      const unsigned int, const unsigned int, const char *, ...);
    static float GetFontHeight();
private:
    static float GetCharSpacing(wchar_t wChar, wchar_t wNextChar, float fScale);
    static float GetWidthOfChar_Unscaled(wchar_t wChar, float fScale);
    static bool IsRomajiCharacter(wchar_t wcChar);
    static int FindFontInternal(const char *szName);
public:
    static void Reset();
    static bool PrintShortString(const char *szIn, const Asura_Bounding_Rectangle *pxRect, float fXOffset,
                                 float fYOffset, float fLineSpacing, float fScale, unsigned int uColour,
                                 unsigned int uFormat);
public:
    static bool StoreFontDetails(Asura_Font *pxFont);
    static bool StoreKerningData(Asura_Font_KerningData *pxKerningData, unsigned int uNumEntries);
    static void SetFont(int iFont);
    static void SetFontScale(int, float);
    static int GetFontHandle(const char *szName);
    static ASURA_TRANSLUCENCY_MODE SetTranslucencyMode(ASURA_TRANSLUCENCY_MODE eNewMode);

private:
    static int s_iCurrentFontID;
    static bool s_bAnyFontHasLoaded;
public:
    static Asura_Font *s_apxFontStorage[2];
private:
    static float s_fLastPrintedYHeight;
    static float s_fLastPrintedXCoord;
    static float s_fMaxPrintedXCoord;
    static bool s_bNextGlyphRequiresProjectRender;
public:
    static unsigned int s_uCharacterColour;
    static unsigned int s_uStringColour;
    static unsigned int s_uCharacterFormat;
    static float s_fShadowOffsetX;
    static float s_fShadowOffsetY;
    static bool s_bUsePlatformYScaleFactor;
private:
    static ASURA_TRANSLUCENCY_MODE s_eTranslucencyMode;
};

#endif
