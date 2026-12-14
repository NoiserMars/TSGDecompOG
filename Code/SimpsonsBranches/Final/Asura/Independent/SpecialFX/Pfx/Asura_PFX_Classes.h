#ifndef ASURA_PFX_CLASSES_H
#define ASURA_PFX_CLASSES_H

// Particle-system data: particle, particle source template, an effect's source properties.
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Graph.h"
#include "Asura_PFX_Volume.h"

// Particle: position, velocity, age, random seed.
class Asura_PFX_Particle {
public:
    Asura_PFX_Particle() {}

    Asura_Vector_3 m_xPosition;
    Asura_Vector_3 m_xVelocity;
    float m_fAge;
    float m_fSeed;
};
typedef char AsuraPFXParticleSize[sizeof(Asura_PFX_Particle) == 0x20 ? 1 : -1];

// Particle source template, read from a file. Graphs of speed, angle, release rate, gravity and turbulence over the
// source's life; the particle template it emits; physical settings and flags.
class Asura_PFX_Source_Template {
public:
    Asura_PFX_Source_Template(int iFileHandle, int iVersion);

    Asura_Graph<float> m_xSpeed;
    Asura_Graph<Asura_Vector_3> m_xAngle;
    Asura_Graph<float> m_xSpeedSpread;
    Asura_Graph<Asura_Vector_3> m_xAngleSpread;
    Asura_Graph<float> m_xReleaseRate;
    Asura_Graph<float> m_xReleaseRand;
    Asura_Graph<float> m_xGravityStrength;
    Asura_Graph<float> m_xTurbulenceStrength;
    Asura_Vector_3 m_xGravityVector;
    unsigned int m_uParticleTemplateHash;           // 0xAC the particle template it emits
    float m_fDuration;
    float m_fAirResistance;
    float m_fParticleBounce;
    float m_fSourceBounce;
    float m_fParticleFriction;
    float m_fTimeScale;
    float m_fVelocityInheritance;
    float m_fTurbulenceFrequency;
    float m_fRangeMin;
    float m_fRangeMax;
    float m_fRangeDelayTime;
    unsigned int m_uMaxParticles;
    int m_iSpawnSourceIndex;
    union {
        struct {
            unsigned int m_bUseWind : 1;
            unsigned int m_bUseParticleDynamics : 1;
            unsigned int m_bUseSourceDynamics : 1;
            unsigned int m_bUseTimeScale : 1;
            unsigned int m_bMovePclesWithSource : 1;
            unsigned int m_bBurst : 1;
            unsigned int m_bLooping : 1;
            unsigned int m_bUseTurbulence : 1;
            unsigned int m_bARPTS : 1;
            unsigned int m_bFixedAirResistance : 1;
            unsigned int m_bDirectionalGravity : 1;
            unsigned int m_bPointGravity : 1;
            unsigned int m_bInheritVelocity : 1;
            unsigned int m_bUseRange : 1;
            unsigned int m_bPregenerate : 1;
            unsigned int m_bUseSpeedScale : 1;
            unsigned int m_bStopInstantly : 1;
        };
        unsigned int m_uFlags;
    };
};
typedef char AsuraPFXSourceTemplateHashOffset[
    (unsigned)&((Asura_PFX_Source_Template *)0)->m_uParticleTemplateHash == 172 ? 1 : -1];
typedef char AsuraPFXSourceTemplateSize[sizeof(Asura_PFX_Source_Template) == 0xe8 ? 1 : -1];

// Effect source: source template, offset, orientation, velocity, time offset, volume.
class Asura_PFX_Effect_SourceProperties {
public:
    unsigned int m_uTemplate;
    Asura_Vector_3 m_xOffset;
    Asura_Matrix_3x3 m_xOrient;
    Asura_Vector_3 m_xVelocity;
    float m_fTimeOffset;
    Asura_PFX_Volume m_xVolume;
    int m_iOrientationID;
};
typedef char AsuraPFXEffectSourcePropertiesVolumeOffset[
    (unsigned)&((Asura_PFX_Effect_SourceProperties *)0)->m_xVolume == 68 ? 1 : -1];
typedef char AsuraPFXEffectSourcePropertiesSize[sizeof(Asura_PFX_Effect_SourceProperties) == 0x68 ? 1 : -1];

#endif
