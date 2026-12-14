#ifndef SIMP_PFX_EFFECT_H
#define SIMP_PFX_EFFECT_H

#include "Asura_PFX_Effect.h"

// Where a particle effect's outline ID comes from: the effect, its source, or each particle.
enum SIMP_PFX_OUTLINE_STYLE {
    SIMP_PFX_OUTLINE_EFFECT_ID,
    SIMP_PFX_OUTLINE_SOURCE_ID,
    SIMP_PFX_OUTLINE_PARTICLE_ID
};

// Game particle effect. The engine's particle effect plus an outline style and outline ID.
class Simp_PFX_Effect : public Asura_PFX_Entity_Effect {
public:
    Simp_PFX_Effect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection, unsigned int uTemplate,
                    const Asura_PFX_Volume *pxVolumeOverride, unsigned short usPFXFlags);
    virtual ~Simp_PFX_Effect();
    static unsigned int Create(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                               unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                               unsigned short usPFXFlags);
    unsigned int GetOutlineID(unsigned int uParticleTemplate) const;

    SIMP_PFX_OUTLINE_STYLE m_eOutlineStyle;     // 0x144
    unsigned int m_uOutlineID;                  // 0x148
    bool m_bActive;                             // 0x14C
};

// Layout checks
#define SIMP_PFX_EFFECT_OFFSET(member, offset) \
    typedef char SimpPFXEffect_##member##_offset[(unsigned)&((Simp_PFX_Effect *)0)->member == offset ? 1 : -1]
SIMP_PFX_EFFECT_OFFSET(m_eOutlineStyle, 324);
SIMP_PFX_EFFECT_OFFSET(m_uOutlineID, 328);
SIMP_PFX_EFFECT_OFFSET(m_bActive, 332);
#undef SIMP_PFX_EFFECT_OFFSET
typedef char SimpPFXEffectSize[sizeof(Simp_PFX_Effect) == 0x150 ? 1 : -1];

#endif
