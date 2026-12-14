// Third-person client entity. Nothing in the game uses one, so the linker strips all this file's code. Only the
// physical object's empty HealthChanged and the client entity's SetAsDestroyed entry survive, plus the base classes'
// type info, since the other client entities share them.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_3rdPerson.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The physical object ignores health changes.
inline void Asura_ClientEntity_PhysicalObject::HealthChanged(float fOldHealth) {}

unsigned int Asura_ClientEntity_3rdPerson::GetNumPostures() const
{
    return 1;
}
