#ifndef ASURA_DEBUGTEXT_H
#define ASURA_DEBUGTEXT_H

// Debug text block: character cell, colour, format flags, text.
class Asura_DebugTextBlock {
public:
    unsigned int uX;                                // 0x00 character column
    unsigned int uY;                                // 0x04 character row
    unsigned int uColour;                           // 0x08 colour
    int iFormatFlags;                               // 0x0C bit 0 right-align, bit 1 centre, bits 16..23 an ID, 24..31 a frame count
    char *szText;                                   // 0x10 the text, in the shared buffer
};

//-----------------------------------------------------------------------------
// Purpose: On-screen debug text; up to 32 blocks in a shared 1 KB buffer, drawn with the debug font.
//-----------------------------------------------------------------------------
class Asura_DebugText {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void AddTextBlock(const unsigned int uX, const unsigned int uY, const unsigned int uColour, const int iFormatFlags,
                             const char *szFormat, ...);
    static void RenderAll();

    static int s_iFontTextureIndex;
    static unsigned int s_uNumTextBlocksUsed;
    static Asura_DebugTextBlock s_axDebugTextBlocks[32];
    static unsigned int s_uNumCharsUsed;
    static char s_acTextBuffer[1024];
};

#endif
