#ifndef SIMP_PLAYER_HUD_H
#define SIMP_PLAYER_HUD_H

#include "Simp_Generic_HUD.h"
#include "Simp_Pickups.h"
#include "Simp_HUD_HashPair.h"
class Asura_Vector_3;
class Simp_MsgData_RegisterHousesWithHUD;

// One level's collectible IDs, the way the character HUDs keep them.
class Simp_CollectibleTracking {
public:
    char *m_pszLevelName;
    int m_aiCollectibleID[16];
};
typedef char SimpCollectibleTrackingSize[sizeof(Simp_CollectibleTracking) == 68 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Base of the four character HUDs.
// Health, power, buddy status, target lock, collectible/cliche/power-up interrupts, tutorial text, objectives,
// checkpoints, subtitles, house status, trigger counters, split-screen HUD moves.
// Most of the state is static and shared by every player HUD.
//-----------------------------------------------------------------------------
class Simp_Player_HUD : public Simp_Generic_HUD {
public:
    Simp_Player_HUD(Simp_ClientEntity_PhysicalObject *pxActor);
    static unsigned int GetNumberOfCliches(int iLevel);
    static unsigned int GetNumberOfClichesFound(int iLevel);
    virtual ~Simp_Player_HUD();
    virtual void Update();
    virtual void Render();
    virtual void RepositionPlayerHUDForSplitscreen();
    virtual void UnrepositionPlayerHUDForSplitscreen();
    virtual unsigned int GetNumberOfCollectiblesFoundInLevel(int iLevel);
    virtual unsigned int GetNumberOfCollectiblesInLevel(int iLevel);
    virtual void RenderLockedHUD(const Simp_ClientEntity_PhysicalObject *pxObject, bool bTargeting, bool bLocked,
                                 bool bHealthBarOnly, bool bInvertHealth, bool bIsDestructible);
    virtual unsigned int GetPlayerHudMenuID() const;
    virtual unsigned int GetPlayerHealthBarID() const;
    virtual unsigned int GetPlayerPowerBarID() const;
    virtual const HashPair *GetRepositionList() const;
    virtual unsigned int GetRepositionListSize() const;
    virtual void RenderTarget();
    virtual void RenderPlayerSpecificTarget(float fX, float fY, float fWidth, float fHeight, bool bFlag);
    virtual bool PlayerHasCollectible(unsigned int /*uCollectible*/) { return false; }
    virtual void CheckForUpgrades();
    virtual Simp_CollectibleTracking *GetCollectibleData() const { return 0; }
    virtual void SetHealthActive(bool /*bActive*/) {}
    virtual bool ShouldShowSoftLock() { return false; }
    virtual void SetPlayerCameraVisible(bool /*bVisible*/) {}
    virtual void SetPlayerIsInvincible(bool /*bInvincible*/, bool /*bFlag*/) {}
    virtual bool ShouldHideCameraIcon() { return false; }
    virtual void SetPowerBarVisible(bool /*bVisible*/) {}
    virtual bool ShouldShowZeroHealth();

    static void SetupStatics();
    // Sets up the HUD counter for a trigger. A zero GUID or type clears every counter.
    static void SetupHUDTrigger(unsigned int uTriggerGUID, int iWidgetStyle);
    // HUD counter kinds. The game has five; only COUNTER_NONE is named so far.
    enum COUNTER_TYPE { COUNTER_NONE };
    // Gesture icons (1..5) the font system asks the HUD to show. Not named yet.
    enum GESTURE_ICON { GESTURE_ICON_NONE };
    static void ShowGestureIcon(GESTURE_ICON eIcon);
    static void DisplayTutorialText(unsigned int uHashID, unsigned int uTextID);
    static void DisplayClicheInterrupt(unsigned int uClicheID);
    static void DisplayPowerupInterrupt(unsigned int uPowerup);
    static void DisplayBartCollectibleInterrupt();
    static void DisplayHomerCollectibleInterrupt();
    static void DisplayLisaCollectibleInterrupt();
    static void DisplayMargeCollectibleInterrupt();
    static void DisplayPowerCollectionInterrupt();
    static void DisplayInvincibilityInterrupt();
    static bool CommandConsoleMenuInitHook(bool bHelp);
    static bool CommandConsoleMenuShutdownHook(bool bHelp);
    static void NotifyHUDOfCheckpointLoaded(bool bLoaded);
    static void ObjectiveScreenOpened();
    static bool IsClicheValid(int iCliche);
    static void Initialise();
    static void Shutdown();
    // Recounts the collectibles found in the current level.
    void RecalculateCollectibleCounts();
    static void RegisterHousesWithHUD(const Simp_MsgData_RegisterHousesWithHUD *pxData);
    static void UpdateHouseStatusHUD();
    static void ResetForNewLevel();
    static void NotifyOfNewObjective();
    static void NotifyOfObjectiveComplete();
    static void RepositionHUDForSplitscreen(unsigned int uMenuID, const HashPair *pxRepositionList,
                                            unsigned int uListSize, Asura_Vector_3 **ppxSavedPositions);
    static void UnrepositionHUDForSplitscreen(unsigned int uMenuID, const HashPair *pxRepositionList,
                                              unsigned int uListSize, Asura_Vector_3 **ppxSavedPositions);
    static void RepositionGlobalHUDForSplitscreen();
    static void UnrepositionGlobalHUDForSplitscreen();
    static void NotifyHUDOfCheckpoint();
    static void SetCanDropin(bool bCanDropin);               // never set on a single-player level
    static void RenderSubtitles(const wchar_t *pwszText);
    static float GetCollectibleTimeout();

    // Every level's cliche IDs, laid out like the character HUDs' collectible tables.
    static Simp_CollectibleTracking s_axCliches[20];
    static unsigned int s_uReferences;
    static bool s_bCameraIconActive;
    static bool s_bPlayerHealthBarActive;
    static bool s_bBuddyHealthBarActive;
    static unsigned int s_uBuddyFrame;
    static unsigned int s_uBuddyHealth;
    static bool s_bBuddyIsIdle;
    static bool s_bBuddyIsRunning;
    static bool s_bBuddyIsFighting;
    static bool s_bBartIsBuddy;
    static bool s_bHomerIsBuddy;
    static bool s_bLisaIsBuddy;
    static bool s_bMargeIsBuddy;
    static bool s_bCollectibleHUDActive;
    static unsigned int s_uCollectibleToShow;
    static unsigned int s_uClicheToShow;
    static unsigned int s_uPowerupToShow;
    static bool s_bPowerBarVisible;
    static bool s_bDisplayTutorialText;
    static float s_fTutorialTextTimeoutStart;
    static float s_fCollectibleTimeoutStart;
    static unsigned int s_uNumActiveClicheInterrupts;
    static unsigned int s_uNumActiveCollectibleInterrupts;
    static unsigned int s_uNumActivePowerupInterrupts;
    static unsigned int s_uLastHealthLevel;
    static bool s_bBossHealthEnabled;
    static unsigned int s_uCurrentBoss;
    static bool s_bShowNoSwitchIcon;
    static bool s_bInvincible;
    static bool s_bObjectiveNotificationVisible;
    static bool s_bObjectiveCompleteVisible;
    static bool s_bSubtitleVisible;
    static bool s_bCheckpointVisible;
    static float s_fCheckpointTimeout;
    // Gesture icon ShowGestureIcon was asked to show.
    static GESTURE_ICON s_eGestureToShow;
    static float s_fGestureTimeout;
    static bool s_bCheckpointLoaded;
    static bool s_bCanDropin;
    static float s_fObjectiveTimeout;
    static bool s_bSinglePlayerLevel;
    static float s_fBuddyStatusTimeoutStart;
    static unsigned int s_uMaxHealthLevel;
    static bool s_bForceHomerBallOn;
    static float s_fInterruptScreenTimeout;
    static bool s_bInterruptContinueButtonActive;
    static bool s_bDisableInterruptScreens;
    static bool s_bHouseHUDEnabled;
    static unsigned int s_auHouseStatus[3];
    static unsigned int s_auHouseGuids[3];
    static bool s_abHouseDestroyed[3];
    static float s_fLeftScreenXOffset;
    static float s_fRightScreenXOffset;
    // Saved positions of the shared HUD's repositioned elements.
    static Asura_Vector_3 *s_pxOriginalElementPositions;
    static unsigned int s_uTriggerGUID;
    static COUNTER_TYPE s_eCounterType;
    static bool s_abCounterEnabled[5];
    static char *s_apszCounterNames[5];
    static const unsigned int s_auCounterHash[5];
    static const bool s_abCounterNeedsHundredths[5];

    SIMP_PICKUPS m_ePlayerCollectibleType;      // 0x08 SIMP_NUM_PICKUPS at first
    float m_fSlowUpdateTimeoutStart;            // 0x0C
    float m_afLastLayoutOffset[3];              // 0x10 layout Render last used; the HUD gets re-laid out when it changes
    Asura_Vector_3 *m_pxSplitscreenSavedPositions;   // 0x1C saved positions of the elements moved for split screen
    unsigned int m_uUpdateCycle;                // 0x20 cycles 0..4 in Update
};
// Layout checks
typedef char PlayerHUDSize[sizeof(Simp_Player_HUD) == 36 ? 1 : -1];
typedef char PlayerHUDCollectibleOffset[(unsigned int)&((Simp_Player_HUD *)0)->m_ePlayerCollectibleType == 8 ? 1 : -1];
typedef char PlayerHUDSlowUpdateOffset[(unsigned int)&((Simp_Player_HUD *)0)->m_fSlowUpdateTimeoutStart == 12 ? 1 : -1];

#endif
