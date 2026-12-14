#ifndef SIMP_MARGE_HUD_H
#define SIMP_MARGE_HUD_H

#include "Simp_Player_HUD.h"

// Marge's HUD. Health and power bars, Maggie, the mob order icons (build, destroy, wait), the soft lock target,
// the item and global counters, and her collectibles. State lives in statics shared by every Marge HUD.
class Simp_Marge_HUD : public Simp_Player_HUD {
public:
    Simp_Marge_HUD(Simp_ClientEntity_PhysicalObject *pxActor);
    virtual ~Simp_Marge_HUD();
    virtual void Update();
    virtual unsigned int GetPlayerHudMenuID() const;
    virtual unsigned int GetPlayerHealthBarID() const;
    virtual unsigned int GetPlayerPowerBarID() const;
    virtual void RenderPlayerSpecificTarget(float fLeft, float fRight, float fTop, float fBottom, bool bShow);
    virtual bool PlayerHasCollectible(unsigned int uIndex);
    virtual void CheckForUpgrades();
    virtual Simp_CollectibleTracking *GetCollectibleData() const { return s_axCollectibles; }
    virtual void SetHealthActive(bool bActive) { s_bHealthActive = bActive; }
    virtual bool ShouldShowSoftLock();
    virtual void SetPlayerCameraVisible(bool bVisible) { s_bCameraActive = bVisible; }
    virtual void SetPlayerIsInvincible(bool bInvincible, bool bFlag) { s_bInvincible = bInvincible; s_bInvincibleFlash = bFlag; }
    virtual void SetPowerBarVisible(bool bVisible) { s_bPowerBarVisible = bVisible; }

    static void Initialise(bool bFlag);
    static void Shutdown();
    static Simp_CollectibleTracking s_axCollectibles[16];
    static bool s_bHUDVisible;
    static bool s_bHealthActive;
    static bool s_bMaggieActive;
    static bool s_bTargetOn;
    static bool s_bShowBuildIcon;
    static bool s_bShowDestroyIcon;
    static bool s_bShowWaitIcon;
    static bool s_bShowNPCIcon;
    static bool s_bShowItemCounter;
    static bool s_bShowGlobalCounter;
    static bool s_bMargeMob2WasAvailable;
    static bool s_bCameraActive;
    static bool s_bInvincible;
    static bool s_bInvincibleFlash;
    static bool s_bPowerBarVisible;
    static bool s_bShowPlayerCollectible;
    static unsigned int s_uNumCollectibles;
    static unsigned int s_uTotalCollectibles;
    static float s_fCollectibleTimeout;
    static bool s_bBullhornOn;
    static bool s_bOrdersOn;
    static void ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles);
    // Posts the collectible counts to the HUD menu.
    static void UpdatePlayerCollectible();
    static void SetupStatics();
    // Bit index of a level's collectible, or -1 if there isn't one.
    static int GetCollectibleBitIndex(int iLevel, int iCollectible);
    static int GetCollectibleBitIndex(char *pcLevelName, int iCollectible);
    static bool DoesCollectibleExistInGame(int iCollectible);
    static int GetNumberOfValidCollectiblesInGame();
};
typedef char MargeHUDSize[sizeof(Simp_Marge_HUD) == 36 ? 1 : -1];

#endif
