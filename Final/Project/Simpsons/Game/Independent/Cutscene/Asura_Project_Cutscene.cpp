// Project cutscene factories. Every cutscene is a Simp_Cutscene. No extra attachment types.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Cutscene.h"
#include "Asura_Cutscene_Attachment.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Cutscene *Asura_Cutscene::Project_AllocateCutscene(int iType, const Asura_String &xName)
{
    return new Simp_Cutscene(xName);
}

// Default cutscene FOV: 75 degrees, in radians.
float Asura_Cutscene::Project_GetDefaultInitialFOV()
{
    return 1.3089969f;
}

Asura_Cutscene_Attachment *Asura_Cutscene_Attachment::Project_AllocateAttachment(Asura_Cutscene_Actor_Hierarchy *pxActor,
                                                                                 int iType)
{
    return 0;
}
