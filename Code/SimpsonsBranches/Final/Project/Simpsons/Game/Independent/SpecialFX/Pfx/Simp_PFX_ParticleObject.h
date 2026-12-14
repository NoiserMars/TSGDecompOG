#ifndef SIMP_PFX_PARTICLEOBJECT_H
#define SIMP_PFX_PARTICLEOBJECT_H

#include "Simp_PFX_Effect.h"

class Asura_PFX_Particle;
class Asura_PFX_Particle_Template;

// Particle effect whose particles sit at a fixed set of positions (e.g. the necklace and hair effects). Moved
// with the effect and drawn through s_pfnRenderParticles.
class Simp_PFX_ParticleObject : public Simp_PFX_Effect {
public:
    Simp_PFX_ParticleObject(const Asura_Vector_3 *pxParticlePositions, unsigned int uNumberOfParticles,
                            unsigned int uParticleTemplateID, const Asura_Vector_3 &xPosition,
                            const Asura_Matrix_3x3 &xDirection, unsigned short usPFXFlags);
    virtual ~Simp_PFX_ParticleObject();
    static int Create(const Asura_Vector_3 *pxParticlePositions, unsigned int uNumberOfParticles,
                      unsigned int uParticleTemplateID, unsigned short usPFXFlags);
    virtual void SetPosition(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection, bool);
    virtual void Render();
    virtual void Update() {}

    // Platform particle renderer.
    static void (*s_pfnRenderParticles)(Asura_PFX_Effect *pxEffect, const Asura_PFX_Particle *pxParticles,
                                        unsigned int uNumParticles, const Asura_PFX_Particle_Template *pxTemplate,
                                        const Asura_RGBA &xLightColour, void *pPlatformRenderData);

    Asura_PFX_Particle *m_pxParticles;                      // 0x150
    unsigned int m_uNumberOfParticles;                      // 0x154
    Asura_Vector_3 m_xPosition;                             // 0x158
    Asura_Vector_3 m_xOffset;                               // 0x164
    const Asura_Vector_3 *m_pxParticlePositions;            // 0x170
    Asura_PFX_Particle_Template *m_pxParticleTemplate;      // 0x174

private:
    void InitialiseParticles();
};

// Layout checks
#define SIMP_PFX_PARTICLEOBJECT_OFFSET(member, offset) \
    typedef char SimpPFXParticleObject_##member##_offset[(unsigned)&((Simp_PFX_ParticleObject *)0)->member == offset ? 1 : -1]
SIMP_PFX_PARTICLEOBJECT_OFFSET(m_pxParticles, 336);
SIMP_PFX_PARTICLEOBJECT_OFFSET(m_uNumberOfParticles, 340);
SIMP_PFX_PARTICLEOBJECT_OFFSET(m_xPosition, 344);
SIMP_PFX_PARTICLEOBJECT_OFFSET(m_xOffset, 356);
SIMP_PFX_PARTICLEOBJECT_OFFSET(m_pxParticlePositions, 368);
SIMP_PFX_PARTICLEOBJECT_OFFSET(m_pxParticleTemplate, 372);
#undef SIMP_PFX_PARTICLEOBJECT_OFFSET
typedef char SimpPFXParticleObjectSize[sizeof(Simp_PFX_ParticleObject) == 0x178 ? 1 : -1];

#endif
