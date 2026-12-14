// TSG particle effect. An engine entity effect that can be drawn with outlines (whole effect, per source or per
// particle), depending on its template's project flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_PFX_Effect.h"
#include "Simp_SpecialFX.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Outline and darken colours from Simp_SpecialFX.h. Every file that includes it gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

// Effects whose template sets project flag 0, 1 or 2 are drawn with outlines and get their own line ID. Flag 2
// outlines each source (if there's more than one), flag 1 each particle. 0x2000 is a PFX flag.
Simp_PFX_Effect::Simp_PFX_Effect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                 unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                                 unsigned short usPFXFlags)
    : Asura_PFX_Entity_Effect(xPosition, xDirection, uTemplate, pxVolumeOverride, usPFXFlags),
      m_eOutlineStyle(SIMP_PFX_OUTLINE_EFFECT_ID), m_bActive(true)
{
    if (m_pxTemplate)
    {
        bool bOutlineSources = m_pxTemplate->m_bProjectFlag2;
        bool bOutlineParticles = m_pxTemplate->m_bProjectFlag1;

        if (m_pxTemplate->m_bProjectFlag0 || bOutlineSources || bOutlineParticles)
        {
            m_usPFXFlags |= 0x2000;

            m_uOutlineID = Simp_SpecialFX::GetUniqueLineIDForPFX();

            if (bOutlineParticles)
            {
                m_eOutlineStyle = SIMP_PFX_OUTLINE_PARTICLE_ID;
            }
            else if (bOutlineSources && m_pxTemplate->m_uNumSources > 1)
            {
                m_eOutlineStyle = SIMP_PFX_OUTLINE_SOURCE_ID;
            }
            else
            {
                m_eOutlineStyle = SIMP_PFX_OUTLINE_EFFECT_ID;
            }
        }
    }
}

Simp_PFX_Effect::~Simp_PFX_Effect()
{
}

// Creates an effect if the particle system has room for one. Returns its ID, or 0.
unsigned int Simp_PFX_Effect::Create(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                     unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                                     unsigned short usPFXFlags)
{
    if (Asura_PFX_System::CanCreateEffect())
    {
        Simp_PFX_Effect *pxEffect = new Simp_PFX_Effect(xPosition, xDirection, uTemplate, pxVolumeOverride, usPFXFlags);
        if (pxEffect && pxEffect->m_eState != ASURA_PFX_EFFECT_DESTROYED)
        {
            return pxEffect->m_uEffectID;
        }
    }
    return 0;
}

// Source outlines keep the effect's line ID byte and replace the low byte with an odd hash of the particle
// template's four bytes.
// NOTE: the four bytes are taken into locals and the member is read again, as the build needs.
unsigned int Simp_PFX_Effect::GetOutlineID(unsigned int uParticleTemplate) const
{
    unsigned int uLineID = m_uOutlineID;
    if (m_eOutlineStyle == SIMP_PFX_OUTLINE_SOURCE_ID)
    {
        unsigned char ucByte0 = uParticleTemplate & 0xff, ucByte1 = (uParticleTemplate >> 8) & 0xff,
                      ucByte2 = (uParticleTemplate >> 16) & 0xff, ucByte3 = (uParticleTemplate >> 24) & 0xff;
        uLineID = (m_uOutlineID & 0xff00) | (ucByte0 ^ ucByte1 ^ ucByte2 ^ ucByte3 | 1);
    }
    return uLineID;
}
