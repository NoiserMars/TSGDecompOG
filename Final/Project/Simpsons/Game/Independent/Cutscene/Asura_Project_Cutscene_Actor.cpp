// Project cutscene actor factory. A hierarchy actor (unless the flag is set) becomes a
// Simp_ClientCutscene_Actor_Hierarchy. No other actor types.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Cutscene.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Cutscene_Actor *Asura_Cutscene_Actor::Project_AllocateActor(int iType, bool bFlag, Asura_Cutscene *pxCutscene)
{
    if (iType == ACAT_Hierarchy && !bFlag)
        return new Simp_ClientCutscene_Actor_Hierarchy(pxCutscene, ACAT_Hierarchy);
    return 0;
}
