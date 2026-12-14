// Blueprints chunk; hands the level's blueprints to the blueprint system (version 0 only).
#include "Asura_Chunk_Blueprints.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Asura_Platform_MemoryManagement.h"

#include "Asura_Blueprint_System.h"

bool Asura_Chunk_Blueprints::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    if (Version == 0) {
        Asura_Blueprint_System::ReadFromChunkStream(xStream);
        return true;
    }
    return false;
}
