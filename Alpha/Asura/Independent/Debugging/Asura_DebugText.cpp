// On-screen debug text. Up to 32 formatted blocks in a 1 KB buffer, drawn char by char through the shared overlay
// quad from a 16 x 16-cell font texture (10 x 14 pixel characters). Blocks with frames left are re-added after
// rendering.
#include "Asura_DebugText.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Render.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_TextureManagement.h"
#include "Asura_RoundToInt.h"   // the symmetric rounding
#include "MSL_stdarg.h"

extern "C" unsigned long strlen(const char *pcString);
// va_list form of the formatted print.
unsigned int Asura_PrintfToBfr(char *szBfr, const char *szFormat, va_list xArgs, unsigned int uMaxChars, bool bForceNul);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Font texture, text blocks and their shared character buffer.
static char *FontFilename = "\\tools\\font.dds";

int Asura_DebugText::s_iFontTextureIndex;
unsigned int Asura_DebugText::s_uNumTextBlocksUsed;
Asura_DebugTextBlock Asura_DebugText::s_axDebugTextBlocks[32];
unsigned int Asura_DebugText::s_uNumCharsUsed;
char Asura_DebugText::s_acTextBuffer[1024];

void Asura_DebugText::Initialise()
{
    s_iFontTextureIndex = Asura_Texture_Management::AddTextureWithResetGroup(FontFilename, 1, 0);
    s_uNumTextBlocksUsed = 0;
    s_uNumCharsUsed = 0;
}

void Asura_DebugText::Shutdown()
{
    s_uNumTextBlocksUsed = 0;
    s_uNumCharsUsed = 0;
}

void Asura_DebugText::Reset()
{
    Shutdown();
    Initialise();
}

// Adds a formatted text block at a character cell. A block ID in the flags (bits 16..23) replaces the block with
// that ID; top byte = frames to show it for (at least one).
void Asura_DebugText::AddTextBlock(const unsigned int uX, const unsigned int uY, const unsigned int uColour,
                                   const int iFormatFlags, const char *szFormat, ...)
{
    unsigned int uiRequestedID = iFormatFlags & 0x00FF0000;
    unsigned int uiBlockToUse = s_uNumTextBlocksUsed;
    if (uiRequestedID) {
        for (uiBlockToUse = 0; uiBlockToUse < s_uNumTextBlocksUsed; uiBlockToUse++) {
            // NOTE: stored flags masked in place (no copy), as the game does.
            unsigned int uiBlockID = s_axDebugTextBlocks[uiBlockToUse].iFormatFlags &= 0x00FF0000;
            if (uiBlockID == uiRequestedID)
                break;
        }
    }
    if (s_uNumTextBlocksUsed == 32)
        return;
    int iNumCharsRemaining = 1024 - s_uNumCharsUsed;
    if (iNumCharsRemaining == 0)
        return;
    va_list ap;
    va_start(ap, szFormat);
    Asura_PrintfToBfr(&s_acTextBuffer[s_uNumCharsUsed], szFormat, ap, iNumCharsRemaining, true);
    s_axDebugTextBlocks[uiBlockToUse].uX = uX;
    s_axDebugTextBlocks[uiBlockToUse].uY = uY;
    if (iFormatFlags & 0xFF000000)
        s_axDebugTextBlocks[uiBlockToUse].iFormatFlags = iFormatFlags;
    else
        s_axDebugTextBlocks[uiBlockToUse].iFormatFlags = iFormatFlags | 0x01000000;
    s_axDebugTextBlocks[uiBlockToUse].uColour = uColour;
    s_axDebugTextBlocks[uiBlockToUse].szText = &s_acTextBuffer[s_uNumCharsUsed];
    s_uNumCharsUsed += strlen(s_axDebugTextBlocks[uiBlockToUse].szText) + 1;
    if (uiBlockToUse == s_uNumTextBlocksUsed)
        s_uNumTextBlocksUsed++;
}

// Draws every block (right-aligned or centred if its flags say so), empties the buffer, re-adds the blocks with
// frames left.
void Asura_DebugText::RenderAll()
{
    Asura_Render::Platform_AllowFullScreenRendering();
    Asura_Render::Overlay.m_bNonRotated = true;
    unsigned int uNumTextBlocks = s_uNumTextBlocksUsed;
    while (s_uNumTextBlocksUsed) {
        Asura_DebugTextBlock *pxTextBlock = &s_axDebugTextBlocks[--s_uNumTextBlocksUsed];
        float fX = 10.0f * (float)pxTextBlock->uX;
        float fY = 14.0f * (float)pxTextBlock->uY;
        if (pxTextBlock->iFormatFlags) {
            int iLengthOfString = strlen(pxTextBlock->szText);
            if (pxTextBlock->iFormatFlags & 1)
                fX -= 10.0f * (float)iLengthOfString;
            else if (pxTextBlock->iFormatFlags & 2)
                fX -= (10.0f * (float)iLengthOfString) / 2.0f;
        }
        Asura_Render::Overlay.Colour = pxTextBlock->uColour;
        Asura_Render::Overlay.TextureIndex = s_iFontTextureIndex;
        Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
        fX = (float)RoundToInt(fX) - 0.5f;
        fY = (float)RoundToInt(fY) - 0.5f;
        Asura_Render::Overlay.Y[0] = fY;
        Asura_Render::Overlay.Y[1] = fY;
        Asura_Render::Overlay.Y[2] = 14.0f + fY;
        Asura_Render::Overlay.Y[3] = 14.0f + fY;
        char *pcStringPtr = pxTextBlock->szText;
        while (*pcStringPtr) {
            char cChar = *pcStringPtr++;
            if (cChar != ' ') {
                float fTopLeftU = (float)((cChar & 15) * 16 + 1) / 256.0f;
                float fTopLeftV = (float)((cChar >> 4) * 16 + 1) / 256.0f;
                float fDelta = 0.0f;
                float fDeltaWidth = 10.0f / 256.0f + fDelta;
                float fDeltaHeight = 14.0f / 256.0f + fDelta;
                Asura_Render::Overlay.U[0] = fTopLeftU + fDelta;
                Asura_Render::Overlay.V[0] = fTopLeftV + fDelta;
                Asura_Render::Overlay.U[1] = fTopLeftU + fDeltaWidth;
                Asura_Render::Overlay.V[1] = fTopLeftV + fDelta;
                Asura_Render::Overlay.U[2] = fTopLeftU + fDeltaWidth;
                Asura_Render::Overlay.V[2] = fTopLeftV + fDeltaHeight;
                Asura_Render::Overlay.U[3] = fTopLeftU + fDelta;
                Asura_Render::Overlay.V[3] = fTopLeftV + fDeltaHeight;
                Asura_Render::Overlay.X[0] = fX;
                Asura_Render::Overlay.X[3] = fX;
                Asura_Render::Overlay.X[1] = 10.0f + fX;
                Asura_Render::Overlay.X[2] = 10.0f + fX;
                Asura_Render::Overlay.Render(false);
            }
            fX += 10.0f;
        }
    }
    Asura_Render::Platform_FlushDisplay();
    s_uNumCharsUsed = 0;
    // Blocks with frames left go back in with their frame count (top byte) one lower.
    for (unsigned int u = 0; u < uNumTextBlocks; u++) {
        int iFramesRemaining = s_axDebugTextBlocks[u].iFormatFlags >> 24;
        if (--iFramesRemaining) {
            s_axDebugTextBlocks[u].iFormatFlags &= 0x00FFFFFF;
            s_axDebugTextBlocks[u].iFormatFlags |= iFramesRemaining << 24;
            AddTextBlock(s_axDebugTextBlocks[u].uX, s_axDebugTextBlocks[u].uY, s_axDebugTextBlocks[u].uColour,
                         s_axDebugTextBlocks[u].iFormatFlags, s_axDebugTextBlocks[u].szText);
        }
    }
}
