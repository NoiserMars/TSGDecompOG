// Moves a source's particles for one time slice: integrate -> collision plane (push out, bounce, floor friction) ->
// gravity (towards a point or along a direction) -> Perlin turbulence -> air resistance. Gravity, turbulence and the
// size-scaled air resistance read the source / particle template graphs at each particle's age.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Maths.h"
#include "Asura_PFX_Templates.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Classes.h"
#include "Asura_PerlinNoise_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_PFX_Effect::UpdateParticles(Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                                       const Asura_PFX_Source_Template *pxSourceTemplate, bool bUseCollisionPlane,
                                       const Asura_Vector_3 &xCollisionPosition, const Asura_Vector_3 &xCollisionDirection,
                                       bool bUsePointGravity, const Asura_Vector_3 &xGravityPosition, float fSizeScale,
                                       float fTimeSlice, float fTurbulencePhase,
                                       const Asura_PFX_Particle_Template *pxPcleTemp)
{
    if (uNumParticles == 0) return;

    if (pxPcleTemp && pxPcleTemp->m_bLooped) return;

    if (pxSourceTemplate->m_bUseTimeScale) {
        fTimeSlice *= pxSourceTemplate->m_fTimeScale;
    }

    // Move.
    for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
        pxParticles[uParticle].m_xPosition += pxParticles[uParticle].m_xVelocity * fTimeSlice;
    }

    // Collide with the plane: push back out, bounce, then apply friction along the floor.
    if (bUseCollisionPlane) {
        for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
            float fPenetration = (pxParticles[uParticle].m_xPosition - xCollisionPosition) * xCollisionDirection;
            if (fPenetration < 0.0f) {
                pxParticles[uParticle].m_xPosition -= xCollisionDirection * (2.0f * fPenetration);
                float fDotProd = pxParticles[uParticle].m_xVelocity * xCollisionDirection;
                if (fDotProd < 0.0f) {
                    float fElasticity = 1.0f + pxSourceTemplate->m_fParticleBounce;
                    pxParticles[uParticle].m_xVelocity -= xCollisionDirection * (fElasticity * fDotProd);
                }
                Asura_Vector_3 xDirectionOnFloor = pxParticles[uParticle].m_xVelocity - xCollisionDirection * fDotProd;
                pxParticles[uParticle].m_xVelocity -=
                    xDirectionOnFloor * pxSourceTemplate->m_fParticleFriction * fTimeSlice;
            }
        }
    }

    // Gravity: towards a point, or along the template's direction.
    if (bUsePointGravity) {
        for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
            Asura_Vector_3 xDirection = xGravityPosition - pxParticles[uParticle].m_xPosition;
            float fMag = fTimeSlice / xDirection.Magnitude();
            pxParticles[uParticle].m_xVelocity += xDirection * (fMag *
                pxSourceTemplate->m_xGravityStrength.GetValueAtTime(pxParticles[uParticle].m_fAge));
        }
    } else if (pxSourceTemplate->m_bDirectionalGravity) {
        for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
            pxParticles[uParticle].m_xVelocity += pxSourceTemplate->m_xGravityVector * fTimeSlice *
                pxSourceTemplate->m_xGravityStrength.GetValueAtTime(pxParticles[uParticle].m_fAge);
        }
    }

    // Turbulence: one Perlin sample per velocity component.
    if (pxSourceTemplate->m_bUseTurbulence) {
        for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
            float fAmplitude =
                fTimeSlice * pxSourceTemplate->m_xTurbulenceStrength.GetValueAtTime(pxParticles[uParticle].m_fAge);
            Asura_Vector_3 xNoiseInput = pxParticles[uParticle].m_xPosition * pxSourceTemplate->m_fTurbulenceFrequency;
            pxParticles[uParticle].m_xVelocity.x += fAmplitude *
                Asura_PerlinNoise_System::GetNoise(Asura_Vector_3(xNoiseInput.y, xNoiseInput.z, fTurbulencePhase), 0);
            pxParticles[uParticle].m_xVelocity.y += fAmplitude *
                Asura_PerlinNoise_System::GetNoise(Asura_Vector_3(xNoiseInput.z, xNoiseInput.x, fTurbulencePhase), 0);
            pxParticles[uParticle].m_xVelocity.z += fAmplitude *
                Asura_PerlinNoise_System::GetNoise(Asura_Vector_3(xNoiseInput.x, xNoiseInput.y, fTurbulencePhase), 0);
        }
    }

    // Air resistance: scaled by the particle's size graph, or fixed.
    if (pxSourceTemplate->m_bARPTS) {
        if (pxPcleTemp) {
            for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
                float fSize = pxPcleTemp->m_xSize.GetValueAtTime(pxParticles[uParticle].m_fAge);
                if (pxPcleTemp->m_bUseSizeScale) {
                    fSize *= fSizeScale;
                }
                pxParticles[uParticle].m_xVelocity *=
                    Asura_Maths::Max(0.0f, 1.0f - fSize * (pxSourceTemplate->m_fAirResistance * fTimeSlice));
            }
        }
    } else if (pxSourceTemplate->m_bFixedAirResistance) {
        for (unsigned int uParticle = 0; uParticle < uNumParticles; uParticle++) {
            pxParticles[uParticle].m_xVelocity *=
                Asura_Maths::Max(0.0f, 1.0f - pxSourceTemplate->m_fAirResistance * fTimeSlice);
        }
    }
}
