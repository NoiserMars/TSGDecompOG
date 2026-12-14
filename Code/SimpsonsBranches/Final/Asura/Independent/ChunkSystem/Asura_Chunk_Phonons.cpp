// The phonons chunk. The game does nothing with it.
#include "Asura_Chunk_Phonons.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// NOTE: the chunk is always rejected; this is the whole function in the game.
bool Asura_Chunk_Phonons::Process(int) const
{
    return false;
}
