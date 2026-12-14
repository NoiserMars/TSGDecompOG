// Project fragment factories. TSG makes no plain fragments, only animated ones.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Entity_Fragment.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Entity_Fragment *Asura_Entity_Fragment::Project_Create(unsigned int uSkinHash, const Asura_Vector_3 &xPos,
                                                             const Asura_Matrix_3x3 &xOrient,
                                                             const Asura_Vector_3 &xVelocity)
{
    return 0;
}

Asura_Entity_AnimatedFragment *Asura_Entity_AnimatedFragment::Project_Create(unsigned int uSkinHash, unsigned int uAnimHash,
                                                                             const Asura_Vector_3 &xPos,
                                                                             const Asura_Matrix_3x3 &xOrient)
{
    return new Asura_Entity_AnimatedFragment(uSkinHash, uAnimHash, xPos, xOrient);
}
