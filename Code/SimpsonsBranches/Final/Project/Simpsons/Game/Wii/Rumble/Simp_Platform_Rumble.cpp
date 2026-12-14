// Wii rumble setup. Each of the game's rumble effects is a short "hit" rumble with a given strength and length.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Rumble_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// DOES_NOTHING: the Wii has no rumble setup or shutdown of its own.
void Asura_Rumble_System::PlatformProject_Initialise()
{
}

void Asura_Rumble_System::PlatformProject_Shutdown()
{
}

// Effects 0..6 rumble the player's own controller. 7..13 are positional world rumbles that also have a range.
void Simp_Rumble_System::PlatformCreateSimpRumbles()
{
    Asura_HUDRumble_Template xHUDTemplate;
    Asura_WorldRumble_Template xWorldTemplate;

    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.5f, 0.0f, 2.0f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_USE, xHUDTemplate);
    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.5f, 0.0f, 2.0f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_HUD_LIGHT, xHUDTemplate);
    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.5f, 0.0f, 0.5f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_HUD_LIGHT_SHORT, xHUDTemplate);
    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.8f, 0.0f, 2.0f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_HUD_MEDIUM, xHUDTemplate);
    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.8f, 0.0f, 0.5f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_HUD_MEDIUM_SHORT, xHUDTemplate);
    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 1.0f, 0.0f, 2.0f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_HUD_HEAVY, xHUDTemplate);
    xHUDTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 1.0f, 0.0f, 2.0f, 1);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_HUD_HEAVY_HIT, xHUDTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.5f, 0.0f, 1.0f, 1, 2.5f, 1.0f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_LIGHT, xWorldTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.5f, 0.0f, 0.5f, 1, 2.5f, 1.0f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_LIGHT_SHORT, xWorldTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.8f, 0.0f, 2.0f, 1, 5.0f, 1.0f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_MEDIUM_LONG, xWorldTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.8f, 0.0f, 1.0f, 1, 7.5f, 2.0f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_MEDIUM, xWorldTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 0.8f, 0.0f, 0.5f, 1, 7.5f, 2.0f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_MEDIUM_SHORT, xWorldTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 1.0f, 0.0f, 2.0f, 1, 15.0f, 2.5f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY_LONG, xWorldTemplate);
    xWorldTemplate.Create(Asura_Rumble_System::ASURA_STANDARD_RUMBLE_HIT, 1.0f, 0.0f, 1.0f, 1, 15.0f, 2.5f);
    CreateSimpRumble(SIMP_RUMBLE_EFFECT_WORLD_HEAVY, xWorldTemplate);
}
