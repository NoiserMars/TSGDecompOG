#ifndef ASURA_PFX_SOURCE_H
#define ASURA_PFX_SOURCE_H

// Effect particle source. Releases particles from its volume, moves, ages and renders them; lit by the global
// illumination at its position when its particle template asks for lighting.
#include "Asura_PFX_Classes.h"
#include "Asura_PFX_Templates.h"
#include "Asura_RGBA.h"
#include "Asura_Shape_Instance.h"   // Asura_Lighting_Solution
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Asura_Bounding_Box.h"

class Asura_PFX_Effect;

// Lighting for a source's particles: scale it was last worked out for, lighting colour, lighting solution at the
// source.
class Asura_PFX_Lighting {
public:
    // Not worked out yet (no scale), white, static lighting only.
    Asura_PFX_Lighting() : m_fCachedScale(-1.0f), m_xLightingValues(1.0f, 1.0f, 1.0f, 1.0f), m_xLightingSolution(true, false) {}
    // If the solution is out of date or the template's lighting scale changed: moves the lighting solution to the
    // position and recomputes the colour.
    void UpdateLighting(const Asura_PFX_Particle_Template *pxParticleTemplate, const Asura_Vector_3 &xPos);
    const Asura_RGBA GetLighting() const { return m_xLightingValues; }

private:
    float m_fCachedScale;                       // 0x00
    Asura_RGBA m_xLightingValues;               // 0x04
    Asura_Lighting_Solution m_xLightingSolution; // 0x14
};
typedef char AsuraPFXLightingSize[sizeof(Asura_PFX_Lighting) == 0x2c ? 1 : -1];

// Effect source. Position, direction, velocity, volume; particles; templates; release counter; age; range timer;
// lighting; whether a camera is in range.
class Asura_PFX_Source {
public:
    Asura_PFX_Source(Asura_PFX_Effect *pxEffect, const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                     unsigned int uTemplateHash, const Asura_PFX_Volume &xVolume);
    ~Asura_PFX_Source();
    void Update(bool bVisible);
    void Render(bool bDontQueue);
    void Stop(bool bInstantly);
    void ExpandBoundingBox(Asura_Bounding_Box &xOutputBB) const;
    // True if the source's particles draw as heat haze.
    bool IsHeatHazeSource() const
    {
        return m_pxParticleTemplate && m_pxParticleTemplate->m_eTranslucency == ASURA_TRANSLUCENCY_SPECIAL_HEATHAZE;
    }
    void Generate(float fStart, float fDuration);
    // Random one of the source's particles, or none.
    const Asura_PFX_Particle *GetRandomParticle() const
    {
        return m_uNumParticles ? &m_pxParticles[Asura_Random::GetSharedGenerator()->GetIntU(0, m_uNumParticles - 1)] : 0;
    }

    Asura_PFX_Effect *m_pxEffect;                       // 0x00
    Asura_Vector_3 m_xPosition;                         // 0x04
    Asura_Matrix_3x3 m_xDirection;                      // 0x10
    Asura_Vector_3 m_xVelocity;                         // 0x34
    Asura_PFX_Volume m_xVolume;                         // 0x40
    Asura_PFX_Particle *m_pxParticles;                  // 0x60
    unsigned int m_uNumParticles;                       // 0x64
    Asura_PFX_Source_Template *m_pxTemplate;            // 0x68
    Asura_PFX_Particle_Template *m_pxParticleTemplate;  // 0x6C
    float m_fParticleReleaseCounter;                    // 0x70
    float m_fAge;                                       // 0x74
    float m_fRangeTimer;                                // 0x78
    Asura_PFX_Lighting *m_pxLighting;                   // 0x7C
    union {
        unsigned int m_uFlags;                          // 0x80
        struct {
            unsigned int m_bInRange:1;
        };
    };

    void CreateParticle(float fReleaseTimer);

private:
    // Removes a particle by moving the last one into its slot.
    void RemoveParticle(unsigned int uParticle)
    {
        m_uNumParticles--;
        m_pxParticles[uParticle] = m_pxParticles[m_uNumParticles];
    }
    // Removes every particle.
    void RemoveAllParticles()
    {
        while (m_uNumParticles)
            RemoveParticle(0);
    }
    // Largest sample of a graph (at least the value passed in).
    void GetGraphMax(const Asura_Graph<float> &xGraph, float &fMax) const
    {
        unsigned int uSample = xGraph.m_uNumberOfDiscreteSamples;
        while (uSample--)
            fMax = Asura_Maths::Max(xGraph.m_pxDiscreteSamples[uSample], fMax);
    }
    // Largest x and y of a vector graph's samples.
    void GetGraphMax(const Asura_Graph<Asura_Vector_3> &xGraph, float &fMaxX, float &fMaxY) const
    {
        unsigned int uSample = xGraph.m_uNumberOfDiscreteSamples;
        while (uSample--) {
            fMaxX = Asura_Maths::Max(Asura_Vector_3(xGraph.m_pxDiscreteSamples[uSample]).x, fMaxX);
            fMaxY = Asura_Maths::Max(Asura_Vector_3(xGraph.m_pxDiscreteSamples[uSample]).y, fMaxY);
        }
    }
    // Smallest and largest samples of a graph.
    void GetGraphMinAndMax(const Asura_Graph<float> &xGraph, float &fMin, float &fMax) const
    {
        unsigned int uSample = xGraph.m_uNumberOfDiscreteSamples;
        while (uSample--) {
            fMin = Asura_Maths::Min(xGraph.m_pxDiscreteSamples[uSample], fMin);
            fMax = Asura_Maths::Max(xGraph.m_pxDiscreteSamples[uSample], fMax);
        }
    }
    // On each axis, moves the side of the box the travel points towards.
    void ApplyGravity(Asura_Bounding_Box &xBB, const Asura_Vector_3 &xTravel) const
    {
        if (xTravel.x > 0.0f)
            xBB.MaxX += xTravel.x;
        else
            xBB.MinX += xTravel.x;
        if (xTravel.y > 0.0f)
            xBB.MaxY += xTravel.y;
        else
            xBB.MinY += xTravel.y;
        if (xTravel.z > 0.0f)
            xBB.MaxZ += xTravel.z;
        else
            xBB.MinZ += xTravel.z;
    }
};
typedef char AsuraPFXSourceSize[sizeof(Asura_PFX_Source) == 0x84 ? 1 : -1];

#endif
