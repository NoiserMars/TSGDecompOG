// Wii project hook for tiled texture management.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

#include "Asura_TiledTextureManagement.h"
// DOES_NOTHING: the Wii project needs no tiled texture set-up.
void Asura_TiledTextureManagement::PlatformProject_Initialise()
{
}
