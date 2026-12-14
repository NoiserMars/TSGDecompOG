// Ragdoll description chunk. Reads a named description (version 0 only) into a new description in the ragdoll
// system.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_RagdollDescription.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_StringView.h"
#include "Asura_Physics_Ragdoll_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_RagdollDescription::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    if (Version > 0)
        return false;
    Asura_String xName;
    xStream.ReadString(&xName);
    Asura_Physics_Ragdoll_System::CreateNewRagdollDescription(xName)->ReadFromChunkStream(xStream);
    return true;
}
