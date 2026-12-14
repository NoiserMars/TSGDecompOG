// Wii HOME Button menu. HBM library set-up (layout, sound and message files in MEM2), per-frame controller hand-off
// while the menu is open, drawing, and the ban icon shown while the game doesn't allow the menu. Opening pauses
// sound, rumble and timers; closing resumes them.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_FileAccess.h"
#include "Asura_CommandConsole.h"
#include "Asura_Input.h"
#include "Asura_Wii_Input.h"
#include "Asura_Sound_System.h"
#include "Asura_Rumble_System.h"
#include "Asura_Timers.h"
#include "Asura_GX.h"
#include "Asura_Render.h"
#include "RVL_GX.h"
#include "RVL_Mtx.h"
#include "RVL_TPL.h"
#include "RVL_OS.h"
#include "RVL_VI.h"
#include "RVL_SC.h"
#include "RVL_WPAD.h"
#include "RVL_KPAD.h"
#include "RVL_HBM.h"
#include "MSL_string.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

HBMControllerData Asura_Wii_HomeButtonMenu::m_xHbmControllerData;
HBMDataInfo Asura_Wii_HomeButtonMenu::m_xHbmDataInfo;
unsigned int Asura_Wii_HomeButtonMenu::m_uState;
void *Asura_Wii_HomeButtonMenu::m_pSoundFile;
void *Asura_Wii_HomeButtonMenu::m_pSoundMemory;
unsigned long Asura_Wii_HomeButtonMenu::m_xBanIconTime;
unsigned int Asura_Wii_HomeButtonMenu::m_uBanIconMode;
TPLPalette *Asura_Wii_HomeButtonMenu::m_xIconTpl;
bool Asura_Wii_HomeButtonMenu::s_bInitialised;
bool Asura_Wii_HomeButtonMenu::s_bEnabled = true;

// Loads a whole file into MEM2. Null if the file is missing; a failed read frees the buffer.
static inline void LoadFile(const char *pcFileName, void *&pData, unsigned long &uSize)
{
    int hFile;
    if (Asura_FileAccess::Platform_FileExists(pcFileName) && (hFile = Asura_FileAccess::Open(pcFileName, false)) != -1) {
        uSize = Asura_FileAccess::Platform_GetFileSize(hFile);
        pData = Asura_Wii_MEM2::Allocate(uSize, true);
        if (!Asura_FileAccess::ReadData(hFile, pData, uSize, false)) {
            Asura_Wii_MEM2::Free(pData);
        }
        Asura_FileAccess::Close(hFile, 0);
    }
    else {
        pData = 0;
    }
}

// HBM sound callback; the game plays no sounds of its own for the menu.
static int SoundCallback(int evt, int num)
{
    return 0;
}

void Asura_Wii_HomeButtonMenu::Initialise()
{
    for (int i = 0; i < 4; i++) {
        m_xHbmControllerData.wiiCon[i].kpad = 0;
        m_xHbmControllerData.wiiCon[i].pos.x = 0.0f;
        m_xHbmControllerData.wiiCon[i].pos.y = 0.0f;
        m_xHbmControllerData.wiiCon[i].use_devtype = 0;
    }
    InitHomeButtonInfo(&m_xHbmDataInfo);
    HBMCreate(&m_xHbmDataInfo);
    HBMSetAdjustFlag(1);

    void *pData;
    unsigned long uSize;
    LoadFile("HomeButton/homeBtnIcon.tpl", pData, uSize);
    m_xIconTpl = (TPLPalette *)pData;
    TPLBind(m_xIconTpl);

    Asura_CommandConsole::AddCmd(L"Wii.AllowHomeButtonMenu", ConsoleCmd_Allow, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Wii.EnableHomeButtonMenu", ConsoleCmd_Enable, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    m_uState = 0;
    m_uBanIconMode = 0;
    s_bInitialised = true;
}

void Asura_Wii_HomeButtonMenu::InitialiseSound()
{
    void *pData;
    unsigned long uSize;
    LoadFile("homeButton/HomeButtonSe.brsar", pData, uSize);
    m_pSoundFile = pData;
    m_pSoundMemory = Asura_Wii_MEM2::Allocate(0x1d000, true);
    HBMCreateMemorySound(m_pSoundFile, m_pSoundMemory, 0x1d000);
}

void Asura_Wii_HomeButtonMenu::Shutdown()
{
    Asura_Wii_MEM2::Free(m_xIconTpl);
    Asura_Wii_MEM2::Free(m_pSoundMemory);
    Asura_Wii_MEM2::Free(m_pSoundFile);
    HBMDelete();
    Asura_Wii_MEM2::Free(m_xHbmDataInfo.layoutBuf);
    Asura_Wii_MEM2::Free(m_xHbmDataInfo.spkSeBuf);
    Asura_Wii_MEM2::Free(m_xHbmDataInfo.msgBuf);
    Asura_Wii_MEM2::Free(m_xHbmDataInfo.configBuf);
    Asura_Wii_MEM2::Free(m_xHbmDataInfo.mem);
    s_bInitialised = false;
}

// Low 15 bits of the state = menu phase (open when non-zero); bit 15 = the game doesn't allow the menu.
bool Asura_Wii_HomeButtonMenu::IsActive()
{
    return (m_uState & 0x7fff) != 0;
}

bool Asura_Wii_HomeButtonMenu::IsAllowed()
{
    return !(m_uState & 0x8000);
}

// Allow -> ban icon cleared. Disallow -> an open menu is closed (game resumes) and the icon shows.
void Asura_Wii_HomeButtonMenu::Allow(bool bAllow)
{
    if (bAllow) {
        m_uState &= ~0x8000;
        if (m_uBanIconMode != 0) {
            m_uBanIconMode = 0;
        }
    }
    else {
        if (IsActive()) {
            m_uState = 0;
            Asura_Sound_System::UnpauseAllSystems();
            Asura_Rumble_System::s_bPaused = false;
            Asura_Timers::SetSystemPause(false);
            m_uBanIconMode = 1;
            m_xBanIconTime = OSGetTick();
        }
        m_uState |= 0x8000;
    }
}

// Menu open: each Remote's pointer goes to HBM (pointing on for connected Remotes), then act on the chosen button
// (close the menu, return to the Wii Menu, or reset). Menu closed: HOME opens it (pausing the game), or shows the
// ban icon if the menu isn't allowed.
void Asura_Wii_HomeButtonMenu::ProcessController()
{
    if (s_bEnabled) {
        if (m_uState == 3) {
            for (unsigned int uCount = 0; uCount < 4; uCount++) {
                unsigned long uType = 0;
                long sRet = WPADProbe(uCount, &uType);
                KPADStatus *pxWiiController = ((Asura_Wii_Controller *)Asura_Input::GetController(uCount))->m_axKpadStatus;
                if (sRet != -1) {
                    if (m_xHbmControllerData.wiiCon[uCount].use_devtype != 0 || !WPADIsDpdEnabled(uCount)) {
                        KPADEnableDPD(uCount);
                    }
                    m_xHbmControllerData.wiiCon[uCount].kpad = pxWiiController;
                    m_xHbmControllerData.wiiCon[uCount].pos.x = pxWiiController->pos.x;
                    m_xHbmControllerData.wiiCon[uCount].pos.y = pxWiiController->pos.y;
                    m_xHbmControllerData.wiiCon[uCount].use_devtype = 0;
                }
                else {
                    if (m_xHbmControllerData.wiiCon[uCount].use_devtype != 253) {
                        KPADDisableDPD(uCount);
                    }
                    m_xHbmControllerData.wiiCon[uCount].kpad = 0;
                    m_xHbmControllerData.wiiCon[uCount].pos.x = -2.0f;
                    m_xHbmControllerData.wiiCon[uCount].pos.y = -2.0f;
                    m_xHbmControllerData.wiiCon[uCount].use_devtype = 253;
                }
            }
            int xBtnSelect = HBMCalc(&m_xHbmControllerData);
            switch (xBtnSelect) {
            case HBM_SELECT_HOMEBTN:
                m_uState = 2;
                break;
            case HBM_SELECT_BTN1:
                VISetBlack(1);
                VIFlush();
                VIWaitForRetrace();
                OSReturnToMenu();
                break;
            case HBM_SELECT_BTN2:
                VISetBlack(1);
                VIFlush();
                VIWaitForRetrace();
                OSRestart(0);
                break;
            }
        }
        else if ((m_uState & 0x7fff) == 0) {
            for (unsigned int uCount = 0; uCount < 4; uCount++) {
                if (Asura_Input::IsKeyPressed(uCount, 24)) {
                    if (m_uState & 0x8000) {
                        if (m_uBanIconMode == 0) {
                            m_uBanIconMode = 1;
                            m_xBanIconTime = OSGetTick();
                        }
                    }
                    else if (m_uState == 0) {
                        Asura_Sound_System::PauseAllSystems(false);
                        Asura_Rumble_System::s_bPaused = true;
                        Asura_Timers::SetSystemPause(true);
                        HBMInit();
                        m_uState = 1;
                    }
                    return;
                }
            }
        }
    }
}

// Ban icon: fade in (250 ms), hold (1 s), fade out (250 ms). Then steps the menu: phase 1 opens it, phase 2 closes
// it (game resumes), phase 3 draws it.
void Asura_Wii_HomeButtonMenu::Render()
{
    if (s_bEnabled) {
        if (m_uBanIconMode) {
            float fElapse = OSTicksToMilliseconds(OSGetTick() - m_xBanIconTime);
            unsigned int uBanIconAlpha;
            switch (m_uBanIconMode) {
            case 1:
                uBanIconAlpha = (int)(255.9f * (fElapse / 250.0f));
                if (fElapse >= 250.0f) {
                    m_xBanIconTime = OSGetTick();
                    m_uBanIconMode = 2;
                    uBanIconAlpha = 255;
                }
                break;
            case 2:
                if (fElapse >= 1000.0f) {
                    m_xBanIconTime = OSGetTick();
                    m_uBanIconMode = 3;
                }
                uBanIconAlpha = 255;
                break;
            case 3:
                uBanIconAlpha = (int)(255.9f * ((250.0f - fElapse) / 250.0f));
                if (fElapse >= 250.0f) {
                    uBanIconAlpha = 0;
                    m_uBanIconMode = 0;
                }
                break;
            }
            DrawBanIcon(uBanIconAlpha);
        }
        if (!(m_uState & 0x8000)) {
            switch (m_uState) {
            case 1:
                m_uState = 3;
                break;
            case 2:
                m_uState = 0;
                Asura_Sound_System::UnpauseAllSystems();
                Asura_Rumble_System::s_bPaused = false;
                Asura_Timers::SetSystemPause(false);
                break;
            case 3:
                RenderMenu();
                break;
            }
        }
    }
}

// Clears the screen behind the menu with a full-screen quad.
void Asura_Wii_HomeButtonMenu::ClearScreen()
{
    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT5, GX_VA_POS, GX_POS_XY, GX_S16, 0);
    GXSetVtxAttrFmt(GX_VTXFMT5, GX_VA_TEX0, GX_TEX_ST, GX_S16, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 60, GX_FALSE, 125);
    GXSetNumTevStages(1);
    GXColor xColour = {255, 255, 255, 255};
    GXSetTevColor(GX_TEVREG0, xColour);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ONE);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ADDHALF, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetCurrentMtx(60);

    float fHalfWidth = 0.5f * Asura_GX::GetScreenWidth();
    float fHalfHeight = 0.5f * Asura_GX::GetScreenHeight();
    GXSetViewport(0.0f, 0.0f, 2.0f * fHalfWidth, 2.0f * fHalfHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, 2.0f * fHalfWidth, 2.0f * fHalfHeight);
    Mtx44 xProjMtx;
    C_MTXOrtho(xProjMtx, fHalfHeight, -fHalfHeight, -fHalfWidth, fHalfWidth, 0.0f, 500.0f);
    GXSetProjection(xProjMtx, GX_ORTHOGRAPHIC);

    GXBegin(GX_QUADS, GX_VTXFMT5, 4);
    GXPosition2s16(fHalfWidth, -fHalfHeight);
    GXTexCoord2s16(0, 1);
    GXPosition2s16(fHalfWidth, fHalfHeight);
    GXTexCoord2s16(0, 0);
    GXPosition2s16(-fHalfWidth, fHalfHeight);
    GXTexCoord2s16(1, 0);
    GXPosition2s16(-fHalfWidth, -fHalfHeight);
    GXTexCoord2s16(1, 1);
    GXEnd();
    GXSetCurrentMtx(0);
    Asura_GX::InitVertexFormats();
}

// HBM menu over the cleared screen: orthographic view of its layout (wider in 16:9) from z 800.
void Asura_Wii_HomeButtonMenu::RenderMenu()
{
    ClearScreen();
    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR0, GX_CLR_RGB, GX_RGB8, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCurrentMtx(60);

    float fHalfWidth = 0.5f * Asura_GX::GetScreenWidth();
    float fHalfHeight = 0.5f * Asura_GX::GetScreenHeight();
    GXSetViewport(0.0f, 0.0f, 2.0f * fHalfWidth, 2.0f * fHalfHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, 2.0f * fHalfWidth, 2.0f * fHalfHeight);

    bool bWide = SCGetAspectRatio() == 1;
    static float fHomeMenuWidth = bWide ? 832.0f : 608.0f;
    static float fHomeMenuHeight = 446.0f;
    static float fHomeMenuOffsetX = 0.0f;
    static float fHomeMenuOffsetY = 0.0f;
    float fScale = 528.0f / Asura_GX::GetScreenHeight();
    Mtx44 xProjMtx;
    C_MTXOrtho(xProjMtx, fScale * (fHomeMenuOffsetY + fHomeMenuHeight / 2.0f),
               fScale * (fHomeMenuOffsetY - fHomeMenuHeight / 2.0f), fHomeMenuOffsetX - fHomeMenuWidth / 2.0f,
               fHomeMenuOffsetX + fHomeMenuWidth / 2.0f, 0.0f, 500.0f);
    GXSetProjection(xProjMtx, GX_ORTHOGRAPHIC);

    Vec xCameraPos = {0.0f, 0.0f, 800.0f};
    Vec xTarget = {0.0f, 0.0f, -100.0f};
    Vec xUp = {0.0f, 1.0f, 0.0f};
    Mtx44 xViewMtx;
    C_MTXLookAt(xViewMtx, &xCameraPos, &xUp, &xTarget);
    GXLoadPosMtxImm(xViewMtx, 0);
    HBMUpdateSound();
    HBMDraw();
    Asura_GX::InitVertexFormats();
}

// Draws the ban icon (the TPL's first texture) at the screen centre with the given alpha.
// Sets the TEV colour register the ban icon is modulated by: white with the given alpha.
static inline void SetBanIconColour(unsigned char alpha)
{
    GXColor xColour = {255, 255, 255, alpha};
    GXSetTevColor(GX_TEVREG0, xColour);
}

void Asura_Wii_HomeButtonMenu::DrawBanIcon(unsigned char alpha)
{
    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT5, GX_VA_POS, GX_POS_XY, GX_S16, 0);
    GXSetVtxAttrFmt(GX_VTXFMT5, GX_VA_TEX0, GX_TEX_ST, GX_S16, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 60, GX_FALSE, 125);
    GXSetNumTevStages(1);
    SetBanIconColour(alpha);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_A0, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    GXSetCurrentMtx(60);

    GXTexObj xTexObj;
    TPLGetGXTexObjFromPalette(m_xIconTpl, &xTexObj, 0);
    GXLoadTexObj(&xTexObj, GX_TEXMAP0);

    float fHalfWidth = 0.5f * Asura_GX::GetScreenWidth();
    float fHalfHeight = 0.5f * Asura_GX::GetScreenHeight();
    GXSetViewport(0.0f, 0.0f, 2.0f * fHalfWidth, 2.0f * fHalfHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, 2.0f * fHalfWidth, 2.0f * fHalfHeight);
    Mtx44 xProjMtx;
    C_MTXOrtho(xProjMtx, fHalfHeight, -fHalfHeight, -fHalfWidth, fHalfWidth, 0.0f, 500.0f);
    GXSetProjection(xProjMtx, GX_ORTHOGRAPHIC);

    float fScale = 0.75f * (fHalfWidth / fHalfHeight) * (SCGetAspectRatio() == 1 ? 0.75f : 1.0f);
    GXBegin(GX_QUADS, GX_VTXFMT5, 4);
    GXPosition2s16(28.0f * fScale, -28);
    GXTexCoord2s16(1, 1);
    GXPosition2s16(28.0f * fScale, 28);
    GXTexCoord2s16(1, 0);
    GXPosition2s16(-(28.0f * fScale), 28);
    GXTexCoord2s16(0, 0);
    GXPosition2s16(-(28.0f * fScale), -28);
    GXTexCoord2s16(0, 1);
    GXEnd();
    GXSetCurrentMtx(0);
    Asura_GX::InitVertexFormats();
    Asura_Render::CurrentStates.RequestTextureIndex(0, -1);
}

// Fills HBM's set-up block: layout archive in the console's language (English if that language has none), speaker
// sounds, messages, configuration, sound callback, work memory, and the 16:9 adjustment.
void Asura_Wii_HomeButtonMenu::InitHomeButtonInfo(HBMDataInfo *pxHbmInfo)
{
    char nameBuf[128];
    pxHbmInfo->region = SCGetLanguage();
    switch (pxHbmInfo->region) {
    case 0:
        strcpy(nameBuf, "HomeButton/homeBtn.arc");
        break;
    case 1:
        strcpy(nameBuf, "HomeButton/homeBtn_ENG.arc");
        break;
    case 2:
        strcpy(nameBuf, "HomeButton/homeBtn_GER.arc");
        break;
    case 3:
        strcpy(nameBuf, "HomeButton/homeBtn_FRA.arc");
        break;
    case 4:
        strcpy(nameBuf, "HomeButton/homeBtn_SPA.arc");
        break;
    case 5:
        strcpy(nameBuf, "HomeButton/homeBtn_ITA.arc");
        break;
    case 6:
        strcpy(nameBuf, "HomeButton/homeBtn_NED.arc");
        break;
    default:
        pxHbmInfo->region = 1;
        strcpy(nameBuf, "HomeButton/homeBtn_ENG.arc");
        break;
    }
    unsigned long uSize = 0;
    void *pData;
    LoadFile(nameBuf, pData, uSize);
    pxHbmInfo->layoutBuf = pData;
    LoadFile("HomeButton/SpeakerSe.arc", pData, uSize);
    pxHbmInfo->spkSeBuf = pData;
    LoadFile("HomeButton/home.csv", pData, uSize);
    pxHbmInfo->msgBuf = pData;
    LoadFile("HomeButton/config.txt", pData, uSize);
    pxHbmInfo->configBuf = pData;
    pxHbmInfo->configBufSize = uSize;
    pxHbmInfo->sound_callback = SoundCallback;
    pxHbmInfo->backFlag = 0;
    pxHbmInfo->cursor = 0;
    bool bWide = SCGetAspectRatio() == 1;
    pxHbmInfo->adjust.x = bWide ? 1.3684211f : 1.0f;
    pxHbmInfo->adjust.y = 1.0f;
    pxHbmInfo->frameDelta = 2.0f;
    pxHbmInfo->mem = Asura_Wii_MEM2::Allocate(0x80000, true);
    pxHbmInfo->memSize = 0x80000;
    pxHbmInfo->pAllocator = 0;
}

bool Asura_Wii_HomeButtonMenu::ConsoleCmd_Allow(bool bAllow, bool bQuery, bool bHelp)
{
    if (bQuery || bHelp) {
        Asura_CommandConsole::Printf("Sets whether the home button menu is allowed");
    }
    else {
        Allow(bAllow);
    }
    return true;
}

bool Asura_Wii_HomeButtonMenu::ConsoleCmd_Enable(bool bEnable, bool bQuery, bool bHelp)
{
    if (bQuery || bHelp) {
        Asura_CommandConsole::Printf("Sets whether the home button menu is enabled");
    }
    else {
        SetEnabled(bEnable);
    }
    return true;
}

// Disabling the menu also drops its state and the ban icon.
void Asura_Wii_HomeButtonMenu::SetEnabled(bool bEnabled)
{
    if (!bEnabled) {
        m_uState = 0;
        m_uBanIconMode = 0;
    }
    s_bEnabled = bEnabled;
}
