// The project's physics settings.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Physics.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Poly flags ignored by default.
unsigned short Simp_Physics::GetDefaultFlagsOfPolysToIgnore()
{
    return 0x6104;
}
