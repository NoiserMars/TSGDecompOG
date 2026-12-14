// Client switch. TSG has no switches, so the linker strips all this file's code. Only the physics object's Update
// entry for the switch's vtable survives, since other physics objects' vtables share it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_Switch.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_ClientEntity_Switch::HandleMessage(const Asura_Message *pxMsg)
{
    return Asura_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

void Asura_ClientEntity_Switch::ProcessCreateMessage(const Asura_Message_Switch_Create *pxMsg, float fTimeSinceTriggered)
{
}
