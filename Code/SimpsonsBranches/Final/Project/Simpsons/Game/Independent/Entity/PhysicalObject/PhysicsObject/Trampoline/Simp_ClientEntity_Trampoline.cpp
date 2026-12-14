// Client half of a trampoline. A TSG client physics object with its own entity classification.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_Trampoline.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Sets the trampoline's entity classification.
Simp_ClientEntity_Trampoline::Simp_ClientEntity_Trampoline()
{
    Classification = SIMP_ENTITYCLASS_TRAMPOLINE;
}

// Passes every message to the TSG physics object.
bool Simp_ClientEntity_Trampoline::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Creates a trampoline from its creation message.
void Simp_ClientEntity_Trampoline::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Trampoline)
        ->HandleMessage(pxMsg);
}
