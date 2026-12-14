// Dynamics blocks. The game's dynamics system never creates one, so the linker removes all of this file's code. Only
// the blocks' dtors survive, since the dynamics system's pools destroy their blocks directly.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Dynamic_Object.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Dynamic_Object::Initialise()
{
}

void Asura_Dynamic_DynamicObject::Initialise()
{
    Asura_Dynamic_Object::Initialise();
}

void Asura_Dynamic_DynamicObject::ResetMovement()
{
}

void Asura_Dynamic_PusherObject::ResetMovement()
{
}

void Asura_Dynamic_PusherObject::Initialise()
{
    Asura_Dynamic_Object::Initialise();
}

void Asura_Dynamic_StaticObject::Initialise()
{
    Asura_Dynamic_Object::Initialise();
}

void Asura_Dynamic_ExternalControlObject::Initialise()
{
    Asura_Dynamic_Object::Initialise();
}
