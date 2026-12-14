#ifndef SIMP_BART_HUD_H
#define SIMP_BART_HUD_H

#include "Simp_Player_HUD.h"
// Bart's HUD, on top of the player HUD. Health and power bars, ammo, wings and collectibles.
class Simp_Bart_HUD : public Simp_Player_HUD {
public:
    Simp_Bart_HUD(Simp_ClientEntity_PhysicalObject *pxActor);
    virtual ~Simp_Bart_HUD();
    virtual void Update();
    virtual void Render();
    void Render_BartWings();
    virtual unsigned int GetPlayerHudMenuID() const;
    virtual unsigned int GetPlayerHealthBarID() const;
    virtual unsigned int GetPlayerPowerBarID() const;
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
    static bool s_bNearHook;
    static bool s_bWasNearHook;
    static bool s_bBartEggAmmoVisible;
    static bool s_bBartGeodeAmmoVisible;
    static bool s_bBartPillAmmoVisible;
    static bool s_bBartPineconeAmmoVisible;
    static bool s_bBartCorkAmmoVisible;
    static bool s_bBartBaseballAmmoVisible;
    static bool s_bBartM80AmmoVisible;
    static bool s_bBartGoldbrickAmmoVisible;
    static bool s_bBartAtomAmmoVisible;
    static bool s_bBartCoinAmmoVisible;
    static bool s_bBartTunaAmmoVisible;
    static bool s_bBartHaloAmmoVisible;
    static bool s_bBartman2WasAvailable;
    static bool s_bSlingshot2WasAvailable;
    static bool s_bGrappleWasAvailable;
    static bool s_bCameraActive;
    static bool s_bInvincible;
    static bool s_bInvincibleFlash;
    static bool s_bPowerBarVisible;
    static bool s_bShowPlayerCollectible;
    static unsigned int s_uNumCollectibles;
    static unsigned int s_uTotalCollectibles;
    static float s_fCollectibleTimeout;
    static bool s_bCatapultVisible;
    static unsigned int s_uCatapultLevel;
    static unsigned int s_uGlideLevel;
    static float s_fNextRingX;
    static unsigned int s_xNextRingGuid;
    static bool s_bIsCountingUp;
    static float s_fArrowSizeCounter;
    static void ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles);
    // Posts the collectible-count messages to the HUD.
    static void UpdatePlayerCollectible();
    static void SetupStatics();
    static int GetCollectibleBitIndex(int iLevel, int iCollectible);
    static int GetCollectibleBitIndex(char *pcLevelName, int iCollectible);
    static bool DoesCollectibleExistInGame(int iCollectible);
    static int GetNumberOfValidCollectiblesInGame();
};
typedef char BartHUDSize[sizeof(Simp_Bart_HUD) == 36 ? 1 : -1];

#endif
