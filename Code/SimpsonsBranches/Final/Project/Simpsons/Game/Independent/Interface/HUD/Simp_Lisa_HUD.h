#ifndef SIMP_LISA_HUD_H
#define SIMP_LISA_HUD_H

#include "Simp_Player_HUD.h"

// Lisa's HUD. Health and power bars, the Hand of Buddha and saxophone power indicators, and her collectibles.
// State lives in statics shared by every Lisa HUD.
class Simp_Lisa_HUD : public Simp_Player_HUD {
public:
    Simp_Lisa_HUD(Simp_ClientEntity_PhysicalObject *pxActor);
    virtual ~Simp_Lisa_HUD();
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
    virtual bool ShouldHideCameraIcon();
    virtual void SetPowerBarVisible(bool bVisible) { s_bPowerBarVisible = bVisible; }
    virtual bool ShouldShowZeroHealth();

    static void Initialise(bool bFlag);
    static void Shutdown();
    static Simp_CollectibleTracking s_axCollectibles[16];
    static bool s_bHUDVisible;
    static bool s_bHealthActive;
    static bool s_bHOBIsActive;
    static bool s_bHOBCanPickup;
    static bool s_bHOBCanFlick;
    static bool s_bHOBCanUseLightning;
    static bool s_bLisaSmashWasAvailable;
    static bool s_bLisaLightningWasAvailable;
    static bool s_bLisaSax2WasAvailable;
    static bool s_bCameraActive;
    static bool s_bInvincible;
    static bool s_bInvincibleFlash;
    static bool s_bPowerBarVisible;
    static bool s_bShowPlayerCollectible;
    static unsigned int s_uNumCollectibles;
    static unsigned int s_uTotalCollectibles;
    static float s_fCollectibleTimeout;
    static bool s_bSaxaphoneOn;
    static void ShowPlayerCollectible(unsigned int uNumCollectibles, unsigned int uTotalCollectibles);
    // Posts the collectible counts to the HUD menu.
    static void UpdatePlayerCollectible();
    // Bit index of a level's collectible, or -1 if there isn't one.
    static int GetCollectibleBitIndex(int iLevel, int iCollectible);
    static int GetCollectibleBitIndex(char *pcLevelName, int iCollectible);
    static bool DoesCollectibleExistInGame(int iCollectible);
    static int GetNumberOfValidCollectiblesInGame();
};
typedef char LisaHUDSize[sizeof(Simp_Lisa_HUD) == 36 ? 1 : -1];

#endif
