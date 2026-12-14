// Render settings chunk: name of the level's reflectance map (version 0 only).
#include "Asura_Chunk_RenderSettings.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Asura_Platform_MemoryManagement.h"

#include "Asura_Render.h"

bool Asura_Chunk_RenderSettings::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    if (Version > 0) return false;
    Asura_String name;
    xStream.ReadString(&name);
    Asura_Render::SetReflectanceMapName(name.Buffer);
    return true;
}
