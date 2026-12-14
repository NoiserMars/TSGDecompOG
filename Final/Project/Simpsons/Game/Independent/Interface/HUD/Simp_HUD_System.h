#ifndef SIMP_HUD_SYSTEM_H
#define SIMP_HUD_SYSTEM_H

class Simp_Player_HUD;
class Simp_Generic_HUD;
class Simp_ClientEntity_PhysicalObject;

//-----------------------------------------------------------------------------
// Purpose: HUDs of the actors in the level, up to four player HUD slots. Creates an actor's HUD, finds a
// character's HUD, updates/renders them all (destructible object health bars included).
//-----------------------------------------------------------------------------
class Simp_HUD_System {
public:
    static void Initialise();
    static void Shutdown();
    static void BeginLevel();
    static void Update();
    static void Render();
    static Simp_Generic_HUD *RegisterHUD(Simp_ClientEntity_PhysicalObject *pxActor);
    static void UnregisterHUD(Simp_Generic_HUD *pxHUD);
    static Simp_Player_HUD *GetCharacterHUD(unsigned short uClassification);
    // HUD in a player slot. 0 for an index past the last slot.
    static Simp_Player_HUD *GetHUDByIndex(unsigned int uIndex);
    static void RenderHUDForDestructible(Simp_ClientEntity_PhysicalObject *pxObject, bool bFlag);

    static Simp_Player_HUD *s_apxPlayerSlots[4];
    static unsigned int s_uNumActivePlayers;      // exposed as a console variable
};

#endif
