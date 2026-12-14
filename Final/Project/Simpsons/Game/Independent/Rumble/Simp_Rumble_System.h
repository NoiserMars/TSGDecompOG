#ifndef SIMP_RUMBLE_SYSTEM_H
#define SIMP_RUMBLE_SYSTEM_H

#include "Asura_Rumble_System.h"

// Rumble effects. 0..6 are controller (HUD) rumbles, 7..13 world rumbles. Named by strength (light, medium,
// heavy) and length (short, long).
enum SimpRumbleEffect {
    SIMP_RUMBLE_EFFECT_USE = 0,
    SIMP_RUMBLE_EFFECT_HUD_LIGHT = 1,
    SIMP_RUMBLE_EFFECT_HUD_LIGHT_SHORT = 2,
    SIMP_RUMBLE_EFFECT_HUD_MEDIUM = 3,
    SIMP_RUMBLE_EFFECT_HUD_MEDIUM_SHORT = 4,
    SIMP_RUMBLE_EFFECT_HUD_HEAVY = 5,
    SIMP_RUMBLE_EFFECT_HUD_HEAVY_HIT = 6,
    SIMP_RUMBLE_EFFECT_WORLD_LIGHT = 7,
    SIMP_RUMBLE_EFFECT_WORLD_LIGHT_SHORT = 8,
    SIMP_RUMBLE_EFFECT_WORLD_MEDIUM_LONG = 9,
    SIMP_RUMBLE_EFFECT_WORLD_MEDIUM = 10,
    SIMP_RUMBLE_EFFECT_WORLD_MEDIUM_SHORT = 11,
    SIMP_RUMBLE_EFFECT_WORLD_HEAVY_LONG = 12,
    SIMP_RUMBLE_EFFECT_WORLD_HEAVY = 13,
    SIMP_NUM_RUMBLE_EFFECTS = 14
};

// Rumble system. Effect templates created at start-up; play on a player's controller or at a world pos, stop,
// and query whether a player's rumble is on.
class Simp_Rumble_System {
public:
    static void Initialise();
    static void Update();
    static void PlatformCreateSimpRumbles();
    static void CreateSimpRumble(SimpRumbleEffect eEffect, const Asura_HUDRumble_Template &xTemplate);
    static void CreateSimpRumble(SimpRumbleEffect eEffect, const Asura_WorldRumble_Template &xTemplate);
    // Plays an effect on a player's controller. Returns the rumble handle, or -1.
    static int PlayRumble(SimpRumbleEffect eEffect, unsigned int uActorGuid);
    static int PlayRumble(SimpRumbleEffect eEffect, Asura_Vector_3 xPosition);
    static int PlayAnyRumble(SimpRumbleEffect eEffect, unsigned int uActorGuid, Asura_Vector_3 xPosition);
    static void StopRumble(int iRumbleHandle);
    static bool IsRumbleActive(unsigned int uPlayer);
    static bool GetRumblerPosition(unsigned int uPlayerGuid, Asura_Vector_3 &xPosition);

    static Asura_HUDRumble_Template s_axHUDRumbleTemplates[14];
    static Asura_WorldRumble_Template s_axWorldRumbleTemplates[14];
    static unsigned int s_auPlayerActorGuids[5];
};

#endif
