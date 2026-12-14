// Client half of the parachute crate. The crate only appears in the Bart Wings Wii moment.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_Parachute.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

Simp_ClientActor_Parachute::~Simp_ClientActor_Parachute()
{
}

void Simp_ClientActor_Parachute::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientActor_Parachute)
        ->InitialiseFromUpdateMsg(pxMsg);
}
