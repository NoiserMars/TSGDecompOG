// Generic HUD, the base of every TSG HUD. Remembers the actor it belongs to. Update and render do nothing.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Generic_HUD.h"
#include "Simp_Platform_HUD_IDs.h"

Simp_Generic_HUD::Simp_Generic_HUD(Simp_ClientEntity_PhysicalObject *pxActor)
    : m_pxActor(pxActor)
{
}

Simp_Generic_HUD::~Simp_Generic_HUD()
{
    m_pxActor = 0;
}

void Simp_Generic_HUD::Update()
{
}

void Simp_Generic_HUD::Render()
{
}
