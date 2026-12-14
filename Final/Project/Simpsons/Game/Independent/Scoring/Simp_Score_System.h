#ifndef SIMP_SCORE_SYSTEM_H
#define SIMP_SCORE_SYSTEM_H

#include "Asura_Guid.h"

// One player's score and gas. GUID 999 marks a free slot.
class Simp_Score {
public:
    Simp_Score() : m_uPlayerGuid(ASURA_GUID_UNREGISTERED), m_iScore(0), m_iGas(50) {}
    unsigned int m_uPlayerGuid;
    int m_iScore;
    int m_iGas;
};

// Add-score message: score and gas to add, and which of the two players gets them.
class Simp_Msg_Add_Score {
public:
    int m_iScore;
    int m_iGas;
    union {
        unsigned int m_uScoreFlags;
        struct {
            unsigned int m_bPlayer2:1, m_uScoreFlagsUnusedBits:31;
        };
    };
};

// Player scores and gas. Add to / read a player's or the active player's score. Also the add-score message, the
// hot-seat and quick-draw games, and win/fail requests.
class Simp_Score_System {
public:
    static void AddConsoleVars();
    static void Initialise();
    static void Shutdown();
    static void Render();
    static void RequestRestart();
    static bool RequestWinFail(bool bWin);
    static Simp_Score *FindScore(unsigned int uPlayerGuid, bool bCreate);
    static void AddScore(int iScore, unsigned int uPlayerGuid);
    static int GetScore(unsigned int uGuid);
    static int GetScoreBand();
    static void AddScoreToActivePlayer(int iScore);
    static int GetScoreForActivePlayer();
    static int GetGas(unsigned int uGuid);
    static void ProcessMessage(const Simp_Msg_Add_Score *pxData);

    static Simp_Score s_axScore[2];
    static int s_iCurrentHotSeatPlayer;
    static bool s_bIsQuickDraw;
};

#endif
