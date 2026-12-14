// Project glass entity factory. TSG doesn't create any glass entities.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ClientEntity_Glass.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ClientEntity_Glass *Asura_ClientEntity_Glass::Project_Create(const Asura_Message *pxMessage)
{
    return 0;
}
