// Wii system (boot ROM) font. Loaded into a 32-byte aligned buffer sized for its encoding; strings are drawn as
// textured quads in 1/16 units through vertex format 7.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Wii_ROMFont.h"
#include "Asura_GX.h"
#include "Asura_GX_Texture_Management.h"
#include "RVL_OS.h"
#include "RVL_GX.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

OSFontHeader *Asura_Wii_ROMFont::s_pxFontData;
void *Asura_Wii_ROMFont::s_pvLastSheet;
short Asura_Wii_ROMFont::s_sFontSize = -1;
short Asura_Wii_ROMFont::s_sFontSpace = -1;

// NOTE: each allocation is stored through its own local in each branch, as the original build needs.
void Asura_Wii_ROMFont::Initialise()
{
    if (OSGetFontEncode() == 1) {
        void *pvData = memalign(32, 0x120f00);
        s_pxFontData = (OSFontHeader *)pvData;
    } else {
        void *pvData = memalign(32, 0x20120);
        s_pxFontData = (OSFontHeader *)pvData;
    }
    if (!s_pxFontData)
        OSPanic(__FILE__, 59, "Ins. memory to load ROM font.");
    if (!OSInitFont(s_pxFontData))
        OSPanic(__FILE__, 63, "ROM font is available in boot ROM ver 0.8 or later.");
    s_sFontSize = s_pxFontData->cellWidth * 16;
    s_sFontSpace = -16;
}

void Asura_Wii_ROMFont::SetSize(short sSize, short sSpace)
{
    s_sFontSize = sSize * 16;
    s_sFontSpace = sSpace * 16;
}

void Asura_Wii_ROMFont::DrawFontChar(int iX, int iY, int iZ, int iTexX, int iTexY)
{
    short posLeft = (short)iX;
    short posRight = (short)(posLeft + s_sFontSize);
    short posTop = (short)(iY - s_pxFontData->ascent * s_sFontSize / s_pxFontData->cellWidth);
    short posBottom = (short)(iY + s_pxFontData->descent * s_sFontSize / s_pxFontData->cellWidth);

    short texLeft = (short)iTexX;
    short texRight = (short)(iTexX + s_pxFontData->cellWidth);
    short texTop = (short)iTexY;
    short texBottom = (short)(iTexY + s_pxFontData->cellHeight);

    GXBegin(GX_QUADS, GX_VTXFMT7, 4);
    GXPosition3s16(posLeft, posTop, (short)iZ);
    GXTexCoord2s16(texLeft, texTop);
    GXPosition3s16(posRight, posTop, (short)iZ);
    GXTexCoord2s16(texRight, texTop);
    GXPosition3s16(posRight, posBottom, (short)iZ);
    GXTexCoord2s16(texRight, texBottom);
    GXPosition3s16(posLeft, posBottom, (short)iZ);
    GXTexCoord2s16(texLeft, texBottom);
    GXEnd();
}

// Draws the string at the given position (newlines and tabs move the pen) and returns its width in pixels.
// NOTE: the locals are declared in this order, as the original build needs.
int Asura_Wii_ROMFont::RenderString(short sX, short sY, short sZ, const char *szString)
{
    Mtx mtx;
    long cx;
    long width;
    void *image;
    long xChar;
    long yChar;

    if (!Asura_GX::ReadyToDraw())
        return 0;
    Asura_GX::Set3DProjection(false, false);
    s_pvLastSheet = 0;

    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_POS, GX_POS_XYZ, GX_S16, 4);
    GXSetVtxAttrFmt(GX_VTXFMT7, GX_VA_TEX0, GX_TEX_ST, GX_S16, 0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetNumChans(0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);

    sX *= 16;
    sY *= 16;
    sZ *= 16;
    cx = 0;
    while (*szString) {
        if (*szString == '\n') {
            cx = 0;
            szString++;
            sY = sY + s_pxFontData->leading * s_sFontSize / s_pxFontData->cellWidth;
            continue;
        }
        if (*szString == '\t') {
            szString++;
            cx += (s_sFontSize + s_sFontSpace) * 8;
            cx -= cx % ((s_sFontSize + s_sFontSpace) * 8);
            continue;
        }
        szString = OSGetFontTexture(szString, &image, &xChar, &yChar, &width);
        if (s_pvLastSheet != image) {
            GXTexObj texObj;
            Mtx scale;
            s_pvLastSheet = image;
            GXInitTexObj(&texObj, image, s_pxFontData->sheetWidth, s_pxFontData->sheetHeight, s_pxFontData->sheetFormat,
                         GX_CLAMP, GX_CLAMP, GX_FALSE);
            GXInitTexObjLOD(&texObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
            GXLoadTexObj(&texObj, GX_TEXMAP0);
            PSMTXScale(scale, 1.0f / s_pxFontData->sheetWidth, 1.0f / s_pxFontData->sheetHeight, 1.0f);
            GXLoadTexMtxImm(scale, GX_TEXMTX0, GX_MTX2x4);
            GXSetNumTexGens(1);
            GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0, GX_FALSE, 125);
            GXSetNumTevStages(1);
            GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        }
        DrawFontChar(sX + cx, sY, sZ, xChar, yChar);
        cx += s_sFontSize * width / s_pxFontData->cellWidth + s_sFontSpace;
    }

    PSMTXIdentity(mtx);
    GXLoadTexMtxImm(mtx, GX_TEXMTX0, GX_MTX2x4);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    Asura_GX_Texture_Management::SetTextureIndex(0, -1);
    return (cx + 15) / 16;
}
