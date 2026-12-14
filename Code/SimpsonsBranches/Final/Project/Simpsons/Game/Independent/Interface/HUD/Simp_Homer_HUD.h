#ifndef SIMP_HOMER_HUD_H
#define SIMP_HOMER_HUD_H

#include "Simp_Player_HUD.h"

// Homer's HUD. Health and power bars, the Homerball, Helium Homer and Gummi Homer power indicators, and his
// collectibles. State lives in statics shared by every Homer HUD.
class Simp_Homer_HUD : public Simp_Player_HUD {
public:
    Simp_Homer_HUD(Simp_ClientEntity_PhysicalObject *pxActor);
    virtual ~Simp_Homer_HUD();
    virtual void Update();
    virtual unsigned int GetPlayerHudMenuID() const;
    virtual unsigned int GetPlayerHealthBarID() const;
    virtual unsigned int GetPlayerPowerBarID() const;
    virtual bool PlayerHasCollectible(unsigned int uIndex);
    virtual void CheckForUpgrades();
    virtual Simp_CollectibleTracking *GetCollectibleData() const { return s_axCollectibles; }
    virtual void SetHealthActive(bool bActive) { s_bHealthActive = bActive; }
    virtual void SetPlayerCameraVisible(bool bVisible) { s_bCameraActive = bVisible; }
    virtual void SetPlayerIsInvincible(bool bInvincible, bool bFlag) { s_bInvincible = bInvincible; s_bInvincibleFlash = bFlag; }
    virtual void SetPowerBarVisible(bool bVisible) { s_bPowerBarVisible = bVisible; }

    static void Initialise(bool bFlag);
    static void Shutdown();
    static Simp_CollectibleTracking s_axCollectibles[16];
    static bool s_bHUDVisible;
    static bool s_bHealthActive;
    static bool s_bBoostOn;
    static bool s_bSlamOn;
    static bool s_bSlamInAir;
    static bool s_bHeliumOn;
    static bool s_bGummiOn;
    static bool s_bHeliumHomerWasAvailable;
    static bool s_bGummiHomerWasAvailable;
    static bool s_bCameraActive;
    static bool s_bInvincible;
    static bool s_bInvincibleFlash;
    static bool s_bPowerBarVisible;
    static bool s_bHasHomerBallCalories;
    static bool s_bHasHeliumCalories;
    static bool s_bHasGummiCalories;
    static bool s_bShowPlayerCollectible;
    static unsigned int s_uNumCollectibles;
    static unsigned int s_uTotalCollectibles;
    static float s_fCollectibleTimeout;
    static bool s_bBallOn;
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
typedef char HomerHUDSize[sizeof(Simp_Homer_HUD) == 36 ? 1 : -1];

#endif
