// TSG particle object: particle effect whose particles sit at given offsets from the effect, move/rotate with it,
// and are drawn through a project render hook if set.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_PFX_ParticleObject.h"
#include "Asura_PFX_Classes.h"
#include "Asura_Random.h"

#ifndef NULL
#define NULL 0
#endif

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Project particle render hook. While it's null, Render uses the engine's particle render.
void (*Simp_PFX_ParticleObject::s_pfnRenderParticles)(Asura_PFX_Effect *pxEffect, const Asura_PFX_Particle *pxParticles,
                                                      unsigned int uNumParticles,
                                                      const Asura_PFX_Particle_Template *pxTemplate,
                                                      const Asura_RGBA &xLightColour, void *pPlatformRenderData);

// Builds the effect, finds the particle template of its first source and creates the particles.
Simp_PFX_ParticleObject::Simp_PFX_ParticleObject(const Asura_Vector_3 *pxParticlePositions,
                                                 unsigned int uNumberOfParticles, unsigned int uParticleTemplateID,
                                                 const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                                 unsigned short usPFXFlags)
    : Simp_PFX_Effect(xPosition, xDirection, uParticleTemplateID, NULL, usPFXFlags),
      m_pxParticles(NULL), m_uNumberOfParticles(uNumberOfParticles), m_pxParticlePositions(pxParticlePositions),
      m_pxParticleTemplate(NULL)
{
    m_xPosition.Zero();
    m_xOffset.Zero();

    Asura_Bounding_Box xBB;
    xBB.Zero();
    SetBoundingBox(xBB);

    if (m_pxTemplate && m_pxTemplate->m_uNumSources && m_pxTemplate->m_pxSources)
    {
        Asura_PFX_Source_Template *pSource = Asura_PFX_System::GetSourceTempByHash(m_pxTemplate->m_pxSources[0].m_uTemplate);

        if (pSource)
        {
            m_pxParticleTemplate = Asura_PFX_System::GetParticleTempByHash(pSource->m_uParticleTemplateHash);
        }
    }

    InitialiseParticles();
}

Simp_PFX_ParticleObject::~Simp_PFX_ParticleObject()
{
    if (m_pxParticles)
    {
        delete[] m_pxParticles;
    }
}

// Creates a particle object at the origin with an identity direction, if the particle system has room. Returns its
// effect ID, or -1.
int Simp_PFX_ParticleObject::Create(const Asura_Vector_3 *pxParticlePositions, unsigned int uNumberOfParticles,
                                    unsigned int uParticleTemplateID, unsigned short usPFXFlags)
{
    if (Asura_PFX_System::CanCreateEffect())
    {
        Asura_Vector_3 xDummy(0.0f, 0.0f, 0.0f);
        Asura_Matrix_3x3 xDummy2;
        xDummy2.Identity();

        Simp_PFX_ParticleObject *pxEffect = new Simp_PFX_ParticleObject(pxParticlePositions, uNumberOfParticles,
                                                                        uParticleTemplateID, xDummy, xDummy2, usPFXFlags);
        if (pxEffect)
        {
            return pxEffect->m_uEffectID;
        }
    }

    return -1;
}

// Allocates the particles and starts each one at age 0.5 with a unit random seed.
// NOTE: every statement indexes the particle array again, as the build needs.
inline void Simp_PFX_ParticleObject::InitialiseParticles()
{
    if (!m_pxParticles && m_uNumberOfParticles)
    {
        m_pxParticles = new Asura_PFX_Particle[m_uNumberOfParticles];
    }

    for (unsigned int u = 0; u < m_uNumberOfParticles; u++)
    {
        m_pxParticles[u].m_xPosition = m_pxParticlePositions[u];
        m_pxParticles[u].m_xVelocity.Zero();
        m_pxParticles[u].m_fAge = 0.5f;
        m_pxParticles[u].m_fSeed = Asura_Random::GetFloat();
    }
}

// Each particle's relative position is rotated by the direction and moved to the new position. The bounding box of
// all particles becomes the effect's. The trailing bool is unused.
void Simp_PFX_ParticleObject::SetPosition(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection, bool)
{
    if (m_pxParticles && m_bActive)
    {
        Asura_Bounding_Box xBB;
        xBB.Reset();

        for (unsigned int u = 0; u < m_uNumberOfParticles; u++)
        {
            m_pxParticles[u].m_xPosition = xPosition + m_pxParticlePositions[u] * xDirection;
            xBB.Set(m_pxParticles[u].m_xPosition);
        }

        SetBoundingBox(xBB);
    }

    m_xPosition = xPosition;
}

// Draws the particles of a running, active effect, each branch with its own white light colour.
void Simp_PFX_ParticleObject::Render()
{
    if (m_pxParticles && m_pxParticleTemplate && m_bActive && m_eState == ASURA_PFX_EFFECT_RUNNING)
    {
        if (!s_pfnRenderParticles)
        {
            RenderParticles(m_pxParticles, m_uNumberOfParticles, m_pxParticleTemplate,
                            Asura_RGBA(1.0f, 1.0f, 1.0f, 1.0f), NULL);
        }
        else
        {
            s_pfnRenderParticles(this, m_pxParticles, m_uNumberOfParticles, m_pxParticleTemplate,
                                 Asura_RGBA(1.0f, 1.0f, 1.0f, 1.0f), NULL);
        }
    }
}
