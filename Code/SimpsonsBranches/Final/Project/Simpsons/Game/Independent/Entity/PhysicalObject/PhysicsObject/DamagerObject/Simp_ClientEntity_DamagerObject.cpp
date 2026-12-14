// Client half of a damager object: a TSG client physics object with its own entity classification.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_DamagerObject.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Sets the damager's entity classification.
Simp_ClientEntity_DamagerObject::Simp_ClientEntity_DamagerObject()
{
    Classification = SIMP_ENTITYCLASS_DAMAGEROBJECT;
}

// Passes every message to the TSG physics object.
bool Simp_ClientEntity_DamagerObject::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Updates as an engine physics object.
void Simp_ClientEntity_DamagerObject::Update()
{
    Asura_ClientEntity_PhysicsObject::Update();
}

// Creates a damager object from its creation message.
void Simp_ClientEntity_DamagerObject::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_DamagerObject)
        ->HandleMessage(pxMsg);
}
