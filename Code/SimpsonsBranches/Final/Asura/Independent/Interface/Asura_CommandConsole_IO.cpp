// Default command-console display. Slides down over the screen on its background texture; shows the output lines and
// the input line with a cursor; scrolls; splits long lines to fit the font.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the deleting destructor frees with free()
#include "Asura_CommandConsole_IO.h"
#include "Asura_CommandConsole.h"
#include "Asura_Texture_Management.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Render.h"
#include "Asura_Font_System.h"
#include "Asura_Font.h"
#include "Asura_Viewport.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static const char *CONSOLE_TEXTURE_NAME = "\\console\\consbk.dds";

// Selects the console font (handle looked up from the name on first use; 0 if none).
static inline void SelectConsoleFont(Asura_CommandConsole_IO_Default *pxIO)
{
    if (pxIO->m_iFontHandle == -1) {
        if (pxIO->m_szFontName) {
            pxIO->m_iFontHandle = Asura_Font_System::GetFontHandle(pxIO->m_szFontName);
            if (pxIO->m_iFontHandle == -1)
                pxIO->m_iFontHandle = 0;
        } else {
            pxIO->m_iFontHandle = 0;
        }
    }
    Asura_Font_System::SetFont(pxIO->m_iFontHandle);
}

static inline bool IsTextureLoaded(int iTextureIdx)
{
    if (iTextureIdx == -1)
        return false;
    return Asura_Texture_Management::Loaded[iTextureIdx] > 0;
}

static inline bool IsFontValid(int iFontHandle)
{
    bool bValid = false;
    if (iFontHandle != -1 && Asura_Font_System::s_apxFontStorage[iFontHandle])
        bValid = true;
    return bValid;
}

// The console font's height scaled by its font scale.
static inline float ScaledFontHeight(const Asura_CommandConsole_IO_Default *pxIO)
{
    return pxIO->m_fFontScale * Asura_Font_System::GetFontHeight();
}

Asura_CommandConsole_IO_Default::Asura_CommandConsole_IO_Default()
{
    m_bDown = false;
    m_bDisplayInputBuffer = false;
    m_fPosY = 0.0f;
    m_fDestY = 0.0f;
    m_uFirstLineToDisplay = 0;
    m_fBorderX = 0.25f;
    m_iTextureIdx = -2;
    m_uBackgroundColour = 0xc0ffffff;
    m_iFontHandle = -1;
    m_fFontScale = 0.75f;
    m_szFontName = 0;
    m_fTimeUntilNextBlink = 0.65f;
    m_fDurationOfCurBlink = 0.0f;
}

void Asura_CommandConsole_IO_Default::Render()
{
    if (!m_fPosY)
        return;
    if (m_iTextureIdx == -2) {
        bool bWasNew;
        m_iTextureIdx = Asura_Texture_Management::AddTextureWithResetGroup(
            CONSOLE_TEXTURE_NAME, Asura_Texture_Management::s_uCurResetGroup, &bWasNew);
        if (bWasNew) {
            Asura_Texture_Management::LoadTextures();
            if (!IsTextureLoaded(m_iTextureIdx)) {
                Asura_Texture_Management::DestroyTexture(m_iTextureIdx);
                m_iTextureIdx = -1;
            }
        }
    }
    Asura_Overlay_Quad &xQuad = Asura_Render::Overlay;
    xQuad.Colour = m_uBackgroundColour;
    xQuad.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
    xQuad.TextureIndex = m_iTextureIdx;
    xQuad.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, m_fPosY);
    float fProportionVisible = m_fPosY / (float)Asura_Viewport::Height;
    xQuad.SetRectUV(0.0f, 1.0f - fProportionVisible, 1.0f, fProportionVisible);
    xQuad.Render(true);
    Asura_Render::Platform_FlushDisplay();

    const wchar_t *wszInput;
    unsigned int uCursorPos;
    Asura_CommandConsole::GetInputBfrInfo(&wszInput, &uCursorPos);
    const wchar_t *const *pwszOutput;
    unsigned int uFirstOutputLine, uNumOutputLines;
    Asura_CommandConsole::GetOutputBfrInfo(&pwszOutput, &uFirstOutputLine, &uNumOutputLines);
    SelectConsoleFont(this);
    float fWidthOfSpace = Asura_Font_System::GetWidthOfChar(L' ', m_fFontScale);
    float fFontHeight = ScaledFontHeight(this);
    float fY = m_fPosY - (2.0f + fFontHeight);
    if (fY + fFontHeight >= 0.0f) {
        if (m_bDisplayInputBuffer) {
            Asura_Font_System::Print(m_fBorderX * fWidthOfSpace, fY, m_fFontScale, 0xffffffff, 0x1002, L"> %s",
                                     wszInput);
            if (m_fDurationOfCurBlink) {
                Asura_Font_System::Print(m_fBorderX * fWidthOfSpace + Asura_Font_System::GetWidthOfString(L"> ", m_fFontScale,
                                                                                                    0xffffffff) +
                                             Asura_Font_System::GetWidthOfString(wszInput, m_fFontScale, uCursorPos),
                                         fY, m_fFontScale, 0xffef2222, 2, L"|");
            }
        }
        if (uNumOutputLines) {
            unsigned int uDisplayLines = uNumOutputLines < 14 ? uNumOutputLines : 14;
            unsigned int uLine = uFirstOutputLine + m_uFirstLineToDisplay + (uDisplayLines - 1);
            if (uLine >= 64)
                uLine -= 64;
            if (m_bDisplayInputBuffer)
                fY -= 2.0f * fFontHeight;
            while (fY >= 0.0f) {
                Asura_Font_System::Print(m_fBorderX * fWidthOfSpace, fY, m_fFontScale, 0xffffffff, 2, pwszOutput[uLine]);
                if (uLine == uFirstOutputLine)
                    break;
                uLine = uLine == 0 ? 63 : uLine - 1;
                fY -= fFontHeight;
            }
        }
    }
    Asura_Render::Platform_FlushDisplay();
}

void Asura_CommandConsole_IO_Default::Reset()
{
    if (m_iTextureIdx != -1)
        m_iTextureIdx = -2;
    m_iFontHandle = -1;
    m_bDown = false;
    m_fPosY = 0.0f;
    m_fDestY = 0.0f;
}

void Asura_CommandConsole_IO_Default::Scroll(bool bDown,  bool bToEnd)
{
    unsigned int uNumOutputLines;
    Asura_CommandConsole::GetOutputBfrInfo(0, 0, &uNumOutputLines);
    int iDelta;
    if (bDown) {
        unsigned int uMaxFirstLine = uNumOutputLines > 14 ? uNumOutputLines - 14 : 0;
        unsigned int uRemaining = uMaxFirstLine - m_uFirstLineToDisplay;
        iDelta = uRemaining > 10 ? 10 : uRemaining;
    } else {
        iDelta = -(int)(m_uFirstLineToDisplay > 10 ? 10 : m_uFirstLineToDisplay);
    }
    m_uFirstLineToDisplay += iDelta;
}

void Asura_CommandConsole_IO_Default::SetDown(bool bDown, bool bInstantTransition)
{
    m_bDown = bDown;
    float fFullyDown = Asura_Maths::Min(400.0f, (float)Asura_Viewport::Height);
    m_fDestY = bDown ? fFullyDown : 0.0f;
    if (bInstantTransition)
        m_fPosY = m_fDestY;
    if (bDown)
        m_bDisplayInputBuffer = true;
}

void Asura_CommandConsole_IO_Default::SetPartiallyDown(unsigned int uNumLines, bool bInstantTransition)
{
    Asura_Font *pxFont = Asura_Font_System::s_apxFontStorage[m_iFontHandle];
    if (!pxFont)
        return;
    m_bDown = false;
    if (uNumLines) {
        m_fDestY = m_fFontScale * ((float)uNumLines * pxFont->GetFontHeight());
        m_fDestY += 2.0f;
    } else {
        m_fDestY = 0.0f;
    }
    if (bInstantTransition)
        m_fPosY = m_fDestY;
    if (uNumLines)
        m_bDisplayInputBuffer = false;
}

void Asura_CommandConsole_IO_Default::Update()
{
    float fFrameTime = Asura_Timers::GetFrameTime();
    m_fDestY = Asura_Maths::Min(m_fDestY, (float)Asura_Viewport::Height);
    float fDestY = m_fDestY;
    if (m_fPosY > fDestY)
        m_fPosY = Asura_Maths::Max(fDestY, m_fPosY - 800.0f * fFrameTime);
    else if (m_fPosY < fDestY)
        m_fPosY = Asura_Maths::Min(fDestY, m_fPosY + 800.0f * fFrameTime);
    if (m_fPosY > 0.0f) {
        if (m_fDurationOfCurBlink) {
            m_fDurationOfCurBlink -= fFrameTime;
            if (m_fDurationOfCurBlink <= 0.0f) {
                m_fDurationOfCurBlink = 0.0f;
                m_fTimeUntilNextBlink = 0.65f;
            }
        } else {
            m_fTimeUntilNextBlink -= fFrameTime;
            if (m_fTimeUntilNextBlink <= 0.0f) {
                m_fDurationOfCurBlink = 0.2f;
                m_fTimeUntilNextBlink = 0.0f;
            }
        }
    }
}

void Asura_CommandConsole_IO_Default::SetFont(const char *szFontName)
{
    m_szFontName = (char *)szFontName;
    m_iFontHandle = -1;
}

bool Asura_CommandConsole_IO_Default::SetFont(int iHandle)
{
    if (IsFontValid(iHandle)) {
        m_iFontHandle = iHandle;
        return true;
    }
    return false;
}

wchar_t *Asura_CommandConsole_IO_Default::GetLineSplitPoint(const wchar_t *wszLine)
{
    SelectConsoleFont(this);
    float fWidthOfSpace = Asura_Font_System::GetWidthOfChar(L' ', m_fFontScale);
    float fTemp;
    int iTemp;
    return Asura_Font_System::FindSplitPoint(wszLine, (float)Asura_Viewport::Width - 2.0f * m_fBorderX * fWidthOfSpace,
                                             m_fFontScale, fTemp, iTemp);
}
