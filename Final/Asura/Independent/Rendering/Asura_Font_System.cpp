// Font system: the two loaded fonts, the current one, and the print functions. A string is split into lines that fit
// the clip rect (at spaces and hyphens; in Japanese between any two characters); each line is justified and its glyphs
// drawn as overlay quads clipped to the rect, with an optional drop shadow.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Font_System.h"
#include "Asura_Font.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_DisplayLimits.h"
#include "Asura_Render.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Viewport.h"
#include "Asura_Camera.h"
#include "Asura_LocalisedText.h"
#include "Asura_StringUtil.h"
#include "Asura_String.h"
#include "Asura_RoundToInt.h"
#include "MSL_stdarg.h"

extern "C" int stricmp(const char *pcA, const char *pcB);

// The va_list forms of the formatted print.
unsigned int Asura_PrintfToBfr(char *szBfr, const char *szFormat, va_list xArgs, unsigned int uMaxChars,
                               bool bForceNul);
unsigned int Asura_PrintfToBfr(wchar_t *wszBfr, const wchar_t *wszFormat, va_list xArgs, unsigned int uMaxChars,
                               bool bForceNul);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_Font_System::s_iCurrentFontID;
bool Asura_Font_System::s_bAnyFontHasLoaded;
Asura_Font *Asura_Font_System::s_apxFontStorage[2];
float Asura_Font_System::s_fLastPrintedYHeight;
float Asura_Font_System::s_fLastPrintedXCoord;
float Asura_Font_System::s_fMaxPrintedXCoord;
bool Asura_Font_System::s_bNextGlyphRequiresProjectRender;
unsigned int Asura_Font_System::s_uCharacterColour;
unsigned int Asura_Font_System::s_uStringColour;
unsigned int Asura_Font_System::s_uCharacterFormat;
float Asura_Font_System::s_fShadowOffsetX = 1.5f;
float Asura_Font_System::s_fShadowOffsetY = 1.5f;
bool Asura_Font_System::s_bUsePlatformYScaleFactor = true;
ASURA_TRANSLUCENCY_MODE Asura_Font_System::s_eTranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;

void Asura_Font_System::Initialise()
{
    Project_Initialise();
}

// Deletes every loaded font.
inline void Asura_Font_System::Reset()
{
    for (int i = 0; i < 2; i++) {
        delete s_apxFontStorage[i];
        s_apxFontStorage[i] = 0;
    }
    s_bAnyFontHasLoaded = false;
}

void Asura_Font_System::Shutdown()
{
    Reset();
}

// Character width at a scale that already includes the font's own scale: the project's width if it has one, else the
// glyph's.
inline float Asura_Font_System::GetWidthOfChar_Unscaled(wchar_t wChar, float fScale)
{
    float fWidth = Project_GetWidthOfChar(wChar, fScale);
    if (fWidth <= 0.0f) {
        fWidth = 0.0f;
        const Asura_Font *pxFont = s_apxFontStorage[s_iCurrentFontID];
        if (pxFont) {
            const Asura_Font_Glyph *pxGlyph = pxFont->GetGlyphData(wChar, 0, 0);
            if (pxGlyph)
                fWidth = pxGlyph->width * fScale;
        }
    }
    return fWidth;
}

float Asura_Font_System::GetWidthOfChar(wchar_t wChar, float fScale)
{
    const Asura_Font *pxFont = s_apxFontStorage[s_iCurrentFontID];
    if (pxFont)
        return GetWidthOfChar_Unscaled(wChar, fScale * pxFont->m_fFontScale);
    return GetWidthOfChar_Unscaled(wChar, fScale);
}

// Width of the widest line among a string's first characters, inter-character spacing included.
float Asura_Font_System::GetWidthOfString(const wchar_t *wszStr, float fScale, unsigned int uNumCharsToCount)
{
    if (!wszStr)
        return 0.0f;

    float fMaxWidth = 0.0f;
    float fCurrentWidth = 0.0f;
    while (uNumCharsToCount) {
        wchar_t wCurChar = *wszStr;
        if (!wCurChar)
            break;

        if (wCurChar == L'\n') {
            fMaxWidth = (fCurrentWidth > fMaxWidth) ? fCurrentWidth : fMaxWidth;
            fCurrentWidth = 0.0f;
        } else {
            if (fCurrentWidth) {
                wchar_t wPrevChar = wszStr[-1];
                if (wPrevChar != L'\n')
                    fCurrentWidth += GetCharSpacing(wPrevChar, wCurChar, fScale);
            }
            fCurrentWidth += GetWidthOfChar(wCurChar, fScale);
        }
        uNumCharsToCount--;
        wszStr++;
    }
    fMaxWidth = (fCurrentWidth > fMaxWidth) ? fCurrentWidth : fMaxWidth;
    return fMaxWidth;
}

// Draws one glyph at a position and scale, clipped to the rect (the screen if none), with the drop shadow the character
// format asks for. Returns whether any of it was drawn.
bool Asura_Font_System::PrintChar(const Asura_Bounding_Rectangle *pxPixelRect, float fStartX, float fStartY,
                                  const float fScale, const unsigned int uColour, const Asura_Font_Glyph *pxThisGlyph,
                                  const Asura_Font_GlyphPage *pxGlyphPage)
{
    if (!pxThisGlyph || !pxGlyphPage)
        return false;

    float fStartU = pxThisGlyph->u;
    float fStartV = pxThisGlyph->v;
    float fEndU = fStartU + pxThisGlyph->width / (float)pxGlyphPage->m_uTexWidth;
    float fTrueFontHeight = s_apxFontStorage[s_iCurrentFontID]->m_fFontHeight;
    float fEndV = fStartV + fTrueFontHeight / (float)pxGlyphPage->m_uTexHeight;
    float fPlatformYScale = s_bUsePlatformYScaleFactor ? GetPlatformYScaleFactor() : 1.0f;
    float fEndX = fStartX + pxThisGlyph->width * fScale;
    float fEndY = fStartY + fPlatformYScale * (fTrueFontHeight * fScale);

    Asura_Bounding_Rectangle xScreenRect = Asura_DisplayLimits::Platform_GetBoundingRectangle();
    if (!pxPixelRect)
        pxPixelRect = &xScreenRect;

    if (fStartX < pxPixelRect->MaxX && fStartY < pxPixelRect->MaxY && fEndX > pxPixelRect->MinX &&
        fEndY > pxPixelRect->MinY) {
        if (fStartX < pxPixelRect->MinX) {
            float fClip = (pxPixelRect->MinX - fStartX) / (fEndX - fStartX);
            fStartU = fStartU + fClip * (fEndU - fStartU);
            fStartX = pxPixelRect->MinX;
        }
        if (fEndX > pxPixelRect->MaxX) {
            float fClip = (pxPixelRect->MaxX - fStartX) / (fEndX - fStartX);
            fEndU = fStartU + fClip * (fEndU - fStartU);
            fEndX = pxPixelRect->MaxX;
        }
        if (fStartY < pxPixelRect->MinY) {
            float fClip = (pxPixelRect->MinY - fStartY) / (fEndY - fStartY);
            fStartV = fStartV + fClip * (fEndV - fStartV);
            fStartY = pxPixelRect->MinY;
        }
        if (fEndY > pxPixelRect->MaxY) {
            float fClip = (pxPixelRect->MaxY - fStartY) / (fEndY - fStartY);
            fEndV = fStartV + fClip * (fEndV - fStartV);
            fEndY = pxPixelRect->MaxY;
        }

        Asura_Render::Overlay.TextureIndex = pxGlyphPage->m_iFontTextureIndex;
        Asura_Render::Overlay.TranslucencyMode = s_eTranslucencyMode;
        Asura_Render::Overlay.m_bNonRotated = true;
        Asura_Render::Overlay.m_bGouraudShaded = false;
        Asura_Render::Overlay.U[0] = Asura_Render::Overlay.U[3] = fStartU;
        Asura_Render::Overlay.V[0] = Asura_Render::Overlay.V[1] = fStartV;
        Asura_Render::Overlay.U[1] = Asura_Render::Overlay.U[2] = fEndU;
        Asura_Render::Overlay.V[2] = Asura_Render::Overlay.V[3] = fEndV;

        unsigned int uCharARGB = s_uCharacterColour;
        unsigned int uCharFormat = s_uCharacterFormat;
        if (uCharFormat & 0xe000) {
            bool bOutline = (uCharFormat & 0x8000) != 0;
            float fCharAlpha = (1.0f / 255.0f) * (int)(uCharARGB >> 24);
            float fShadowAlpha = (uCharFormat & ASURA_TEXTFORMAT_LIGHTDROPSHADOWS) ? 64.0f : 160.0f;
            fShadowAlpha *= fCharAlpha;
            if (bOutline)
                fShadowAlpha *= fCharAlpha;
            unsigned int uShadowARGB = RoundToInt(fShadowAlpha) << 24;
            Asura_Render::Overlay.Colour = uShadowARGB;
            float fWidth = fEndX - fStartX;
            float fHeight = fEndY - fStartY;
            if (bOutline) {
                Asura_Render::Overlay.SetRectXY(fStartX, fStartY + s_fShadowOffsetY, fWidth, fHeight);
                Asura_Render::Overlay.Render(true);
                Asura_Render::Overlay.SetRectXY(fStartX, fStartY - s_fShadowOffsetY, fWidth, fHeight);
                Asura_Render::Overlay.Render(true);
                Asura_Render::Overlay.SetRectXY(fStartX - s_fShadowOffsetX, fStartY, fWidth, fHeight);
                Asura_Render::Overlay.Render(true);
                Asura_Render::Overlay.SetRectXY(fStartX + s_fShadowOffsetX, fStartY, fWidth, fHeight);
                Asura_Render::Overlay.Render(true);
            } else {
                Asura_Render::Overlay.SetRectXY(fStartX + s_fShadowOffsetX, fStartY + s_fShadowOffsetY, fWidth,
                                                fHeight);
                Asura_Render::Overlay.Render(true);
            }
        }

        Asura_Render::Overlay.Colour = uCharARGB;
        Asura_Render::Overlay.Y[0] = Asura_Render::Overlay.Y[1] = fStartY;
        Asura_Render::Overlay.Y[2] = Asura_Render::Overlay.Y[3] = fEndY;
        Asura_Render::Overlay.X[0] = Asura_Render::Overlay.X[3] = fStartX;
        Asura_Render::Overlay.X[1] = Asura_Render::Overlay.X[2] = fEndX;
        Asura_Render::Overlay.Render(true);
        return true;
    }
    return false;
}

void Asura_Font_System::Print(const float x, const float y, const float fScale, const unsigned int colour,
                              const unsigned int format, const wchar_t *string, ...)
{
    if (s_bAnyFontHasLoaded && string) {
        wchar_t buffer[258];
        if (format & ASURA_TEXTFORMAT_FORMATSTRING) {
            va_list ap;
            va_start(ap, string);
            Asura_PrintfToBfr(buffer, string, ap, 255, true);
            va_end(ap);
            string = buffer;
        }
        PrintLongString(string, 0, x, y, 1.0f, fScale, colour, format);
    }
}

// Prints a narrow string by widening it first.
inline bool Asura_Font_System::PrintShortString(const char *szIn, const Asura_Bounding_Rectangle *pxRect,
                                                float fXOffset, float fYOffset, float fLineSpacing, float fScale,
                                                unsigned int uColour, unsigned int uFormat)
{
    wchar_t wszString[258];
    Asura_PrintfToBfr(wszString, L"%S", 255, true, szIn);
    return PrintLongString(wszString, pxRect, fXOffset, fYOffset, fLineSpacing, fScale, uColour, uFormat);
}

void Asura_Font_System::Print(const float x, const float y, const float fScale, const unsigned int colour,
                              const unsigned int format, const char *string, ...)
{
    if (s_bAnyFontHasLoaded && string) {
        char buffer[255];
        if (format & ASURA_TEXTFORMAT_FORMATSTRING) {
            va_list ap;
            va_start(ap, string);
            Asura_PrintfToBfr(buffer, string, ap, 255, true);
            va_end(ap);
            string = buffer;
        }
        PrintShortString(string, 0, x, y, 1.0f, fScale, colour, format);
    }
}

bool Asura_Font_System::Print(const Asura_Bounding_Rectangle &xRect, const float fXOffset, const float fYOffset,
                              const float fLineSpacing, const float fScale, const unsigned int uColour,
                              const unsigned int uFormat, const wchar_t *string, ...)
{
    if (!s_bAnyFontHasLoaded || !string)
        return false;

    wchar_t wszTempBuffer[258];
    if (uFormat & ASURA_TEXTFORMAT_FORMATSTRING) {
        va_list ap;
        va_start(ap, string);
        Asura_PrintfToBfr(wszTempBuffer, string, ap, 255, true);
        va_end(ap);
        string = wszTempBuffer;
    }
    return PrintLongString(string, &xRect, fXOffset, fYOffset, fLineSpacing, fScale, uColour,
                           uFormat | ASURA_TEXTFORMAT_RELATIVETORECT);
}

#pragma auto_inline off
// A string may start with a scale between two 0xe000 characters; returns it, or 1 if there's none.
float Asura_Font_System::GetInlinedScaleFactor(const wchar_t *pcString)
{
    if (pcString && pcString[0] == 0xe000) {
        char szScale[10];
        pcString++;
        int iScaleChar = 0;
        for (;;) {
            if (*pcString == 0xe000)
                break;
            if (iScaleChar >= 9 || !*pcString)
                break;
            szScale[iScaleChar] = (char)*pcString;
            iScaleChar++;
            pcString++;
        }
        szScale[iScaleChar] = 0;
        float fScaleFactor;
        Asura_StringUtil::GetFloatValue(szScale, &fScaleFactor);
        return fScaleFactor;
    }
    return 1.0f;
}

#pragma auto_inline reset

// Clip rect in pixels (the screen if none) and the offsets in pixels, scaled from the 0..1 range and into the camera's
// viewing area as the format asks.
void Asura_Font_System::GetPixelClipRectAndScaleOffsets(Asura_Bounding_Rectangle &xClipPixelRect, float &fXOffset,
                                                        float &fYOffset, const Asura_Bounding_Rectangle *pxClipRect,
                                                        const unsigned int uFormat)
{
    if (pxClipRect)
        xClipPixelRect = *pxClipRect;
    else
        xClipPixelRect = Asura_DisplayLimits::Platform_GetBoundingRectangle();

    if (uFormat & ASURA_TEXTFORMAT_RELATIVEPOSITION) {
        if (pxClipRect) {
            xClipPixelRect.MinX *= (float)Asura_Viewport::Width;
            xClipPixelRect.MaxX *= (float)Asura_Viewport::Width;
            xClipPixelRect.MinY *= (float)Asura_Viewport::Height;
            xClipPixelRect.MaxY *= (float)Asura_Viewport::Height;
        }
        fXOffset *= (float)Asura_Viewport::Width;
        fYOffset *= (float)Asura_Viewport::Height;
    }

    const Asura_ViewingArea *pxViewingArea = Asura_Camera::GetViewingArea();
    if ((uFormat & 0x10) && pxViewingArea) {
        if (pxClipRect) {
            xClipPixelRect.MinX *= pxViewingArea->Width * (float)Asura_Viewport::Width;
            xClipPixelRect.MinX += pxViewingArea->XOffset * (float)Asura_Viewport::Width;

            xClipPixelRect.MaxX *= pxViewingArea->Width * (float)Asura_Viewport::Width;
            xClipPixelRect.MaxX += pxViewingArea->XOffset * (float)Asura_Viewport::Width;

            xClipPixelRect.MinY *= pxViewingArea->Height * (float)Asura_Viewport::Height;
            xClipPixelRect.MinY += pxViewingArea->YOffset * (float)Asura_Viewport::Height;

            xClipPixelRect.MaxY *= pxViewingArea->Height * (float)Asura_Viewport::Height;
            xClipPixelRect.MaxY += pxViewingArea->YOffset * (float)Asura_Viewport::Height;
        } else {
            fXOffset *= pxViewingArea->Width * (float)Asura_Viewport::Width;
            fXOffset += pxViewingArea->XOffset * (float)Asura_Viewport::Width;
            fYOffset *= pxViewingArea->Height * (float)Asura_Viewport::Height;
            fYOffset += pxViewingArea->YOffset * (float)Asura_Viewport::Height;
        }
    }
}

wchar_t *Asura_Font_System::FindSplitPoint(const wchar_t *wszString, float fMaxWidth, float fScale, float &fLineWidth,
                                           int &iNumWords)
{
    const Asura_Font *pxFont = s_apxFontStorage[s_iCurrentFontID];
    if (pxFont)
        fScale *= pxFont->m_fFontScale;
    return FindSplitPoint_Unscaled(wszString, fMaxWidth, fScale, &fLineWidth, &iNumWords, 0);
}

// Letters and digits, ordinary and full width, that Japanese text keeps together.
inline bool Asura_Font_System::IsRomajiCharacter(wchar_t wcChar)
{
    return (wcChar >= L'A' && wcChar <= L'Z') || (wcChar >= L'a' && wcChar <= L'z') || (wcChar >= L'0' && wcChar <= L'9') ||
           (wcChar >= L'\xff21' && wcChar <= L'\xff3a') || (wcChar >= L'\xff41' && wcChar <= L'\xff5a') ||
           (wcChar >= L'\xff10' && wcChar <= L'\xff19');
}

// Finds where the line starting at the string ends: a newline, the last space or hyphen that fits (in Japanese, any
// two characters not kept together), or, for a word longer than the line, the last character that fits with a hyphen.
// Returns the start of the next line, plus the line's width, word count and whether a hyphen must be printed.
wchar_t *Asura_Font_System::FindSplitPoint_Unscaled(const wchar_t *wszString, float fMaxWidth, float fScale,
                                                    float *pfLineWidth, int *piNumWordsInLine, bool *pbNeedHyphen)
{
    bool bJapanese = Asura_LocalisedText::GetCurrentLanguage() == ASURA_LT_L_JAPANESE;
    float fHyphenWidth = GetWidthOfChar_Unscaled(L'-', fScale);
    const wchar_t *wszSplitPos = 0;
    float fWidthForSplit = 0.0f;
    int eSplitType = 3;
    float fLineWidth = 0.0f;
    int iInWord = 0;
    int iNumWords = 0;
    float fSpacingForLastChar = 0.0f;
    const wchar_t *wszCurPos = wszString;
    wchar_t wCurChar = *wszString;
    while (wCurChar) {
        if (wCurChar == L'\n') {
            wszSplitPos = wszCurPos + 1;
            fWidthForSplit = fLineWidth;
            eSplitType = 0;
            break;
        }

        float fCharWidth = GetWidthOfChar_Unscaled(wCurChar, fScale);
        float fStartOfCurChar = fLineWidth + fSpacingForLastChar;
        float fNewWidth = fStartOfCurChar + fCharWidth;
        if (fNewWidth > fMaxWidth) {
            if (!wszSplitPos) {
                wszSplitPos = wszString + 1;
                eSplitType = 4;
                wchar_t wFirstChar = *wszString;
                fWidthForSplit = GetWidthOfChar_Unscaled(wFirstChar, fScale);
                iInWord = wFirstChar != L' ';
            }
            break;
        }

        if (bJapanese) {
            wchar_t wNextChar = wszCurPos[1];
            if (wNextChar != L'\x3002' && wNextChar != L'!' && wNextChar != L'?' && wNextChar != L'\x30fc' &&
                wNextChar != L'\x300d' && wNextChar != L'\x300f' && wNextChar != L')' && wCurChar != L'\x300c' &&
                wCurChar != L'\x300e' && wCurChar != L'(' &&
                !(IsRomajiCharacter(wCurChar) && IsRomajiCharacter(wNextChar)) &&
                fLineWidth + fCharWidth <= fMaxWidth) {
                wszSplitPos = wszCurPos + 1;
                fWidthForSplit = fLineWidth;
                eSplitType = 3;
                iNumWords += iInWord;
                iInWord = 0;
            }
        } else {
            if (wCurChar == L' ') {
                wszSplitPos = wszCurPos + 1;
                fWidthForSplit = fLineWidth;
                eSplitType = 1;
                iNumWords += iInWord;
                iInWord = 0;
            } else if (wCurChar == L'-') {
                wszSplitPos = wszCurPos + 1;
                fWidthForSplit = fNewWidth;
                eSplitType = 2;
            }
            if (fLineWidth && eSplitType == 3) {
                if (fStartOfCurChar + fHyphenWidth <= fMaxWidth) {
                    wszSplitPos = wszCurPos;
                    fWidthForSplit = fLineWidth;
                }
            }
        }

        if (wCurChar != L' ')
            iInWord = 1;
        fLineWidth = fNewWidth;
        wchar_t wNextChar = *++wszCurPos;
        fSpacingForLastChar = GetCharSpacing(wCurChar, wNextChar, fScale);
        wCurChar = wNextChar;
    }

    bool bNeedHyphen = false;
    if (wCurChar) {
        fLineWidth = fWidthForSplit;
        wszCurPos = wszSplitPos;
        while (*wszCurPos == L' ')
            wszCurPos++;
        if (eSplitType == 3 && !bJapanese) {
            bNeedHyphen = true;
            fLineWidth = fWidthForSplit + GetCharSpacing(wszCurPos[-1], L'-', fScale) + fHyphenWidth;
        }
    }
    if (!wCurChar || eSplitType != 1)
        iNumWords += iInWord;

    if (pfLineWidth)
        *pfLineWidth = fLineWidth;
    if (piNumWordsInLine)
        *piNumWordsInLine = iNumWords;
    if (pbNeedHyphen)
        *pbNeedHyphen = bJapanese ? false : bNeedHyphen;
    return (wchar_t *)wszCurPos;
}

#pragma auto_inline off
// String height: line count x line height, wrapped at the rect width when the format asks.
float Asura_Font_System::GetTextHeight(const wchar_t *wszString, const unsigned int uFormat,
                                       const float fCharacterHeight, const float fRectWidthPixels, const float fScale,
                                       const float fLineHeight)
{
    const wchar_t *wszCurrent = wszString;
    if (!(uFormat & ASURA_TEXTFORMAT_WORDWRAP)) {
        float fTextHeight = fCharacterHeight;
        while (*wszCurrent) {
            if (*wszCurrent == L'\n')
                fTextHeight += fLineHeight;
            wszCurrent++;
        }
        return fTextHeight;
    }

    float fTextHeight = 0.0f;
    while (*wszCurrent) {
        float fLineWidth;
        int iNumWords;
        bool bNeedHyphen;
        wszCurrent = FindSplitPoint_Unscaled(wszCurrent, fRectWidthPixels, fScale, &fLineWidth, &iNumWords,
                                             &bNeedHyphen);
        fTextHeight += (fTextHeight == 0.0f) ? fCharacterHeight : fLineHeight;
    }
    return fTextHeight;
}

#pragma auto_inline reset

// Prints a string into the clip rect line by line, justified per the format, and records where printing ended.
// Returns whether anything was drawn.
bool Asura_Font_System::PrintLongString(const wchar_t *pcString, const Asura_Bounding_Rectangle *pxClipRect,
                                        float fXOffset, float fYOffset, const float fLineSpacing, float fScale,
                                        const unsigned int uColour, const unsigned int uFormat)
{
    s_uCharacterColour = uColour;
    s_uStringColour = uColour;
    s_uCharacterFormat = uFormat;
    bool bDrawnAnything = false;
    if (!s_bAnyFontHasLoaded || !pcString)
        return false;

    fScale *= GetInlinedScaleFactor(pcString);
    float fGlyphScale = fScale;
    const Asura_Font *pxFont = s_apxFontStorage[s_iCurrentFontID];
    fScale *= pxFont->m_fFontScale;
    float fPlatformYScale = s_bUsePlatformYScaleFactor ? GetPlatformYScaleFactor() : 1.0f;
    float fCharacterHeight = fPlatformYScale * (fScale * pxFont->m_fFontHeight);
    float fLineHeight = fCharacterHeight * fLineSpacing;

    Asura_Bounding_Rectangle xClipPixelRect;
    GetPixelClipRectAndScaleOffsets(xClipPixelRect, fXOffset, fYOffset, pxClipRect, uFormat);
    float fRectWidthPixels = xClipPixelRect.MaxX - xClipPixelRect.MinX;
    float fRectHeightPixels = xClipPixelRect.MaxY - xClipPixelRect.MinY;
    if (fRectWidthPixels <= 0.0f || fRectHeightPixels <= 0.0f)
        return false;

    float fTextHeight = GetTextHeight(pcString, uFormat, fCharacterHeight, fRectWidthPixels, fScale, fLineHeight);
    float x = s_fMaxPrintedXCoord = fXOffset;
    float y = s_fLastPrintedYHeight = fYOffset;
    if (uFormat & ASURA_TEXTFORMAT_RELATIVETORECT) {
        if (uFormat & ASURA_TEXTFORMAT_WORDWRAP)
            x = 0.0f;
        x += xClipPixelRect.MinX;
        y += xClipPixelRect.MinY;
    }
    if (uFormat & ASURA_TEXTFORMAT_VERTICALCENTREJUSTIFIED) {
        if (uFormat & ASURA_TEXTFORMAT_RELATIVETORECT)
            y += 0.5f * (fRectHeightPixels - fTextHeight);
        else
            y -= 0.5f * fTextHeight;
    }
    if (uFormat & ASURA_TEXTFORMAT_VERTICALBOTTOMJUSTIFIED) {
        if (uFormat & ASURA_TEXTFORMAT_RELATIVETORECT)
            y += fRectHeightPixels - fTextHeight;
        else
            y -= fTextHeight;
        s_fLastPrintedYHeight = y;
    }

    const wchar_t *wszLeftToPrint = pcString;
    const wchar_t *wszNextBit;
    bool bStringEnded = false;
    while (!bStringEnded) {
        float fLineWidth;
        int iNumWordsRemaining;
        bool bPrintHyphen;
        wszNextBit = FindSplitPoint_Unscaled(wszLeftToPrint,
                                             (uFormat & ASURA_TEXTFORMAT_WORDWRAP) ? fRectWidthPixels : 1e30f, fScale,
                                             &fLineWidth, &iNumWordsRemaining, &bPrintHyphen);
        bStringEnded = *wszNextBit == 0;

        float fStartX = x;
        float fEndY = y + fCharacterHeight;
        if (uFormat & ASURA_TEXTFORMAT_CENTREJUSTIFIED) {
            if (uFormat & ASURA_TEXTFORMAT_RELATIVETORECT)
                fStartX = x + 0.5f * (fRectWidthPixels - fLineWidth);
            else
                fStartX = x - 0.5f * fLineWidth;
        }
        if (uFormat & ASURA_TEXTFORMAT_RIGHTJUSTIFIED) {
            if (uFormat & ASURA_TEXTFORMAT_RELATIVETORECT)
                fStartX += fRectWidthPixels - fLineWidth;
            else
                fStartX -= fLineWidth;
        }

        float fWordSpacingRemaining;
        if ((uFormat & ASURA_TEXTFORMAT_FULLYJUSTIFIED) && iNumWordsRemaining > 1 && !bStringEnded &&
            wszNextBit[-1] != '\n')
            fWordSpacingRemaining = fRectWidthPixels - fLineWidth;
        else {
            fWordSpacingRemaining = 0.0f;
            iNumWordsRemaining = 0;
        }

        if (y <= xClipPixelRect.MaxY && fEndY >= xClipPixelRect.MinY) {
            bool bPrevCharWasSpace = false;
            float fSpacingForLastChar = 0.0f;
            const Asura_Font_GlyphPage *pxGlyphPage = 0;
            const Asura_Font_Glyph *pxThisGlyph;
            for (; wszLeftToPrint < wszNextBit && fStartX <= xClipPixelRect.MaxX; wszLeftToPrint++) {
                wchar_t wCurChar = *wszLeftToPrint;
                if (wCurChar == L'\n')
                    continue;
                pxThisGlyph = pxFont->GetGlyphData(wCurChar, uFormat, &pxGlyphPage);
                if (!pxThisGlyph)
                    continue;

                fStartX += fSpacingForLastChar;
                bool bSpace = wCurChar == L' ';
                if (bSpace && !bPrevCharWasSpace && fWordSpacingRemaining) {
                    float fAdditionalSpacing;
                    if (--iNumWordsRemaining > 1)
                        fAdditionalSpacing = (float)RoundToInt(fWordSpacingRemaining / (float)iNumWordsRemaining);
                    else
                        fAdditionalSpacing = (float)(int)fWordSpacingRemaining;
                    fStartX += fAdditionalSpacing;
                    fWordSpacingRemaining -= fAdditionalSpacing;
                }
                bPrevCharWasSpace = bSpace;

                if (!(uFormat & ASURA_TEXTFORMAT_DONTRENDER)) {
                    if (s_bNextGlyphRequiresProjectRender)
                        bDrawnAnything |= Project_PrintChar(&xClipPixelRect, fStartX, y, fGlyphScale, uColour,
                                                            wCurChar);
                    else
                        bDrawnAnything |= PrintChar(&xClipPixelRect, fStartX, y, fScale, uColour, pxThisGlyph,
                                                    pxGlyphPage);
                }
                fStartX += GetWidthOfChar_Unscaled(wCurChar, fScale);
                fSpacingForLastChar = GetCharSpacing(wCurChar, wszLeftToPrint[1], fScale);
            }

            if (bPrintHyphen) {
                pxThisGlyph = pxFont->GetGlyphData(L'-', uFormat, &pxGlyphPage);
                fStartX += GetCharSpacing(wszLeftToPrint[-1], L'-', fScale);
                if (!(uFormat & ASURA_TEXTFORMAT_DONTRENDER)) {
                    if (s_bNextGlyphRequiresProjectRender)
                        bDrawnAnything |= Project_PrintChar(&xClipPixelRect, fStartX, y, fGlyphScale, uColour, L'-');
                    else
                        bDrawnAnything |= PrintChar(&xClipPixelRect, fStartX, y, fScale, uColour, pxThisGlyph,
                                                    pxGlyphPage);
                }
                fStartX += GetWidthOfChar_Unscaled(L'-', fScale);
            }
            s_fLastPrintedXCoord = fStartX;
            if (s_fMaxPrintedXCoord < fStartX)
                s_fMaxPrintedXCoord = fStartX;
        }
        y += fLineHeight;
        wszLeftToPrint = wszNextBit;
    }

    if (!(uFormat & ASURA_TEXTFORMAT_VERTICALBOTTOMJUSTIFIED))
        s_fLastPrintedYHeight = y;

    const Asura_ViewingArea *pxViewingArea = Asura_Camera::GetViewingArea();
    if ((uFormat & 0x10) && pxViewingArea) {
        s_fLastPrintedYHeight -= pxViewingArea->YOffset * (float)Asura_Viewport::Height;
        s_fLastPrintedYHeight /= pxViewingArea->Height * (float)Asura_Viewport::Height;
        s_fLastPrintedXCoord -= pxViewingArea->XOffset * (float)Asura_Viewport::Width;
        s_fLastPrintedXCoord /= pxViewingArea->Width * (float)Asura_Viewport::Width;
        s_fMaxPrintedXCoord -= pxViewingArea->XOffset * (float)Asura_Viewport::Width;
        s_fMaxPrintedXCoord /= pxViewingArea->Width * (float)Asura_Viewport::Width;
    }
    if (uFormat & ASURA_TEXTFORMAT_RELATIVEPOSITION) {
        s_fLastPrintedYHeight /= (float)Asura_Viewport::Height;
        s_fLastPrintedXCoord /= (float)Asura_Viewport::Width;
        s_fMaxPrintedXCoord /= (float)Asura_Viewport::Width;
    }
    return bDrawnAnything;
}

// The height a string would take in the clip rectangle.
float Asura_Font_System::GetHeightOfText(const wchar_t *pcString, const Asura_Bounding_Rectangle *pxClipRect,
                                         const float fLineSpacing, float fScale, const unsigned int uFormat)
{
    if (!s_bAnyFontHasLoaded || !pcString)
        return 0.0f;

    fScale *= GetInlinedScaleFactor(pcString);
    fScale *= s_apxFontStorage[s_iCurrentFontID]->m_fFontScale;
    float fPlatformYScale = s_bUsePlatformYScaleFactor ? GetPlatformYScaleFactor() : 1.0f;
    float fCharacterHeight = fPlatformYScale * (fScale * s_apxFontStorage[s_iCurrentFontID]->m_fFontHeight);
    float fLineHeight = fCharacterHeight * fLineSpacing;

    Asura_Bounding_Rectangle xClipPixelRect;
    float fXOffset = 0.0f;
    float fYOffset = 0.0f;
    GetPixelClipRectAndScaleOffsets(xClipPixelRect, fXOffset, fYOffset, pxClipRect, uFormat);
    float fRectWidthPixels = xClipPixelRect.MaxX - xClipPixelRect.MinX;
    float fRectHeightPixels = xClipPixelRect.MaxY - xClipPixelRect.MinY;
    if (fRectWidthPixels <= 0.0f || fRectHeightPixels <= 0.0f)
        return 0.0f;

    float fTextHeight = GetTextHeight(pcString, uFormat, fCharacterHeight, fRectWidthPixels, fScale, fLineHeight);
    const Asura_ViewingArea *pxViewingArea = Asura_Camera::GetViewingArea();
    if ((uFormat & 0x10) && pxViewingArea) {
        fTextHeight -= pxViewingArea->YOffset * (float)Asura_Viewport::Height;
        fTextHeight /= pxViewingArea->Height * (float)Asura_Viewport::Height;
    }
    if (uFormat & ASURA_TEXTFORMAT_RELATIVEPOSITION)
        fTextHeight /= (float)Asura_Viewport::Height;
    return fTextHeight;
}

float Asura_Font_System::GetFontHeight()
{
    const Asura_Font *pxFont = s_apxFontStorage[s_iCurrentFontID];
    if (pxFont) {
        float fPlatformYScale = s_bUsePlatformYScaleFactor ? GetPlatformYScaleFactor() : 1.0f;
        return fPlatformYScale * (pxFont->m_fFontScale * pxFont->GetFontHeight());
    }
    return 0.0f;
}

// Spacing between two characters: the font's kerning for the pair, plus the project's spacing.
float Asura_Font_System::GetCharSpacing(wchar_t wChar, wchar_t wNextChar, float fScale)
{
    float fSpacing = 0.0f;
    const Asura_Font *pxFont = s_apxFontStorage[s_iCurrentFontID];
    const Asura_Font_KerningData *pxKerningData = pxFont ? pxFont->m_pxKerningData : 0;
    if (pxKerningData) {
        const Asura_Font_Glyph *pxCurCharGlyph = pxFont->GetGlyphData(wChar, 0, 0);
        if (pxCurCharGlyph) {
            unsigned int uIdx = pxCurCharGlyph->usKerningIndex;
            if (uIdx != 0xffff) {
                pxKerningData += uIdx;
                unsigned int uNumKerningValues = pxKerningData->usCount;
                pxKerningData++;
                for (; uNumKerningValues; uNumKerningValues--) {
                    if (pxKerningData[0].wFollowingChar == wNextChar) {
                        float fKernAmount = (float)pxKerningData[1].sKernAmount;
                        fSpacing += fKernAmount * fScale;
                        break;
                    }
                    pxKerningData += 2;
                }
            }
        }
    }
    fSpacing += Project_GetCharSpacing(wChar, wNextChar, fScale);
    return fSpacing;
}

// Takes a loaded font into the first free slot and makes it current.
bool Asura_Font_System::StoreFontDetails(Asura_Font *pxFont)
{
    int iFree = -1;
    for (int i = 0; i < 2; i++) {
        if (!s_apxFontStorage[i]) {
            iFree = i;
            break;
        }
    }
    if (iFree >= 0) {
        s_apxFontStorage[iFree] = pxFont;
        s_bAnyFontHasLoaded = true;
        s_iCurrentFontID = iFree;
        return true;
    }
    return false;
}

bool Asura_Font_System::StoreKerningData(Asura_Font_KerningData *pxKerningData, unsigned int uNumEntries)
{
    s_apxFontStorage[s_iCurrentFontID]->m_pxKerningData = pxKerningData;
    return true;
}

void Asura_Font_System::SetFont(int iFont)
{
    if (iFont != -1 && s_apxFontStorage[iFont])
        s_iCurrentFontID = iFont;
    else
        s_iCurrentFontID = 0;
}

// The slot of the font loaded from the named file, or -1.
inline int Asura_Font_System::FindFontInternal(const char *szName)
{
    for (int i = 0; i < 2; i++) {
        if (s_apxFontStorage[i] && !stricmp(szName, s_apxFontStorage[i]->m_szFileName))
            return i;
    }
    return -1;
}

int Asura_Font_System::GetFontHandle(const char *szName)
{
    return FindFontInternal(szName);
}

ASURA_TRANSLUCENCY_MODE Asura_Font_System::SetTranslucencyMode(ASURA_TRANSLUCENCY_MODE eNewMode)
{
    ASURA_TRANSLUCENCY_MODE eOldMode = s_eTranslucencyMode;
    s_eTranslucencyMode = eNewMode;
    return eOldMode;
}

Asura_Font::Asura_Font()
{
    m_pxGlyphPages = 0;
    m_pxKerningData = 0;
    m_fFontScale = 1.0f;
}

Asura_Font::~Asura_Font()
{
    delete[] m_pxKerningData;
    delete[] m_pxGlyphPages;
}

// A character's glyph and the page holding it (upper case if the format asks), or the project's glyph. Unsupported
// characters fall back to the project's replacement character.
const Asura_Font_Glyph *Asura_Font::GetGlyphData(wchar_t wcThisChar, unsigned int uFormat,
                                                 const Asura_Font_GlyphPage **ppxGlyphPage) const
{
    if (!wcThisChar)
        return 0;
    const Asura_Font_Glyph *pxThisGlyph = Asura_Font_System::Project_GetGlyphData(wcThisChar, uFormat, ppxGlyphPage);
    if (pxThisGlyph)
        return pxThisGlyph;

    if ((uFormat & 0x200) && wcThisChar >= L'a' && wcThisChar <= L'z')
        wcThisChar += (wchar_t)(L'A' - L'a');

    for (const Asura_Font_GlyphPage *pxThisPage = m_pxGlyphPages; pxThisPage < m_pxGlyphPages + m_uNumGlyphPages;
         pxThisPage++) {
        if (wcThisChar >= pxThisPage->m_wcRangeMin && wcThisChar <= pxThisPage->m_wcRangeMax) {
            if (pxThisPage->m_uNumChars == (unsigned int)(pxThisPage->m_wcRangeMax - pxThisPage->m_wcRangeMin + 1) ||
                wcThisChar == pxThisPage->m_wcRangeMin) {
                if (ppxGlyphPage)
                    *ppxGlyphPage = pxThisPage;
                return pxThisPage->m_pxGlyphArray + wcThisChar - pxThisPage->m_wcRangeMin;
            }
            if (wcThisChar == pxThisPage->m_wcRangeMax) {
                if (ppxGlyphPage)
                    *ppxGlyphPage = pxThisPage;
                return &pxThisPage->m_pxGlyphArray[(wchar_t)(pxThisPage->m_uNumChars - 1)];
            }
            unsigned int uSearchStart = 0;
            unsigned int uSearchEnd = pxThisPage->m_uNumChars - 1;
            do {
                unsigned int uSearchPos = (uSearchEnd + uSearchStart) >> 1;
                if (wcThisChar == pxThisPage->m_pxGlyphArray[uSearchPos].wcThisChar) {
                    if (ppxGlyphPage)
                        *ppxGlyphPage = pxThisPage;
                    return &pxThisPage->m_pxGlyphArray[(wchar_t)uSearchPos];
                }
                if (pxThisPage->m_pxGlyphArray[uSearchPos].wcThisChar > wcThisChar)
                    uSearchEnd = uSearchPos;
                if (pxThisPage->m_pxGlyphArray[uSearchPos].wcThisChar <= wcThisChar)
                    uSearchStart = uSearchPos;
            } while (uSearchEnd - uSearchStart > 1);
        }
    }

    if (wcThisChar == '\r')
        return 0;
    wchar_t wcUnsupportedCharacterGlyph = Asura_Font_System::Project_GetUnsupportedGlyphReplacementCharacter();
    if (wcUnsupportedCharacterGlyph)
        return GetGlyphData(wcUnsupportedCharacterGlyph, uFormat, ppxGlyphPage);
    return 0;
}

float Asura_Font::GetFontHeight() const
{
    return m_fFontHeight;
}
