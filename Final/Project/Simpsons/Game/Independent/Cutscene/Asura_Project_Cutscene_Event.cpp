// Project cutscene event factory. TSG doesn't add any event types of its own.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_Event.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Cutscene_Event *Asura_Cutscene_Event::Project_AllocateEvent(int iEventType, Asura_Cutscene *pxCutscene)
{
    return 0;
}
