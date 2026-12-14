#ifndef ASURA_WII_ROMFONT_H
#define ASURA_WII_ROMFONT_H

#include "RVL_OS.h"
// Draws text with the Wii's built-in system (IPL) font, a character at a time from the font's texture sheets.
class Asura_Wii_ROMFont {
public:
    static void Initialise();
    static void SetSize(short sSize, short sSpace);
    static void DrawFontChar(int iX, int iY, int iZ, int iTexX, int iTexY);   // iTexX / iTexY: the character's texel position in its sheet
    static int RenderString(short sX, short sY, short sZ, const char *szString);

    static OSFontHeader *s_pxFontData;
    static void *s_pvLastSheet;
    static short s_sFontSize;
    static short s_sFontSpace;
};

#endif
