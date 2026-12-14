// Player scores and gas. One score slot per player (or hot-seat turn). Adding score updates the slot and fires the
// lead and score-band interactions. Bite Night: points text rises from the eating character to the player's score
// pos.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Score_System.h"
#include "Simp_Settings.h"
#include "Simp_Game_Core.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Asura_HashedList.h"
#include "Asura_Network.h"
#include "Asura_Camera.h"
#include "Asura_Font_System.h"
#include "Asura_Timers.h"
#include "Asura_CommandConsole.h"
#include "Asura_CommandConsole_VarRepository.h"
#include "Asura_Vector_2.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "MSL_string.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Start and end screen positions for the Bite Night score text (player 2 mirrors them). In a quick-draw level it
// starts at the player's own position instead.
static Asura_Vector_2 dbg_xSUPERFOOD_HUD_POSITION_END(0.3f, 0.14f);
static Asura_Vector_2 dbg_xSUPERFOOD_HUD_POSITION_START_SBS(0.35f, 0.55f);
static Asura_Vector_2 dbg_xSUPERFOOD_HUD_POSITION_START_QD1(0.5f, 0.28f);
static Asura_Vector_2 dbg_xSUPERFOOD_HUD_POSITION_START_QD2(0.5f, 0.85f);

// One score shown rising on screen.
class Score_Cache_Data {
public:
    Score_Cache_Data()
        : m_xStart(0.0f, 0.0f), m_xEnd(0.0f, 0.0f), m_fTime(0.0f), m_iScore(0), m_fSpeed(4.0f / 3.0f), m_bActive(false),
          m_bPlayer2(false)
    {
    }
    // Moves the score along its path and prints it. Green when positive, red otherwise; grows over the first half.
    void Render(float fTimeSlice)
    {
        if (!m_bActive)
        {
            return;
        }
        m_fTime += fTimeSlice * m_fSpeed;
        if (m_fTime > 1.0f)
        {
            m_bActive = false;
            return;
        }
        float fT = m_fTime * m_fTime;
        Asura_Vector_2 xPos = m_xStart * (1.0f - fT) + m_xEnd * fT;
        unsigned int uColour = m_iScore > 0 ? 0xff00ff00 : 0xffff0000;
        float fScale = 1.0f;
        if (m_fTime < 0.5f)
        {
            fScale = m_fTime / 0.5f;
        }
        Asura_Font_System::Print(xPos.x, xPos.y, fScale, uColour,
                                 ASURA_TEXTFORMAT_RELATIVEPOSITION | ASURA_TEXTFORMAT_CENTREJUSTIFIED |
                                     ASURA_TEXTFORMAT_VERTICALCENTREJUSTIFIED | ASURA_TEXTFORMAT_FORMATSTRING |
                                     ASURA_TEXTFORMAT_DROPSHADOWS,
                                 "%d", m_iScore);
    }

    Asura_Vector_2 m_xStart;
    Asura_Vector_2 m_xEnd;
    float m_fTime;
    int m_iScore;
    float m_fSpeed;
    bool m_bActive;
    bool m_bPlayer2;
};

// Scores on screen, and the characters the two players feed.
class Score_Cache {
public:
    Score_Cache()
    {
        m_uPlayer1NPCGuid = ASURA_GUID_UNREGISTERED;
        m_uPlayer2NPCGuid = ASURA_GUID_UNREGISTERED;
    }
    void Reset()
    {
        for (int i = 0; i < 10; ++i)
        {
            m_axData[i].m_bActive = false;
        }
    }

    Score_Cache_Data m_axData[10];
    unsigned int m_uPlayer1NPCGuid;
    unsigned int m_uPlayer2NPCGuid;
};

static Score_Cache g_xScoreCache;

// Score difference at which the Bite Night score band changes.
static int g_iScoreBand1 = 200;
static int g_iScoreBand2 = 500;

Simp_Score Simp_Score_System::s_axScore[2];
int Simp_Score_System::s_iCurrentHotSeatPlayer;
bool Simp_Score_System::s_bIsQuickDraw;

// The two Wii moments where players take turns on one controller.
static inline bool IsHotSeatGameType()
{
    return Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS ||
           Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING;
}

void Simp_Score_System::AddConsoleVars()
{
    Asura_CommandConsole::AddVar(L"WiiMoments.SuperFood.ScoreBand1", &g_iScoreBand1, 0, 1000000,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"WiiMoments.SuperFood.ScoreBand2", &g_iScoreBand2, 0, 1000000,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Simp_Score_System::Initialise()
{
    g_xScoreCache.Reset();
    for (int i = 0; i < 2; ++i)
    {
        s_axScore[i].m_uPlayerGuid = ASURA_GUID_UNREGISTERED;
        s_axScore[i].m_iScore = 0;
        s_axScore[i].m_iGas = 50;
    }
    s_iCurrentHotSeatPlayer = 0;
    g_xScoreCache.m_uPlayer1NPCGuid = ASURA_GUID_UNREGISTERED;
    g_xScoreCache.m_uPlayer2NPCGuid = ASURA_GUID_UNREGISTERED;
    s_bIsQuickDraw = false;

    if (Simp_Settings::s_eGameType != SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD)
    {
        return;
    }

    // A quick-draw level's name ends in 'd' before its extension.
    const char *pcLevelName = Simp_Settings::s_acLevelName;
    if (pcLevelName && *pcLevelName && *pcLevelName != '.')
    {
        const char *pcDot = strchr(pcLevelName, '.');
        if (pcDot && (pcDot[-1] == 'd' || pcDot[-1] == 'D'))
        {
            s_bIsQuickDraw = true;
        }
    }

    // Find the characters the players feed.
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
        if (pxNPC)
        {
            unsigned int uGuid = pxNPC->GetGuid();
            switch (pxNPC->m_uActorBlueprintHashID)
            {
            case 0x65ecce87:   // SF_Homer
                g_xScoreCache.m_uPlayer1NPCGuid = uGuid;
                break;
            case 0x4cad0c1b:   // SF_Barney; "sf_barney"
            case 0x65884b02:   // SF_Akira; "sf_akira"
            case 0x6ab0fd73:   // SF_ComicBookGuy; "sf_comicbookguy"
                g_xScoreCache.m_uPlayer2NPCGuid = uGuid;
                break;
            }
        }
    }
}

void Simp_Score_System::Shutdown()
{
    s_iCurrentHotSeatPlayer = 0;
    g_xScoreCache.Reset();
    g_xScoreCache.m_uPlayer1NPCGuid = ASURA_GUID_UNREGISTERED;
    g_xScoreCache.m_uPlayer2NPCGuid = ASURA_GUID_UNREGISTERED;
}

void Simp_Score_System::Render()
{
    if (Simp_Settings::s_eGameType != SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD)
    {
        return;
    }
    Asura_Font_System::SetFont(0);
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    for (int i = 0; i < 10; ++i)
    {
        g_xScoreCache.m_axData[i].Render(fTimeSlice);
    }
}

void Simp_Score_System::RequestRestart()
{
    Initialise();
    Simp_Game_Core::ResetForceEnableControls();
}

// Outside the Wii moments a win or fail always goes ahead. In a hot-seat game it moves on to the next player's turn
// and only goes ahead after the last player.
bool Simp_Score_System::RequestWinFail(bool bWin)
{
    if (!Simp_Settings::IsWiiMoment())
    {
        return true;
    }
    if (IsHotSeatGameType())
    {
        if (++s_iCurrentHotSeatPlayer < (int)Simp_Settings::s_uNumberOfLocalPlayers)
        {
            return false;
        }
        --s_iCurrentHotSeatPlayer;
        return true;
    }
    s_iCurrentHotSeatPlayer = 0;
    return true;
}

Simp_Score *Simp_Score_System::FindScore(unsigned int uPlayerGuid, bool bCreate)
{
    int iFreeSlot = -1;
    for (int i = 0; i < 2; ++i)
    {
        unsigned int uGuid = s_axScore[i].m_uPlayerGuid;
        if (uGuid == uPlayerGuid)
        {
            return &s_axScore[i];
        }
        if (uGuid == ASURA_GUID_UNREGISTERED && iFreeSlot == -1)
        {
            iFreeSlot = i;
        }
    }
    if (bCreate && iFreeSlot != -1)
    {
        Simp_Score *pxScore = &s_axScore[iFreeSlot];
        pxScore->m_iScore = 0;
        pxScore->m_iGas = 50;
        pxScore->m_uPlayerGuid = uPlayerGuid;
        return pxScore;
    }
    return 0;
}

// Who leads a two-player Wii moment: 1 the first player, -1 the second, 0 neither (a draw, or one player).
static inline int GetLeadingPlayer()
{
    if (!Simp_Settings::IsWiiMoment())
    {
        return 0;
    }
    if (IsHotSeatGameType() && Simp_Settings::s_uNumberOfLocalPlayers == 1)
    {
        return 0;
    }
    Simp_Score *pxScore1 = Simp_Score_System::FindScore(1000, false);
    int iScore1 = pxScore1 ? pxScore1->m_iScore : 0;
    Simp_Score *pxScore2 = Simp_Score_System::FindScore(1001, false);
    int iScore2 = pxScore2 ? pxScore2->m_iScore : 0;
    if (iScore1 > iScore2)
    {
        return 1;
    }
    return iScore1 < iScore2 ? -1 : 0;
}

// The direction a character faces.
static inline Asura_Vector_3 GetForward(const Asura_Matrix_3x3 &xOrientation)
{
    return Asura_Vector_3(xOrientation.e13, xOrientation.e23, xOrientation.e33);
}

void Simp_Score_System::AddScore(int iScore, unsigned int uPlayerGuid)
{
    int iLeader = GetLeadingPlayer();
    int iScoreBand = GetScoreBand();

    Simp_Score *pxScore = FindScore(uPlayerGuid, true);
    if (pxScore)
    {
        pxScore->m_iScore += iScore;
        if (Simp_Settings::s_eGameType != SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD && pxScore->m_iScore < 0)
        {
            pxScore->m_iScore = 0;
        }
    }

    if (Asura_Network::s_pfnProject_ServerMessageHandler)
    {
        int iNewLeader = GetLeadingPlayer();
        if (iLeader != iNewLeader)
        {
            switch (iNewLeader)
            {
            case -1:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_PLAYER_2_TAKES_LEAD);
                break;
            case 0:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_BECOMES_DRAWN);
                break;
            case 1:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_PLAYER_1_TAKES_LEAD);
                break;
            }
        }
        int iNewScoreBand = GetScoreBand();
        if (iScoreBand != iNewScoreBand)
        {
            switch (iNewScoreBand)
            {
            case 2:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_PLAYER_1_FAR_AHEAD);
                break;
            case 1:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_PLAYER_1_AHEAD);
                break;
            case 0:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_EVEN);
                break;
            case -1:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_PLAYER_2_AHEAD);
                break;
            case -2:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SCORE_PLAYER_2_FAR_AHEAD);
                break;
            }
        }
    }

    if (Simp_Settings::s_eGameType != SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD)
    {
        return;
    }

    // Take a free score display, or else the one furthest along.
    int iSlot = 0;
    float fFurthest = -1.0f;
    for (int i = 0; i < 10; ++i)
    {
        if (g_xScoreCache.m_axData[i].m_bActive)
        {
            if (g_xScoreCache.m_axData[i].m_fTime > fFurthest)
            {
                fFurthest = g_xScoreCache.m_axData[i].m_fTime;
                iSlot = i;
            }
        }
        else
        {
            iSlot = i;
            break;
        }
    }

    Score_Cache_Data *pxData = &g_xScoreCache.m_axData[iSlot];
    pxData->m_bActive = true;
    pxData->m_fTime = 0.0f;
    bool bPlayer2 = uPlayerGuid != 1000;
    pxData->m_iScore = iScore;
    pxData->m_fSpeed = 4.0f / 3.0f;
    pxData->m_xEnd = dbg_xSUPERFOOD_HUD_POSITION_END;
    pxData->m_xStart = dbg_xSUPERFOOD_HUD_POSITION_START_SBS;
    if (bPlayer2)
    {
        pxData->m_xEnd.x = 1.0f - pxData->m_xEnd.x;
        pxData->m_xStart.x = 1.0f - pxData->m_xStart.x;
    }
    pxData->m_bPlayer2 = bPlayer2;
    if (s_bIsQuickDraw)
    {
        pxData->m_xStart = bPlayer2 ? dbg_xSUPERFOOD_HUD_POSITION_START_QD2 : dbg_xSUPERFOOD_HUD_POSITION_START_QD1;
    }

    // Start at the character being fed, if there is one.
    Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(bPlayer2 ? g_xScoreCache.m_uPlayer2NPCGuid
                                                                            : g_xScoreCache.m_uPlayer1NPCGuid);
    if (pxNPC)
    {
        Asura_Vector_3 xPosition = *pxNPC->GetPosition();
        xPosition.y -= 1.1f;
        if (!s_bIsQuickDraw)
        {
            xPosition += GetForward(*pxNPC->GetOrientation()) * 1.0f;
        }
        Asura_Camera::ProjectWorldCoordsToScreenSpace(xPosition, false);
        pxData->m_xStart.x = xPosition.x;
        pxData->m_xStart.y = xPosition.y;
    }
}

int Simp_Score_System::GetScore(unsigned int uGuid)
{
    Simp_Score *pxScore = FindScore(uGuid, false);
    return pxScore ? pxScore->m_iScore : 0;
}

// How far the first player leads in Bite Night: 2 / 1 past the second / first band, -1 / -2 behind them, else 0.
#pragma auto_inline off
int Simp_Score_System::GetScoreBand()
{
    if (Simp_Settings::s_eGameType != SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD)
    {
        return 0;
    }
    int iScore1 = GetScore(1000);
    int iScore2 = GetScore(1001);
    int iDifference = iScore1 - iScore2;
    if (iDifference > g_iScoreBand2)
    {
        return 2;
    }
    if (iDifference > g_iScoreBand1)
    {
        return 1;
    }
    if (iDifference < -g_iScoreBand2)
    {
        return -2;
    }
    if (iDifference < -g_iScoreBand1)
    {
        return -1;
    }
    return 0;
}

#pragma auto_inline reset
void Simp_Score_System::AddScoreToActivePlayer(int iScore)
{
    for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
        if (pxPlayer && pxPlayer->IsActive())
        {
            unsigned int uGuid = pxPlayer->m_uOwnerGUID;
            if (IsHotSeatGameType())
            {
                uGuid = 1000 + s_iCurrentHotSeatPlayer;
            }
            AddScore(iScore, uGuid);
            return;
        }
    }
}

int Simp_Score_System::GetScoreForActivePlayer()
{
    for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
        if (pxPlayer && pxPlayer->IsActive())
        {
            unsigned int uGuid = pxPlayer->m_uOwnerGUID;
            if (IsHotSeatGameType())
            {
                uGuid = 1000 + s_iCurrentHotSeatPlayer;
            }
            return GetScore(uGuid);
        }
    }
    return 0;
}

int Simp_Score_System::GetGas(unsigned int uGuid)
{
    if (Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD)
    {
        // "SuperFood.P1.Gas" / "SuperFood.P2.Gas"
        return Asura_CommandConsole_VarRepository::GetIntValue(uGuid == 1000 ? 0x1d82f661 : 0x1d910de2);    // "SuperFood.P1.Gas", "SuperFood.P2.Gas"
    }
    Simp_Score *pxScore = FindScore(uGuid, false);
    return pxScore ? pxScore->m_iGas : 50;
}

void Simp_Score_System::ProcessMessage(const Simp_Msg_Add_Score *pxData)
{
    if (!pxData)
    {
        return;
    }
    int iGasToAdd;
    unsigned int uPlayerGuid = 1000 + pxData->m_bPlayer2;
    if (IsHotSeatGameType())
    {
        uPlayerGuid = 1000 + s_iCurrentHotSeatPlayer;
    }
    iGasToAdd = pxData->m_iGas;
    Simp_Score *pxScore = FindScore(uPlayerGuid, true);
    if (pxScore)
    {
        int iGas = pxScore->m_iGas + iGasToAdd;
        pxScore->m_iGas = iGas < 0 ? 0 : (iGas > 100 ? 100 : iGas);
    }
    AddScore(pxData->m_iScore, uPlayerGuid);
}
