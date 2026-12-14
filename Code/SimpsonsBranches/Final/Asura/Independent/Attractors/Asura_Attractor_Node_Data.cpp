// An attractor node's chunk data: its position.
#include "Asura_Chunk_Attractors.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Asura_Platform_MemoryManagement.h"

// A new node sits at the origin.
Asura_Attractor_Node_Data::Asura_Attractor_Node_Data()
{
    Asura_Vector_3 position;
    position.x = 0.0f;
    position.y = 0.0f;
    position.z = 0.0f;
    m_xPosition = position;
}

Asura_Attractor_Node_Data::~Asura_Attractor_Node_Data() {}
