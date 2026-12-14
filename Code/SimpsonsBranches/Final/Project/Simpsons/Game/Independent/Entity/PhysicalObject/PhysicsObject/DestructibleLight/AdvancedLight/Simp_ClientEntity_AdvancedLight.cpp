// Client half of the advanced (strobing / fading) light: the TSG destructible light with the engine's advanced light
// as a virtual base. Each part handles messages and updates in turn.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // operator new / delete (Create, the deleting destructors)
#include "Simp_ClientEntity_AdvancedLight.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_ClientEntity_AdvancedLight::Simp_ClientEntity_AdvancedLight()
{
}

// Creates a light from its creation message.
void Simp_ClientEntity_AdvancedLight::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_AdvancedLight *pxLight = new Simp_ClientEntity_AdvancedLight;
    if (pxLight)
    {
        pxLight->HandleMessage(pxMsg);
    }
}

// Engine light handles its messages first, then the TSG destructible light.
bool Simp_ClientEntity_AdvancedLight::HandleMessage(const Asura_Message *pxMsg)
{
    return Asura_ClientEntity_AdvancedLight::HandleMessage(pxMsg) || Simp_ClientEntity_DestructibleLight::HandleMessage(pxMsg);
}

// Updates the engine light, then the TSG destructible light.
void Simp_ClientEntity_AdvancedLight::Update()
{
    Asura_ClientEntity_AdvancedLight::Update();
    Simp_ClientEntity_DestructibleLight::Update();
}
