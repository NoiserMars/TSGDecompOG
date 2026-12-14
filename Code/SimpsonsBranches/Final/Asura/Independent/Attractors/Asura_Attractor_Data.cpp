// Attractor chunk data: radius, type, ID, links, flags.
#include "Asura_Chunk_Attractors.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Asura_Platform_MemoryManagement.h"
inline Asura_Attractor_Data::~Asura_Attractor_Data() {}

// A new attractor has radius 1, no type, ID or links, and its first flag set.
Asura_Attractor_Data::Asura_Attractor_Data()
{
    m_fRadius = 1.0f;
    m_xType = 0;
    m_uID = 0;
    m_uNumLinks = 0;
    m_puLinks = 0;
    m_uFlags = 1;
}
