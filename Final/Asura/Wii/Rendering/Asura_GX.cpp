// Wii rendering over GX. Sets up video, the command FIFO and the two external frame buffers. Counts frames queued,
// rendered and shown (retrace callbacks swap buffers as the GPU finishes them). Shows the Wii Remote strap reminder
// before the game starts. Projection, viewports, entity lights and TEV stages.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_GX.h"
#include "Asura_GX_SmoothSkin.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_Camera.h"
#include "Asura_Viewport.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Vector_2.h"
#include "Asura_Photon.h"
#include "Asura_Core.h"
#include "Asura_Thread_System.h"
#include "Asura_WiiThreadTypes.h"
#include "Asura_Wii_Input.h"
#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_Wii_NAND.h"
#include "Asura_Rumble_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_PlatformFileAccessUtils.h"
#include "Asura_TextureManagement.h"
#include "Asura_TextureAnimation.h"
#include "Asura_LocalisedText_Language.h"
#include "Asura_RoundToInt.h"
#include "RVL_GX.h"
#include "RVL_Mtx.h"
#include "RVL_OS.h"
#include "RVL_VI.h"
#include "RVL_SC.h"
#include "RVL_DVD.h"
#include "RVL_TPL.h"

extern "C" char *strcpy(char *pcDestination, const char *pcSource);
extern "C" char *strcat(char *pcDestination, const char *pcSource);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_GX::s_bFirstFrame = true;
bool Asura_GX::s_bWireFrame;
bool Asura_GX::s_bThreeD;
bool Asura_GX::s_bResetHasBeenPressed;
bool Asura_GX::s_bPowerHasBeenPressed;
bool Asura_GX::s_bFatalError;
void *Asura_GX::s_pvFrameBuffer[2];
void *Asura_GX::s_pvDefaultFifo;
GXRenderModeObj Asura_GX::s_xRenderModeObj;
float Asura_GX::s_xViewMatrix[3][4];
float Asura_GX::s_xProjMatrix[4][4];
Asura_RGBA Asura_GX::s_rgbaClearcol;
unsigned char Asura_GX::s_cTexturesLoaded;
float Asura_GX::s_fCurrentZOffset;
int Asura_GX::s_iWhiteTextureIndex = -1;

// Console variables: screen dimming count (seconds) and the end-of-frame sync switch.
static unsigned int s_uDimmingCount;
static bool s_bSyncEndOfFrame;
// Frame counts: shown (post-retrace callback), shown at the retrace, rendered (GPU), queued.
static volatile unsigned int s_uFramesShown;
static volatile unsigned int s_uFramesShown1;
static volatile unsigned int s_uFramesRendered;
static volatile unsigned int s_uFramesQueued;
// Debug switches: advance the shown count after the retrace, show a new frame only every Nth retrace, and the
// interlaced trap filter.
static bool dbg_bUsePostVSync = true;
static unsigned int dbg_u32FrameRateLock = 2;
static bool dbg_bEnableTrapDV = true;

// The draw sync tokens sent to the GPU, read back by the draw sync callback.
static const unsigned int s_uDrawSyncTokenBufferMAX = 16384;
static unsigned short s_uDrawSyncTokenCPUCnt;
static unsigned short s_uDrawSyncTokenGPUCnt;
static Asura_Mutex g_xRenderingMutex;
static unsigned int s_auDrawSyncTokenBuffer[s_uDrawSyncTokenBufferMAX];

// FIFO write positions of the queued frames. The GPU stops at each (a break point) until its frame is shown.
struct Asura_GX_FramePoints {
    Asura_GX_FramePoints() : m_uRead(0), m_uWrite(0) {}
    unsigned int GetCount() const { return (m_uWrite - m_uRead) % 1024; }
    void *Pop()
    {
        void *pvPoint = m_apvPoints[m_uRead];
        m_uRead = (m_uRead + 1) % 1024;
        return pvPoint;
    }
    // Waits while the buffer is full.
    void Push(void *pvPoint)
    {
        while ((m_uWrite + 1) % 1024 == m_uRead)
            OSYieldThread();
        m_apvPoints[m_uWrite] = pvPoint;
        m_uWrite = (m_uWrite + 1) % 1024;
    }
    void *m_apvPoints[1024];
    volatile unsigned int m_uRead;
    volatile unsigned int m_uWrite;
};
Asura_GX_FramePoints m_FramePoints;

// Sets the colour the frame buffer is cleared to.
void Asura_GX_SetClearColour(const Asura_RGBA &xColour)
{
    Asura_GX::s_rgbaClearcol = xColour;
    GXColor xClear;
    xClear.r = 255.0f * xColour.m_fR;
    xClear.g = 255.0f * xColour.m_fG;
    xClear.b = 255.0f * xColour.m_fB;
    xClear.a = 255.0f * xColour.m_fA;
    GXSetCopyClear(xClear, 0xffffff);
}

// Reports a GX verification warning.
void Asura_GX_VerifyCallback(int iLevel, unsigned long ulID, const char *pcMessage)
{
    OSReport("Level %d, Warning %03d: %s\n", iLevel, ulID, pcMessage);
}

static void DrawDoneCallback()
{
}

static void BreakCallback()
{
}

void Asura_GX::AddDrawSyncCallback(GPU_CALLBACK_TOKEN eToken)
{
    s_auDrawSyncTokenBuffer[s_uDrawSyncTokenCPUCnt] = eToken;
    s_uDrawSyncTokenCPUCnt = (s_uDrawSyncTokenCPUCnt + 1) % s_uDrawSyncTokenBufferMAX;
    GXSetDrawSync(s_uDrawSyncTokenCPUCnt);
}

// Runs the jobs of every token the GPU has passed, up to the one it has just reached.
static void DrawSyncCallback(unsigned short uTokenBuf)
{
    if (uTokenBuf >= 0x4444)
        return;
    while (s_uDrawSyncTokenGPUCnt != uTokenBuf) {
        switch (s_auDrawSyncTokenBuffer[s_uDrawSyncTokenGPUCnt]) {
        case Asura_GX::GPU_CALLBACK_TOKEN_3:
            return;
        case Asura_GX::GPU_CALLBACK_TOKEN_2:
            s_uFramesRendered++;
            break;
        case Asura_GX::GPU_CALLBACK_SMOOTHSKIN_RENDERBUFFER:
            Asura_GX_SmoothSkin_RenderBuffer::IncrementGPUPtr();
            break;
        }
        s_uDrawSyncTokenGPUCnt = (s_uDrawSyncTokenGPUCnt + 1) % s_uDrawSyncTokenBufferMAX;
    }
}

static volatile int s_iDVDCheckResult;
static volatile bool s_bDVDCheckComplete;

static void DVDCheckCallbackFunction(long lResult, DVDCommandBlock *pxBlock)
{
    s_iDVDCheckResult = lResult;
    s_bDVDCheckComplete = true;
}

static GXFifoObj *pxDefaultFifoObj;
void (*Asura_GX::s_pfnVertexFormatSetupCB)();

// Before the retrace: shows the next rendered frame (at most one every dbg_u32FrameRateLock retraces).
void Asura_GX::RetraceCallback(unsigned long ulRetraceCount)
{
    if (s_uFramesRendered != s_uFramesShown1) {
        if (dbg_u32FrameRateLock < 2 || ulRetraceCount % dbg_u32FrameRateLock == 0) {
            VISetNextFrameBuffer(s_pvFrameBuffer[s_uFramesShown1 % 2]);
            VIFlush();
            s_uFramesShown1++;
            if (!dbg_bUsePostVSync)
                RetraceCallback2(ulRetraceCount);
        }
    }
}

// After the retrace: counts the frame as shown and lets the GPU run on to the next frame's break point.
void Asura_GX::RetraceCallback2(unsigned long ulRetraceCount)
{
    if (s_uFramesShown1 != s_uFramesShown) {
        s_uFramesShown++;
        if (m_FramePoints.GetCount())
            GXEnableBreakPt(m_FramePoints.Pop());
        else
            GXDisableBreakPt();
    }
}

void Asura_GX::InitVertexFormats()
{
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGB, GX_RGB565, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_S16, 10);
    GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XYZ, GX_S16, 10);
    GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_NRM, GX_NRM_XYZ, GX_S16, 14);
    GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_TEX0, GX_TEX_ST, GX_S16, 10);
    GXSetVtxAttrFmt(GX_VTXFMT2, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT2, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT2, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT3, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT3, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT3, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT3, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_TEX0, GX_TEX_ST, GX_S16, 10);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT6, GX_VA_POS, GX_POS_XYZ, GX_S16, 10);
    GXSetVtxAttrFmt(GX_VTXFMT6, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT6, GX_VA_TEX0, GX_TEX_ST, GX_S16, 10);
    if (s_pfnVertexFormatSetupCB)
        s_pfnVertexFormatSetupCB();
}

static volatile bool g_bReadTPL;

static void DVDCallbackFunction(long lResult, DVDFileInfo *pxFileInfo)
{
    g_bReadTPL = true;
}

// Reads a texture palette file from disc, binds it, fills in a texture object from its first texture. Returns the
// palette (caller frees it), or 0 if the file can't be opened.
static void *LoadTPL(const char *pcFilename, GXTexObj &xTexObj)
{
    DVDFileInfo xFileInfo;
    if (DVDOpen(pcFilename, &xFileInfo)) {
    unsigned long ulLength = xFileInfo.length;
    TPLPalette *pxPalette = (TPLPalette *)memalign(32, (ulLength + 31) & ~31);
    g_bReadTPL = false;
    DVDReadAsyncPrio(&xFileInfo, pxPalette, ulLength, 0, DVDCallbackFunction, 2);
    while (!g_bReadTPL)
        Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
    DCFlushRange(pxPalette, ulLength);
#line 731
    if (pxPalette->versionNumber != 2142000) OSPanic(__FILE__, __LINE__, "invalid version number for texture palette");
    pxPalette->descriptorArray = (TPLDescriptor *)((unsigned long)pxPalette->descriptorArray + (unsigned long)pxPalette);
    for (unsigned int i = 0; i < pxPalette->numDescriptors; i++) {
        if (pxPalette->descriptorArray[i].textureHeader) {
            pxPalette->descriptorArray[i].textureHeader =
                (TPLHeader *)((unsigned long)pxPalette + (unsigned long)pxPalette->descriptorArray[i].textureHeader);
            if (!pxPalette->descriptorArray[i].textureHeader->unpacked) {
                pxPalette->descriptorArray[i].textureHeader->data =
                    (char *)((unsigned long)pxPalette + (unsigned long)pxPalette->descriptorArray[i].textureHeader->data);
                pxPalette->descriptorArray[i].textureHeader->unpacked = 1;
            }
        }
        if (pxPalette->descriptorArray[i].CLUTHeader) {
            pxPalette->descriptorArray[i].CLUTHeader =
                (TPLClutHeader *)((unsigned long)pxPalette + (unsigned long)pxPalette->descriptorArray[i].CLUTHeader);
            if (!pxPalette->descriptorArray[i].CLUTHeader->unpacked) {
                pxPalette->descriptorArray[i].CLUTHeader->data =
                    (char *)((unsigned long)pxPalette + (unsigned long)pxPalette->descriptorArray[i].CLUTHeader->data);
                pxPalette->descriptorArray[i].CLUTHeader->unpacked = 1;
            }
        }
    }
    TPLGetGXTexObjFromPalette(pxPalette, &xTexObj, 0);
    DVDClose(&xFileInfo);
    return pxPalette;
    }
    return 0;
}

// Draws the loaded strap screen (pillar-boxed between black bars on a wide screen), copies it to the frame buffer not
// being shown, then shows it.
static void RenderAndDisplayWiiStrap(bool bWideScreen)
{
    float fWidth = Asura_GX::s_xRenderModeObj.fbWidth;
    float fHeight = Asura_GX::s_xRenderModeObj.efbHeight;
    if (bWideScreen) {
        float fLeft = 0.0f;
        float fImageLeft = 2.0f * fWidth / 16.0f;
        float fImageRight = 14.0f * fWidth / 16.0f;
        GXBegin(GX_QUADS, GX_VTXFMT1, 4);
        GXPosition2f32(fLeft, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fImageLeft, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fImageLeft, fHeight);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fLeft, fHeight);
        GXTexCoord2f32(0.0f, 0.0f);
        GXEnd();
        GXBegin(GX_QUADS, GX_VTXFMT1, 4);
        GXPosition2f32(fImageLeft, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fImageRight, 0.0f);
        GXTexCoord2f32(1.0f, 0.0f);
        GXPosition2f32(fImageRight, fHeight);
        GXTexCoord2f32(1.0f, 1.0f);
        GXPosition2f32(fImageLeft, fHeight);
        GXTexCoord2f32(0.0f, 1.0f);
        GXEnd();
        GXBegin(GX_QUADS, GX_VTXFMT1, 4);
        GXPosition2f32(fImageRight, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fWidth, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fWidth, fHeight);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fImageRight, fHeight);
        GXTexCoord2f32(0.0f, 0.0f);
        GXEnd();
    } else {
        GXBegin(GX_QUADS, GX_VTXFMT1, 4);
        GXPosition2f32(0.0f, 0.0f);
        GXTexCoord2f32(0.0f, 0.0f);
        GXPosition2f32(fWidth, 0.0f);
        GXTexCoord2f32(1.0f, 0.0f);
        GXPosition2f32(fWidth, fHeight);
        GXTexCoord2f32(1.0f, 1.0f);
        GXPosition2f32(0.0f, fHeight);
        GXTexCoord2f32(0.0f, 1.0f);
        GXEnd();
    }
    static bool uSwap;
    void *pvFrameBuffer = Asura_GX::s_pvFrameBuffer[(s_uFramesShown + (uSwap ^ 1) + 1) % 2];
    DCInvalidateRange(pvFrameBuffer, Asura_GX::s_xRenderModeObj.efbHeight *
                                         (VIPadFrameBufferWidth(Asura_GX::s_xRenderModeObj.fbWidth) * 2));
    GXCopyDisp(pvFrameBuffer, GX_FALSE);
    GXDrawDone();
    VIWaitForRetrace();
    uSwap ^= 1;
    pvFrameBuffer = Asura_GX::s_pvFrameBuffer[(uSwap + s_uFramesShown + 1) % 2];
    DCInvalidateRange(pvFrameBuffer, Asura_GX::s_xRenderModeObj.efbHeight *
                                         (VIPadFrameBufferWidth(Asura_GX::s_xRenderModeObj.fbWidth) * 2));
    VISetNextFrameBuffer(pvFrameBuffer);
    VIFlush();
}

// Strap screen language: English, French or Spanish; the others fall back to English.
static Asura_LocalisedText_Language GetStrapLanguage()
{
    Asura_LocalisedText_Language eLanguage;
    switch (SCGetLanguage()) {
    case 3:
        eLanguage = ASURA_LT_L_FRENCH;
        break;
    case 5:
        eLanguage = ASURA_LT_L_ITALIAN;
        break;
    case 2:
        eLanguage = ASURA_LT_L_GERMAN;
        break;
    case 4:
        eLanguage = ASURA_LT_L_SPANISH;
        break;
    case 0:
        eLanguage = ASURA_LT_L_JAPANESE;
        break;
    case 6:
        eLanguage = ASURA_LT_L_DUTCH;
        break;
    default:
        eLanguage = ASURA_LT_L_ENGLISH;
        break;
    }
    if ((unsigned int)eLanguage > ASURA_LT_L_FRENCH && eLanguage != ASURA_LT_L_SPANISH)
        eLanguage = ASURA_LT_L_ENGLISH;
    return eLanguage;
}

// The disc file of a strap screen: Graphics/StrapReminder/<region>/strap<A|B>_640x480_<language>.tpl.
static const char *GetStrapFilename(Asura_LocalisedText_Language eLanguage, bool bEurope, bool bScreenB)
{
    static char buf[512];
    strcpy(buf, "Graphics/StrapReminder/");
    strcat(buf, bEurope ? "eu/" : "us/");
    strcat(buf, bScreenB ? "strapB_" : "strapA_");
    strcat(buf, "640x480_");
    switch (eLanguage) {
    default:
        strcat(buf, "English");
        break;
    case ASURA_LT_L_FRENCH:
        strcat(buf, "French");
        break;
    case ASURA_LT_L_GERMAN:
        strcat(buf, "German");
        break;
    case ASURA_LT_L_ITALIAN:
        strcat(buf, "Italian");
        break;
    case ASURA_LT_L_DUTCH:
        strcat(buf, "Dutch");
        break;
    case ASURA_LT_L_SPANISH:
        strcat(buf, bEurope ? "Spanish_EU" : "Spanish_US");
        break;
    }
    strcat(buf, ".tpl");
    return buf;
}

static OSThread s_xWiiStrapThread;
static void *s_pWiiStrapThreadStack;
static unsigned int s_uWiiStrapThreadStackSize = 0x10000;
static bool s_bStrapReminderShown;
static bool s_bInsideStrapReminder;
static int s_uWiiStrapState;

// One strap reminder step. Load screens -> fade A in -> show it -> cross-fade to B (if it loaded) -> fade out.
// A button press skips to the fade-out. State 10 = done.
static void WiiStrapReminderUpdate()
{
    static GXTexObj s_xScreenATex;
    static void *s_pTPLScreenA;
    static GXTexObj s_xScreenBTex;
    static void *s_pTPLScreenB;
    static unsigned long uStrapReminderStart;
    struct StrapMode {
        unsigned int uTime;
        bool bSkippable;
        GXTexObj *pxTexture;
        bool bLoadScreenB;
        bool bFadeIn;
        bool bFadeOut;
    };
    static StrapMode xModes[] = {
        { 0, false, &s_xScreenATex, false, false, false },
        { 500, false, &s_xScreenATex, false, true, false },
        { 0, false, &s_xScreenATex, false, false, false },
        { 0, false, &s_xScreenATex, true, false, false },
        { 5000, false, &s_xScreenATex, false, false, false },
        { 1000, false, &s_xScreenBTex, false, false, false },
        { 4000, true, &s_xScreenBTex, false, false, false },
        { 5000, true, &s_xScreenATex, false, false, false },
        { 5000, true, &s_xScreenBTex, false, false, false },
        { 500, false, 0, false, false, true },
        { 0, true, 0, false, false, false },
    };

    Asura_GX::CheckForRestart();
    s_bInsideStrapReminder = true;
    Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
    s_bInsideStrapReminder = false;
    unsigned int uTime = xModes[s_uWiiStrapState].uTime;
    unsigned int uElapsed = OSTicksToMilliseconds(OSGetTick() - uStrapReminderStart);
    if (uElapsed < uTime)
        uTime = uElapsed;
    if (s_uWiiStrapState == 0) {
        s_bInsideStrapReminder = true;
        s_pTPLScreenA = LoadTPL(GetStrapFilename(GetStrapLanguage(), false, false), s_xScreenATex);
        s_bInsideStrapReminder = false;
        VISetBlack(false);
        if (!s_pTPLScreenA) {
            s_bStrapReminderShown = true;
            s_uWiiStrapState = 10;
            return;
        }
        uStrapReminderStart = OSGetTick();
    } else {
        if (xModes[s_uWiiStrapState].bLoadScreenB) {
            s_bInsideStrapReminder = true;
            s_pTPLScreenB = LoadTPL(GetStrapFilename(GetStrapLanguage(), false, true), s_xScreenBTex);
            s_bInsideStrapReminder = false;
            if (!s_pTPLScreenB)
                s_xScreenBTex = s_xScreenATex;
        }
        Asura_GX::Set3DProjection(false, true);
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
        GXSetZCompLoc(GX_TRUE);
        GXSetCullMode(GX_CULL_NONE);
        GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
        GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP);
        GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetNumChans(0);
        GXSetNumTexGens(1);
        GXSetNumTevStages(1);
        GXSetNumIndStages(0);
        GXSetTevDirect(GX_TEVSTAGE0);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 60, GX_FALSE, 125);
        GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ADDHALF, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        if (xModes[s_uWiiStrapState].pxTexture)
            GXLoadTexObj(xModes[s_uWiiStrapState].pxTexture, GX_TEXMAP0);
        GXColor xColour = { 255, 255, 255, 255 };
        if (s_uWiiStrapState == 1)
            xColour.r = xColour.g = xColour.b = (uTime * 255) / xModes[s_uWiiStrapState].uTime;
        else if (s_uWiiStrapState == 9)
            xColour.r = xColour.g = xColour.b = 255 - (uTime * 255) / xModes[s_uWiiStrapState].uTime;
        else
            xColour.r = xColour.g = xColour.b = 255;
        GXSetTevKColor(GX_KCOLOR0, xColour);
        RenderAndDisplayWiiStrap(SCGetAspectRatio() == 1);
    }
    if (xModes[s_uWiiStrapState].bSkippable) {
        Asura_Wii_Controller *pxController = (Asura_Wii_Controller *)Asura_Input::GetController(0);
        if (pxController && pxController->IsConnected() && (pxController->m_axKpadStatus[0].hold & 0x7fff)) {
            uStrapReminderStart = OSGetTick();
            s_uWiiStrapState = 9;
        }
    }
    if (uTime == xModes[s_uWiiStrapState].uTime) {
        if (xModes[s_uWiiStrapState].uTime)
            uStrapReminderStart = OSGetTick();
        s_uWiiStrapState++;
    }
    if (s_uWiiStrapState == 10 && !s_bStrapReminderShown) {
        s_bStrapReminderShown = true;
        if (s_pTPLScreenA)
            free(s_pTPLScreenA);
        if (s_pTPLScreenB)
            free(s_pTPLScreenB);
    }
}

// Strap reminder thread. Runs the reminder during start-up, until the screens have faded in.
void *WiiStrapThread(void *pvParam)
{
    while (s_uWiiStrapState < 3)
        WiiStrapReminderUpdate();
    return 0;
}

static bool s_bInited;

void Asura_GX::Initialise()
{
    VIGetTvFormat();
    if (SCGetProgressiveMode() == 1 && VIGetDTVStatus())
        GXAdjustForOverscan(&GXNtsc480Prog, &s_xRenderModeObj, 0, 0);
    else
        GXAdjustForOverscan(&GXNtsc480IntDf, &s_xRenderModeObj, 0, 0);
    VIInit();
    VISetTrapFilter(dbg_bEnableTrapDV == true);
    unsigned long ufFrameBufferSize = VIPadFrameBufferWidth(GXPal528IntDf.fbWidth) * GXPal528IntDf.xfbHeight * 2;
    s_pvFrameBuffer[0] = Asura_Wii_MEM2::Allocate(ufFrameBufferSize, true);
    s_pvFrameBuffer[1] = Asura_Wii_MEM2::Allocate(ufFrameBufferSize, true);
    s_xRenderModeObj.viWidth = 670;
    s_xRenderModeObj.viXOrigin = (720 - s_xRenderModeObj.viWidth) / 2;
    Asura_Viewport::Height = s_xRenderModeObj.xfbHeight;
    Asura_Viewport::Width = s_xRenderModeObj.fbWidth;
    Asura_Viewport::CentreX = Asura_Viewport::Width / 2;
    Asura_Viewport::CentreY = Asura_Viewport::Height / 2;
    VIConfigure(&s_xRenderModeObj);
    s_pvDefaultFifo = memalign(32, 0x180000);
    DCInvalidateRange(s_pvDefaultFifo, 0x180000);
    void *pvGXInitBuffer = memalign(32, 0x10000);
    GXInit(pvGXInitBuffer, 0x10000);
    pxDefaultFifoObj = (GXFifoObj *)malloc(sizeof(GXFifoObj));
    GXInitFifoBase(pxDefaultFifoObj, s_pvDefaultFifo, 0x180000);
    GXSetCPUFifo(pxDefaultFifoObj);
    GXSetGPFifo(pxDefaultFifoObj);
    void *pxReadPtr;
    void *pxWritePtr;
    GXGetFifoPtrs(pxDefaultFifoObj, &pxReadPtr, &pxWritePtr);
    free(pvGXInitBuffer);
    GXSetDrawSyncCallback(DrawSyncCallback);
    GXSetDrawDoneCallback(DrawDoneCallback);
    GXSetBreakPtCallback(BreakCallback);
    GXSetViewport(0.0f, 0.0f, s_xRenderModeObj.fbWidth, s_xRenderModeObj.efbHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, s_xRenderModeObj.fbWidth, s_xRenderModeObj.efbHeight);
    float fYScale = GXGetYScaleFactor(s_xRenderModeObj.efbHeight, s_xRenderModeObj.xfbHeight);
    unsigned short uFrameBufferHeight = GXSetDispCopyYScale(fYScale);
    GXSetDispCopySrc(0, 0, s_xRenderModeObj.fbWidth, s_xRenderModeObj.efbHeight);
    GXSetDispCopyDst(s_xRenderModeObj.fbWidth, uFrameBufferHeight);
    GXSetCopyFilter(s_xRenderModeObj.aa, s_xRenderModeObj.sample_pattern, GX_TRUE, s_xRenderModeObj.vfilter);
    if (s_xRenderModeObj.aa)
        GXSetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
    else
        GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GXCopyDisp(s_pvFrameBuffer[0], GX_TRUE);
    GXCopyDisp(s_pvFrameBuffer[1], GX_TRUE);
    GXSetDispCopyGamma(GX_GM_1_0);
    VISetNextFrameBuffer(s_pvFrameBuffer[1]);
    VIFlush();
    VIWaitForRetrace();
    if (s_xRenderModeObj.viTVmode & 1)
        VIWaitForRetrace();
    VISetBlack(true);
    GXColor xClearColour = { 0, 0, 0, 0 };
    GXSetCopyClear(xClearColour, 0xffffff);
    InitVertexFormats();
    VIFlush();
    VISetPreRetraceCallback(RetraceCallback);
    VISetPostRetraceCallback(RetraceCallback2);
    for (int i = 0; i < 4; i++)
        Asura_Render::CurrentStates.SetTextureIndex(i, -1);
    Asura_Render::CurrentStates.SetWireFrameMode(false);
    Asura_Render::CurrentStates.SetDitheringMode(true);
    Asura_Render::CurrentStates.SetZBufferEnabled(true);
    Asura_Render::CurrentStates.SetZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    Asura_Render::CurrentStates.SetZBufferWriteEnabled(true);
    Asura_Render::CurrentStates.SetAlphaBlending(false);
    Asura_Render::CurrentStates.SetTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
    Asura_Render::CurrentStates.SetTextureOpMode(ASURA_TEXTUREOP_SINGLE_PASS);
    Asura_Render::CurrentStates.SetAlphaTest(true);
    Asura_Render::CurrentStates.SetDynamicLights(false);
    Asura_Render::CurrentStates.SetCullMode(ASURA_CULLMODE_NONE);
    Asura_Render::CurrentStates.m_iAlphaTestRef = 10;
    VIEnableDimming(true);
    Asura_CommandConsole::AddVar(L"Wii.SyncEOF", &s_bSyncEndOfFrame, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Wii.DimmingCount", &s_uDimmingCount, 0, 0xffffffff,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    s_bInited = true;
    WiiStrapReminderUpdate();
    s_pWiiStrapThreadStack = malloc(s_uWiiStrapThreadStackSize);
    OSCreateThread(&s_xWiiStrapThread, WiiStrapThread, 0, (char *)s_pWiiStrapThreadStack + s_uWiiStrapThreadStackSize,
                   s_uWiiStrapThreadStackSize, 15, 0);
    OSResumeThread(&s_xWiiStrapThread);
    s_bInsideStrapReminder = true;
    Asura_Wii_HomeButtonMenu::Initialise();
    s_bInsideStrapReminder = false;
}

unsigned int Asura_GX::GetScreenHeight()
{
    return s_xRenderModeObj.efbHeight;
}

unsigned int Asura_GX::GetScreenWidth()
{
    return s_xRenderModeObj.fbWidth;
}

void Asura_GX::FlushFrame()
{
    if (ReadyToDraw())
        GXFlush();
}

void Asura_GX::ClearZBuffer()
{
    s_fCurrentZOffset -= 0.5f;
    GXSetZScaleOffset(1.0f, s_fCurrentZOffset);
}

#pragma auto_inline off
// Sets the viewport and scissor box to the current camera's viewing area (the whole screen if the area is empty).
void Asura_GX::SetViewingArea()
{
    static bool bReEntrant;
    const Asura_ViewingArea *pxViewingArea = Asura_Camera::GetViewingArea();
    if (bReEntrant)
        return;
    bReEntrant = true;
    if (pxViewingArea->Width < 0.1f || pxViewingArea->Height < 0.1f) {
        static Asura_ViewingArea xDefault(1.0f, 1.0f, 0.0f, 0.0f);
        pxViewingArea = &xDefault;
    }
    const Asura_Vector_2 &xSubPixelOffset = Asura_Render::GetSubPixelOffset();
    GXSetViewport(xSubPixelOffset.x + RoundToInt(pxViewingArea->XOffset * Asura_Viewport::Width),
                  xSubPixelOffset.y + RoundToInt(pxViewingArea->YOffset * Asura_Viewport::Height),
                  RoundToInt(pxViewingArea->Width * Asura_Viewport::Width),
                  RoundToInt(pxViewingArea->Height * Asura_Viewport::Height), 0.0f, 1.0f);
    GXSetScissor(RoundToInt(pxViewingArea->XOffset * Asura_Viewport::Width),
                 RoundToInt(pxViewingArea->YOffset * Asura_Viewport::Height),
                 RoundToInt(pxViewingArea->Width * Asura_Viewport::Width),
                 RoundToInt(pxViewingArea->Height * Asura_Viewport::Height));
    Set3DProjection(true, true);
    bReEntrant = false;
}

#pragma auto_inline reset

// Switches between the camera's perspective projection and view, and a 2-D orthographic screen.
void Asura_GX::Set3DProjection(bool bThreeD, bool bForce)
{
    if (s_bThreeD == bThreeD && !bForce)
        return;
    s_bThreeD = bThreeD;
    Asura_CameraData *pxCamera = Asura_Camera::s_pxCurrentCamera;
    if (bThreeD) {
        float fXOverYAspectRatio = pxCamera->XOverYAspectRatio;
        if (fXOverYAspectRatio == 0.0f || 2.0f * pxCamera->HalfFieldOfViewY <= 0.0f ||
            2.0f * pxCamera->HalfFieldOfViewY > 3.1415927f) {
            C_MTXPerspective(s_xProjMatrix, 75.0f, 1.3333334f, 0.1f, 2000.0f);
        } else {
            s_xProjMatrix[0][0] = pxCamera->OneOverTanHalfFovX;
            s_xProjMatrix[0][1] = 0.0f;
            s_xProjMatrix[0][2] = 0.0f;
            s_xProjMatrix[0][3] = 0.0f;
            s_xProjMatrix[1][0] = 0.0f;
            s_xProjMatrix[1][1] = (float)s_xRenderModeObj.efbHeight *
                                  ((pxCamera->ViewingArea.Width / pxCamera->ViewingArea.Height) *
                                   (pxCamera->OneOverTanHalfFovX * Asura_Camera::GetPhysicalScreenAspectRatio())) /
                                  528.0f;
            s_xProjMatrix[1][2] = 0.0f;
            s_xProjMatrix[1][3] = 0.0f;
            s_xProjMatrix[2][0] = 0.0f;
            s_xProjMatrix[2][1] = 0.0f;
            s_xProjMatrix[2][2] = -0.25f / (2000.0f - 0.25f);
            s_xProjMatrix[2][3] = -0.25f;
            s_xProjMatrix[3][0] = 0.0f;
            s_xProjMatrix[3][1] = 0.0f;
            s_xProjMatrix[3][2] = -1.0f;
            s_xProjMatrix[3][3] = 0.0f;
        }
        if (Asura_Render::s_bRenderMirrored)
            s_xProjMatrix[0][0] = -s_xProjMatrix[0][0];
        GXSetProjection(s_xProjMatrix, GX_PERSPECTIVE);
        Mtx xView;
        xView[0][0] = pxCamera->Orientation.e11;
        xView[1][0] = -pxCamera->Orientation.e12;
        xView[2][0] = -pxCamera->Orientation.e13;
        xView[0][1] = pxCamera->Orientation.e21;
        xView[1][1] = -pxCamera->Orientation.e22;
        xView[2][1] = -pxCamera->Orientation.e23;
        xView[0][2] = pxCamera->Orientation.e31;
        xView[1][2] = -pxCamera->Orientation.e32;
        xView[2][2] = -pxCamera->Orientation.e33;
        xView[0][3] = 0.0f;
        xView[1][3] = 0.0f;
        xView[2][3] = 0.0f;
        Mtx xTranslation;
        PSMTXTrans(xTranslation, -pxCamera->Position.x, -pxCamera->Position.y, -pxCamera->Position.z);
        PSMTXConcat(xView, xTranslation, s_xViewMatrix);
        GXLoadPosMtxImm(s_xViewMatrix, 0);
        Mtx xNormal;
        PSMTXInverse(s_xViewMatrix, xNormal);
        PSMTXTranspose(xNormal, xNormal);
        GXLoadNrmMtxImm(xNormal, 0);
        SetViewingArea();
    } else {
        Vec xCamPos = { 0.0f, 0.0f, 800.0f };
        Vec xTarget = { 0.0f, 0.0f, -100.0f };
        Vec xUp = { 0.0f, 1.0f, 0.0f };
        Mtx44 xOrtho;
        C_MTXOrtho(xOrtho, 0.0f, Asura_Viewport::Height, 0.0f, Asura_Viewport::Width, 500.0f, 1000.0f);
        GXSetProjection(xOrtho, GX_ORTHOGRAPHIC);
        C_MTXLookAt(s_xViewMatrix, &xCamPos, &xUp, &xTarget);
        GXLoadPosMtxImm(s_xViewMatrix, 0);
        GXSetViewport(Asura_Render::GetSubPixelOffset().x, Asura_Render::GetSubPixelOffset().y, s_xRenderModeObj.fbWidth,
                      s_xRenderModeObj.efbHeight, 0.0f, 1.0f);
    }
}

void Asura_GX::Shutdown()
{
    Asura_Wii_HomeButtonMenu::Shutdown();
    free(s_pvDefaultFifo);
}

static bool s_bCompletelyDoneStrap;

bool Asura_GX::ReadyToDraw()
{
    return s_bCompletelyDoneStrap || s_bInsideStrapReminder;
}

void Asura_GX::BeginFrame()
{
    static bool bHaveJoined;
    if (!s_bInsideStrapReminder && !s_bCompletelyDoneStrap) {
        if (!s_bStrapReminderShown) {
            if (s_uWiiStrapState >= 3) {
                if (!bHaveJoined) {
                    OSJoinThread(&s_xWiiStrapThread, 0);
                    bHaveJoined = true;
                    free(s_pWiiStrapThreadStack);
                    GXSetCurrentGXThread();
                }
                WiiStrapReminderUpdate();
            }
            return;
        }
        s_bCompletelyDoneStrap = true;
    }
    s_uDimmingCount = VIGetDimmingCount() / 60;
    LockMutex();
    s_fCurrentZOffset = 0.0f;
    GXSetZScaleOffset(1.0f, s_fCurrentZOffset);
    if (s_xRenderModeObj.field_rendering)
        GXSetViewportJitter(0.0f, 0.0f, s_xRenderModeObj.fbWidth, s_xRenderModeObj.efbHeight, 0.0f, 1.0f,
                            VIGetNextField());
    else
        GXSetViewport(Asura_Render::GetSubPixelOffset().x, Asura_Render::GetSubPixelOffset().y, s_xRenderModeObj.fbWidth,
                      s_xRenderModeObj.efbHeight, 0.0f, 1.0f);
    GXInvalidateVtxCache();
    GXSetNumChans(1);
    Set3DProjection(false, true);
    VIFlush();
    GXFlush();
    if (s_bCompletelyDoneStrap)
        Asura_Wii_HomeButtonMenu::ProcessController();
}

void Asura_GX::EndFrame()
{
    if (ReadyToDraw()) {
        Asura_Wii_HomeButtonMenu::Render();
        if (s_bFirstFrame) {
            VISetBlack(false);
            s_bFirstFrame = false;
        }
        CheckForRestart();
        CopyBuffer();
        UnlockMutex();
    }
}

// End of frame. The EFB is copied to the next external frame buffer once the GPU reaches it. On the main thread with
// more than a little in the FIFO, the GPU is held at a break point until the previous frame is shown; otherwise the
// CPU waits for the queued frames to be shown.
void Asura_GX::CopyBuffer()
{
    Asura_Render::CurrentStates.RequestZBufferEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);
    Asura_Render::CurrentStates.RequestZBufferCompareMode(ASURA_ZBUFFERCMP_LESSEQUAL);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    GXFlush();
    GXFifoObj xCPUFifo;
    GXFifoObj xGPFifo;
    GXGetCPUFifo(&xCPUFifo);
    GXGetGPFifo(&xGPFifo);
    void *pvCPURead;
    void *pvCPUWrite;
    void *pvGPRead;
    void *pvGPWrite;
    GXGetFifoPtrs(&xCPUFifo, &pvCPURead, &pvCPUWrite);
    GXGetFifoPtrs(&xGPFifo, &pvGPRead, &pvGPWrite);
    unsigned int uFifoUsed;
    if (pvCPUWrite == pvGPRead)
        uFifoUsed = 0;
    else if (pvCPUWrite > pvGPRead)
        uFifoUsed = (char *)pvCPUWrite - (char *)pvGPRead;
    else
        uFifoUsed = (((char *)pvCPUWrite - (char *)s_pvDefaultFifo) + 0x180000) -
                    (int)((char *)pvGPRead - (char *)s_pvDefaultFifo);
    if ((uFifoUsed < 4096 || !Asura_Core::IsMainThread()) && s_uFramesQueued != s_uFramesShown) {
        while (s_uFramesQueued != s_uFramesShown)
            OSYieldThread();
    } else {
        OSDisableInterrupts();
        unsigned int uFramesWaiting = s_uFramesQueued - s_uFramesShown;
        if (uFramesWaiting) {
            if (uFramesWaiting == 1) {
                GXEnableBreakPt(pvCPUWrite);
            } else {
                m_FramePoints.Push(pvCPUWrite);
            }
        }
        OSEnableInterrupts();
        if (s_uFramesQueued - s_uFramesRendered) {
            while (s_uFramesQueued - s_uFramesRendered)
                OSYieldThread();
        }
    }
    GXSetCopyFilter(GX_FALSE, s_xRenderModeObj.sample_pattern, GX_TRUE, s_xRenderModeObj.vfilter);
    if (Asura_Render::s_bEnableScreenClear)
        GXCopyDisp(s_pvFrameBuffer[s_uFramesQueued % 2], GX_TRUE);
    else
        GXCopyDisp(s_pvFrameBuffer[s_uFramesQueued % 2], GX_FALSE);
    s_uFramesQueued++;
    AddDrawSyncCallback(GPU_CALLBACK_TOKEN_2);
    if (s_bSyncEndOfFrame) {
        GXPixModeSync();
        GXFlush();
        while (s_uFramesQueued != s_uFramesShown)
            OSYieldThread();
    }
    AddDrawSyncCallback(GPU_CALLBACK_TOKEN_1);
}

void Asura_GX::ReturnToMenu()
{
    VISetBlack(true);
    VIFlush();
    VIWaitForRetrace();
    OSReturnToMenu();
}

void Asura_GX::CheckForRestart()
{
    bool bNANDBusy = Asura_Wii_NAND::IsWriting() || Asura_Wii_NAND::IsReading();
    if (!bNANDBusy) {
        if (s_bResetHasBeenPressed && !s_bFatalError) {
            DVDCommandBlock xBlock;
            DVDCheckDiskAsync(&xBlock, DVDCheckCallbackFunction);
            if (Asura_Rumble_System::s_bIsInitialised)
                Asura_Rumble_System::StopAllRumbling();
            VISetBlack(true);
            VIFlush();
            VIWaitForRetrace();
            while (!s_bDVDCheckComplete) {
            }
            if (s_iDVDCheckResult == 1)
                OSRestart(0);
            else
                OSReturnToMenu();
        }
        if (s_bPowerHasBeenPressed) {
            VISetBlack(true);
            VIFlush();
            VIWaitForRetrace();
            OSShutdownSystem();
        }
    }
}

void Asura_GX::SetZBufferMode(bool bEnabled, ASURA_ZBUFFERCMP_ID eMode, bool bWriteEnabled)
{
    switch (eMode) {
    case ASURA_ZBUFFERCMP_LESSEQUAL:
        GXSetZMode(bEnabled, GX_LEQUAL, bWriteEnabled);
        break;
    case ASURA_ZBUFFERCMP_ALWAYS:
        GXSetZMode(bEnabled, GX_ALWAYS, bWriteEnabled);
        break;
    case ASURA_ZBUFFERCMP_EQUALS:
        GXSetZMode(bEnabled, GX_EQUAL, bWriteEnabled);
        break;
    }
}

// Scales a vector to unit length (a zero vector is left as it is).
static inline float NormaliseVec(Vec *pxVector)
{
    float fLength = PSVECMag(pxVector);
    if (fLength == 0.0f)
        return fLength;
    PSVECScale(pxVector, pxVector, 1.0f / fLength);
    return fLength;
}

// Entity hardware lights: nearest photons (up to three) as point lights; a specular light from the nearest one (its
// direction and colour are returned); the red camera light on the second channel.
void Asura_GX::SetUpEntityLights(const Asura_Bounding_Box &xBB, Asura_Vector_3 *pxPosToLight, _GXColor *pxColour)
{
    unsigned int u;
    GXColor xWhite = { 255, 255, 255, 255 };
    GXColor xRed = { 255, 0, 0, 255 };
    GXColor xBlack = { 0, 0, 0, 0 };
    GXLightObj axLights[3];
    _GXLightID axLightEnums[3] = { GX_LIGHT0, GX_LIGHT1, GX_LIGHT2 };
    GXLightObj xSpecularLight;
    GXLightObj xCameraLight;
    GXColor xLightColour;
    Asura_Vector_3 xLightPos;
    Asura_Photon_System::MakePhotonListForBoundingBox(xBB, xBB.CalculateCentre(), true, true, 3, true);
    for (u = 0; u < Asura_Photon_System::NumberOfLocalPhotons; u++) {
        const Asura_Local_Photon &xPhoton = Asura_Photon_System::LocalPhotons[u];
        xLightPos = xPhoton.GetPosition();
        {
            float fColourComponent = xPhoton.GetRedComponent();
            if (fColourComponent > 1.0f)
                fColourComponent = 1.0f;
            xLightColour.r = 255.0f * fColourComponent;
            fColourComponent = xPhoton.GetGreenComponent();
            if (fColourComponent > 1.0f)
                fColourComponent = 1.0f;
            xLightColour.g = 255.0f * fColourComponent;
            fColourComponent = xPhoton.GetBlueComponent();
            if (fColourComponent > 1.0f)
                fColourComponent = 1.0f;
            xLightColour.b = 255.0f * fColourComponent;
            xLightColour.a = 255;
        }
        PSMTXMultVec(s_xViewMatrix, (Vec *)&xLightPos, (Vec *)&xLightPos);
        GXInitLightColor(&axLights[u], xLightColour);
        GXInitLightPos(&axLights[u], xLightPos.x, xLightPos.y, xLightPos.z);
        GXInitLightDir(&axLights[u], 1.0f, 0.0f, 0.0f);
        GXInitLightAttnA(&axLights[u], 1.0f, 0.0f, 0.0f);
        GXInitLightDistAttn(&axLights[u], 0.5f * xPhoton.GetRange(), 0.5f, GX_DA_STEEP);
        GXLoadLightObjImm(&axLights[u], axLightEnums[u]);
        if (u == 0) {
            Asura_Vector_3 xPosToLight;
            PSVECSubtract((const Vec *)&xBB.CalculateCentre(), (const Vec *)&xPhoton.GetPosition(), (Vec *)&xPosToLight);
            NormaliseVec((Vec *)&xPosToLight);
            if (pxPosToLight)
                *pxPosToLight = xPosToLight;
            if (pxColour)
                *pxColour = xLightColour;
            PSMTXMultVecSR(s_xViewMatrix, (Vec *)&xPosToLight, (Vec *)&xPosToLight);
            GXInitLightColor(&xSpecularLight, xWhite);
            GXInitSpecularDir(&xSpecularLight, xPosToLight.x, xPosToLight.y, xPosToLight.z);
            GXInitLightAttn(&xSpecularLight, 0.0f, 0.0f, 1.0f, 32.0f, 0.0f, -31.0f);
            GXLoadLightObjImm(&xSpecularLight, GX_LIGHT3);
        }
    }
    for (; u < 3; u++) {
        GXInitLightPos(&axLights[u], 0.0f, 0.0f, 0.0f);
        GXInitLightColor(&axLights[u], xBlack);
        GXInitLightDir(&axLights[u], 1.0f, 0.0f, 0.0f);
        GXInitLightDistAttn(&axLights[u], 1.0f, 0.05f, GX_DA_OFF);
        GXLoadLightObjImm(&axLights[u], axLightEnums[u]);
    }
    GXInitLightPos(&xCameraLight, 0.0f, 0.0f, 0.0f);
    GXInitLightColor(&xCameraLight, xRed);
    GXInitLightDir(&xCameraLight, 1.0f, 0.0f, 0.0f);
    GXInitLightDistAttn(&xCameraLight, 1.0f, 0.05f, GX_DA_OFF);
    GXLoadLightObjImm(&xCameraLight, GX_LIGHT4);
    GXSetChanCtrl(GX_COLOR0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT0 | GX_LIGHT1 | GX_LIGHT2, GX_DF_CLAMP, GX_AF_SPOT);
    GXSetChanCtrl(GX_ALPHA0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT3, GX_DF_NONE, GX_AF_SPEC);
    GXSetChanCtrl(GX_COLOR1, GX_TRUE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT4, GX_DF_CLAMP, GX_AF_NONE);
    GXSetChanCtrl(GX_ALPHA1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_NONE, GX_AF_NONE);
    const GXColor xGrey = { 128, 128, 128, 128 };
    GXSetChanAmbColor(GX_COLOR0A0, xGrey);
    GXSetChanMatColor(GX_COLOR0A0, xWhite);
    GXSetChanAmbColor(GX_COLOR1A1, xGrey);
    GXSetChanMatColor(GX_COLOR1A1, xWhite);
}

// Material TEV stages after uPrevTevStages: texture by vertex colour (opaque or alpha-tested), the alpha texture as a
// second stage when loaded; untextured with no textures loaded.
void Asura_GX::InitialiseTevStages(unsigned int uMaterialFlags, unsigned int uPrevTevStages, unsigned int uPrevTexGens,
                                   const Asura_TextureAnimationOutput *pxTextureAnim)
{
    _GXTevStageID eInitialStage = (_GXTevStageID)uPrevTevStages;
    GXSetTevSwapMode(eInitialStage, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(eInitialStage + 1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(eInitialStage + 2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetNumTexGens(uPrevTexGens + 1);
    if (pxTextureAnim) {
        Mtx xTexMtx;
        PSMTXTrans(xTexMtx, pxTextureAnim->m_fUOffset, pxTextureAnim->m_fVOffset, 0.0f);
        GXLoadTexMtxImm(xTexMtx, GX_TEXMTX0, GX_MTX2x4);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0, GX_FALSE, 125);
    } else {
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, 125);
    }
    if (s_cTexturesLoaded) {
        bool bCustomTexturing = false;
        if (uMaterialFlags & 1) {
            Asura_Render::CurrentStates.RequestAlphaTest(false, 10);
            if (s_cTexturesLoaded == 2) {
                GXSetNumTevStages(eInitialStage + 2);
                GXSetTevOrder(eInitialStage, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
                GXSetTevOrder(eInitialStage + 1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
                GXSetTevSwapMode(eInitialStage, GX_TEV_SWAP0, GX_TEV_SWAP1);
                if (eInitialStage)
                    GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_HALF, GX_CC_TEXA, GX_CC_CPREV);
                else
                    GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_HALF, GX_CC_TEXA, GX_CC_RASC);
                GXSetTevColorOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
                GXSetTevAlphaOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevColorIn(eInitialStage + 1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_TEXC, GX_CC_ZERO);
                GXSetTevColorOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage + 1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
                GXSetTevAlphaOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            } else {
                GXSetNumTevStages(eInitialStage + 2);
                GXSetTevOrder(eInitialStage, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
                GXSetTevOrder(eInitialStage + 1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
                GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
                GXSetTevColorOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
                GXSetTevAlphaOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevColorIn(eInitialStage + 1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_ONE, GX_CC_CPREV);
                GXSetTevColorOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage + 1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
                GXSetTevAlphaOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            }
            bCustomTexturing = true;
        } else if (uMaterialFlags & 2) {
            Asura_Render::CurrentStates.RequestAlphaTest(true, 10);
            Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
            if (s_cTexturesLoaded == 2) {
                GXSetNumTevStages(eInitialStage + 2);
                GXSetNumTevStages(eInitialStage + 2);
                GXSetTevOrder(eInitialStage, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
                GXSetTevOrder(eInitialStage + 1, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
                if (eInitialStage)
                    GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO);
                else
                    GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
                GXSetTevColorOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
                GXSetTevAlphaOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevSwapMode(eInitialStage + 1, GX_TEV_SWAP0, GX_TEV_SWAP1);
                GXSetTevColorIn(eInitialStage + 1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
                GXSetTevColorOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage + 1, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
                GXSetTevAlphaOp(eInitialStage + 1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            } else {
                GXSetNumTevStages(eInitialStage + 1);
                GXSetTevOrder(eInitialStage, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
                GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
                GXSetTevColorOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
                GXSetTevAlphaIn(eInitialStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA, GX_CA_TEXA);
                GXSetTevAlphaOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
            }
            bCustomTexturing = true;
        }
        if (!bCustomTexturing) {
            Asura_Render::CurrentStates.RequestAlphaTest(false, 10);
            GXSetNumTevStages(eInitialStage + 1);
            GXSetTevOrder(eInitialStage, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
            if (eInitialStage)
                GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO);
            else
                GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
            GXSetTevColorOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
            GXSetTevAlphaIn(eInitialStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
            GXSetTevAlphaOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        }
    } else {
        GXSetNumTevStages(eInitialStage + 1);
        GXSetTevOrder(eInitialStage, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevColorIn(eInitialStage, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
        GXSetTevColorOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(eInitialStage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
        GXSetTevAlphaOp(eInitialStage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
}

void Asura_GX::LockMutex()
{
    g_xRenderingMutex.Lock();
}

void Asura_GX::UnlockMutex()
{
    g_xRenderingMutex.Unlock();
}

void Asura_GX::LoadWhiteTexture()
{
    s_iWhiteTextureIndex = Asura_Texture_Management::AddTextureWithResetGroup("white_pixel.tpl", 1, 0);
    Asura_Texture_Management::LoadTextures();
}
