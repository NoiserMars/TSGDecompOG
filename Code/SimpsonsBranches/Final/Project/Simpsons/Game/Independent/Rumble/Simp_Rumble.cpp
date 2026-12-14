// Rumble front end. Platform file fills the effect tables (0..6 HUD rumbles, 7..13 world rumbles). PlayRumble:
// HUD rumble on the controller of the player owning an actor (a Hand of Buddha counts as its Lisa), or world
// rumble at a pos. GetRumblerPosition gives the source pos of a player's rumbles.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Rumble_System.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_Player.h"
#include "Asura_CombinedList.h"   // Asura_Entity_Renderable::FindEntity
#include "Simp_Menus.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_HUDRumble_Template Simp_Rumble_System::s_axHUDRumbleTemplates[14];
Asura_WorldRumble_Template Simp_Rumble_System::s_axWorldRumbleTemplates[14];
// Actors a player can control: Maggie (2004) first, then the four player actors (2000..2003).
unsigned int Simp_Rumble_System::s_auPlayerActorGuids[5] = { 2004, 2000, 2001, 2002, 2003 };

void Simp_Rumble_System::Update()
{
}

void Simp_Rumble_System::CreateSimpRumble(SimpRumbleEffect eEffect, const Asura_HUDRumble_Template &xTemplate)
{
    s_axHUDRumbleTemplates[eEffect] = xTemplate;
}

void Simp_Rumble_System::CreateSimpRumble(SimpRumbleEffect eEffect, const Asura_WorldRumble_Template &xTemplate)
{
    s_axWorldRumbleTemplates[eEffect] = xTemplate;
}

void Asura_Rumble_System::Project_Initialise()
{
    PlatformProject_Initialise();
}

void Asura_Rumble_System::Project_Shutdown()
{
    PlatformProject_Shutdown();
}

void Simp_Rumble_System::Initialise()
{
    PlatformCreateSimpRumbles();
}

// HUD rumble on the controller of the local player who owns the actor (a Hand of Buddha stands in for its Lisa).
// Returns the rumble handle, or -1 if no local player owns the actor.
int Simp_Rumble_System::PlayRumble(SimpRumbleEffect eEffect, unsigned int uActorGuid)
{
    Simp_ServerEntity_HandOfBuddha *pxHandOfBuddha = Simp_ServerEntity_HandOfBuddha::FindEntity(uActorGuid);
    if (pxHandOfBuddha)
        uActorGuid = pxHandOfBuddha->m_uLisaGuid;
    const Simp_ClientEntity_Player *pxActor = Simp_ClientEntity_Player::FindEntity(uActorGuid);
    if (pxActor) {
        Simp_Player *pxPlayer = Simp_Player::FindEntity(pxActor->GetOwnerGuid());
        if (pxPlayer)
            return Asura_Rumble_System::AddHUDRumble(pxPlayer->GetLocalPlayerIndex() + 1, s_axHUDRumbleTemplates[eEffect],
                                                     false);
    }
    return -1;
}

int Simp_Rumble_System::PlayRumble(SimpRumbleEffect eEffect, Asura_Vector_3 xPosition)
{
    return Asura_Rumble_System::AddWorldRumble(xPosition, s_axWorldRumbleTemplates[eEffect], false);
}

// Effects 0..6 are HUD rumbles (played on the actor's player), the rest are world rumbles at the position.
int Simp_Rumble_System::PlayAnyRumble(SimpRumbleEffect eEffect, unsigned int uActorGuid, Asura_Vector_3 xPosition)
{
    if (eEffect <= 6)
        return PlayRumble(eEffect, uActorGuid);
    return PlayRumble(eEffect, xPosition);
}

void Simp_Rumble_System::StopRumble(int iRumbleHandle)
{
    if (iRumbleHandle != -1)
        Asura_Rumble_System::StopRumble(iRumbleHandle);
}

// The two local players' vibrate options (the menus count players from 1).
bool Simp_Rumble_System::IsRumbleActive(unsigned int uPlayer)
{
    if (uPlayer >= 2)
        return false;
    return Simp_Menus::IsVibrateOn(uPlayer + 1);
}

// Where a player's rumbles come from: the player actor it controls (first match in s_auPlayerActorGuids), else
// the entity with the given Guid itself. False if neither is found.
bool Simp_Rumble_System::GetRumblerPosition(unsigned int uPlayerGuid, Asura_Vector_3 &xPosition)
{
    if (uPlayerGuid != ASURA_GUID_UNREGISTERED) {
        unsigned int uRumblerGuid = uPlayerGuid;
        for (int i = 0; i < 5; i++) {
            const Simp_ClientEntity_Player *pxActor = Simp_ClientEntity_Player::FindEntity(s_auPlayerActorGuids[i]);
            if (pxActor && uPlayerGuid == pxActor->GetOwnerGuid()) {
                uRumblerGuid = s_auPlayerActorGuids[i];
                break;
            }
        }
        Simp_ServerEntity_Player *pxServerActor = Simp_ServerEntity_Player::FindEntity(uRumblerGuid);
        if (pxServerActor) {
            xPosition = pxServerActor->GetRumblerPosition();
            return true;
        }
        Asura_Entity_Renderable *pxRenderable = Asura_Entity_Renderable::FindEntity(uRumblerGuid);
        if (pxRenderable) {
            xPosition = *pxRenderable->GetCurrentPosition();
            return true;
        }
    
    }
    return false;
}
