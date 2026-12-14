#ifndef ASURA_WII_HOMEBUTTONMENU_H
#define ASURA_WII_HOMEBUTTONMENU_H

#include "RVL_HBM.h"
struct TPLPalette;
// Wii HOME Button menu. Set-up, controller handling, drawing, whether the game currently allows it, and the ban
// icon shown when it doesn't.
class Asura_Wii_HomeButtonMenu {
public:
    static void Initialise();
    static void InitialiseSound();
    static void Shutdown();
    static bool IsActive();
    static bool IsAllowed();
    static void Allow(bool bAllow);
    static void SetEnabled(bool bEnabled);
    static void ProcessController();
    static void Render();
    static void RenderMenu();
    static void DrawBanIcon(unsigned char alpha);
    static void InitHomeButtonInfo(HBMDataInfo *pxHbmInfo);
    static bool ConsoleCmd_Allow(bool bAllow, bool bQuery, bool bHelp);
    static bool ConsoleCmd_Enable(bool bEnable, bool bQuery, bool bHelp);
    static void ClearScreen();

    static HBMControllerData m_xHbmControllerData;
    static HBMDataInfo m_xHbmDataInfo;
    static unsigned int m_uState;
    static void *m_pSoundFile;
    static void *m_pSoundMemory;
    static unsigned long m_xBanIconTime;
    static unsigned int m_uBanIconMode;
    static TPLPalette *m_xIconTpl;
    static bool s_bInitialised;
    static bool s_bEnabled;
};

#endif
