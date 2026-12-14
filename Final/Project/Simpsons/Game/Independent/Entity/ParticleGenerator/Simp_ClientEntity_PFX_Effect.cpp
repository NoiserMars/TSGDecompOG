// TSG client particle-effect entity. Effects get created through Simp_PFX_Effect.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientEntity_PFX_Effect.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Creates the effect through Simp_PFX_Effect with flags 0xf.
unsigned int Simp_ClientEntity_PFX_Effect::CreateEffect(const Asura_Vector_3 &xPosition,
                                                        const Asura_Matrix_3x3 &xOrientation,
                                                        unsigned int uEffectHash,
                                                        const Asura_PFX_Volume *pxVolume)
{
    return Simp_PFX_Effect::Create(xPosition, xOrientation, uEffectHash, pxVolume, 0xf);
}
