#ifndef SIMP_CLIENTENTITY_PFX_EFFECT_H
#define SIMP_CLIENTENTITY_PFX_EFFECT_H

#include "Asura_ClientEntity_PFX_Effect.h"

// NOTE: the deleting dtor calls free directly.
extern "C" void free(void *);
#include "Asura_Platform_MemoryManagement.h"   // shared global allocators

#include "Simp_PFX_Effect.h"

// Level-placed particle effect, client side. Creates its effects through the game's own particle effect code.
class Simp_ClientEntity_PFX_Effect : public Asura_ClientEntity_PFX_Effect {
public:
    Simp_ClientEntity_PFX_Effect(const char *&pcChunkBfr) : Asura_ClientEntity_PFX_Effect(pcChunkBfr) {}
    virtual ~Simp_ClientEntity_PFX_Effect() {}
    virtual unsigned int CreateEffect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                      unsigned int uEffectHash, const Asura_PFX_Volume *pxVolume);
};

#endif
