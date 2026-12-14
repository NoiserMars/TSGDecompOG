#ifndef SIMP_HUD_H
#define SIMP_HUD_H

// In-level HUD. Open/close, players' scores and gas, the hot-seat game, plus the Wii moment and quick draw HUDs.
class Simp_HUD {
public:
    static void Initialise();
    static void Shutdown();
    static void StartHUD();
    static void StopHUD();
    static void StartStopWiiMomentHUD(bool bStart);
    static void Update();
    static void Render();
    // Sets one player's gas.
    static void SetPlayerGas(int iGas, int iPlayer);

    static bool m_bHUDOpened;
    static int s_iHotSeatPlayer;
    static int s_iActivePlayerScore;
    static int s_aiScore[2];
    static int s_aiGas[2];
    static bool s_bIsHotSeatGame;
    static bool s_bIsWiiMoment;
    static bool s_bIsQuickDraw;
};

#endif
