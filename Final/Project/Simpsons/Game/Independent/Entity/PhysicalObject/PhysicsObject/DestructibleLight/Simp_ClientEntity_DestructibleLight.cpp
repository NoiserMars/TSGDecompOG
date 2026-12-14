// Client half of a TSG destructible light: the engine's destructible light over a TSG physics object.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator delete the destructor copy calls
#include "Simp_ClientEntity_DestructibleLight.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_ClientEntity_DestructibleLight::Simp_ClientEntity_DestructibleLight()
{
}

// The light handles its own messages first, then the TSG physics object.
bool Simp_ClientEntity_DestructibleLight::HandleMessage(const Asura_Message *pxMsg)
{
    return Asura_ClientEntity_DestructibleLight::HandleMessage(pxMsg) || Simp_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Updates the engine light, then the engine physics object.
void Simp_ClientEntity_DestructibleLight::Update()
{
    Asura_ClientEntity_DestructibleLight::Update();
    Asura_ClientEntity_PhysicsObject::Update();
}
