// Client glass entity. Create passes the creation message to the project's glass; the project creates none, so no
// other glass code is kept in the game.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ClientEntity_Glass.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_ClientEntity_Glass::s_uFakeShapeHashID = Asura_GetHashID("Asura_Glass");

void Asura_ClientEntity_Glass::Create(const Asura_Message *pxMessage)
{
    Asura_ClientEntity_Glass *pxGlass = Project_Create(pxMessage);
    if (pxGlass)
        pxGlass->HandleMessage(pxMessage);
}
