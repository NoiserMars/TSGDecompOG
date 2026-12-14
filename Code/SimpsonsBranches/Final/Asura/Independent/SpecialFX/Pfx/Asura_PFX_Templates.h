#ifndef ASURA_PFX_TEMPLATES_H
#define ASURA_PFX_TEMPLATES_H

#include "Asura_RGBA.h"
#include "Asura_Graph.h"
#include "Asura_Overlay_Quad.h"   // ASURA_TRANSLUCENCY_MODE
#include "Asura_ResourceAllocator.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Classes.h"

class Asura_PFX_QueuedRenderCommand;

// Particle texture frame: texture coords + time.
class Asura_PFX_TextureFrame {
public:
    float m_afTextureUVs[4];
    float m_fTime;
};
typedef char AsuraPFXTextureFrameSize[sizeof(Asura_PFX_TextureFrame) == 20 ? 1 : -1];

// Particle template. Colour, size and rotation graphs over a particle's life; translucency; lifetime; texture
// frames (played by frame rate or crossfaded); camera fades; flags.
class Asura_PFX_Particle_Template {
public:
    // Reads the template from a file (defined in Asura_Chunk_PFX.cpp).
    Asura_PFX_Particle_Template(int iFileHandle, int iVersion);
    ~Asura_PFX_Particle_Template();

    // The two texture frames to crossfade between at a time, plus the crossfade weight.
    // Texture frame shown at a time (defined where it's used).
    const Asura_PFX_TextureFrame *GetTextureFrameAtTime(float fTime) const;
    void GetTextureFramesForCrossfadeAtTime(float fTime, const Asura_PFX_TextureFrame *&pxFrame0,
                                            const Asura_PFX_TextureFrame *&pxFrame1, float &fWeight) const;
    // Particle lifetime: the minimum, plus (if the lifetime is random) a share of the extra lifetime picked by the
    // particle's seed.
    float GetLifetimeFromSeed(float fSeed) const
    {
        if (m_bRandomLifetime) {
            float fRand = 10.0f * fSeed;
            return m_fMinLifetime + m_fMaxLifetimeDiff * (fRand - (float)(int)fRand);
        }
        return m_fMinLifetime;
    }
    // Longest lifetime a particle can have.
    float GetMaxLifetime() const { return m_fMinLifetime + (m_bRandomLifetime ? m_fMaxLifetimeDiff : 0.0f); }

    Asura_Graph<Asura_RGBA> m_xColour;
    Asura_Graph<float> m_xSize;
    Asura_Graph<float> m_xRotation;
    Asura_Graph<float> m_xSizeVariation;
    ASURA_TRANSLUCENCY_MODE m_eTranslucency;
    float m_fMinLifetime;
    float m_fMaxLifetimeDiff;
    unsigned int m_uNumTextureFrames;
    float m_fBlurLength;
    float m_fFixedRotation;
    float m_fLightingScale;
    unsigned int m_uNumFixedRotations;
    float m_fNearFadeDistance;
    float m_fNearZeroDistance;
    float m_fFarFadeDistance;
    float m_fFarZeroDistance;
    float m_fFPS;
    int m_iTextureHandle;
    Asura_PFX_TextureFrame *m_pxTextureFrames;
    union {
        struct {
            unsigned int m_bUseLighting : 1;
            unsigned int m_bUseMotionBlur : 1;
            unsigned int m_bUseRandomRotation : 1;
            unsigned int m_bLoopAnimation : 1;
            unsigned int m_bUseFPS : 1;
            unsigned int m_bUseVelocityDependentRotation : 1;
            unsigned int m_bAlwaysVertical : 1;
            unsigned int m_bAlwaysHorizontal : 1;
            unsigned int m_bRandomTextureOrient : 1;
            unsigned int m_b3DRotation : 1;
            unsigned int m_bMirrorRotation : 1;
            unsigned int m_bAlwaysExport : 1;
            unsigned int m_bAlignEffectX : 1;
            unsigned int m_bAlignEffectY : 1;
            unsigned int m_bAlignEffectZ : 1;
            unsigned int m_bFixedRotation : 1;
            unsigned int m_bNearCameraFade : 1;
            unsigned int m_bRandomLifetime : 1;
            unsigned int m_bUseSizeScale : 1;
            unsigned int m_bPreLighting : 1;
            unsigned int m_bFarCameraFade : 1;
            unsigned int m_bCrossfadeTextureFrames : 1;
            unsigned int m_bCanUseExpensiveClipping : 1;
            unsigned int m_bBillboardJustX : 1;
            unsigned int m_bBillboardJustY : 1;
            unsigned int m_bUseUVAsAspect : 1;
            unsigned int m_bLooped : 1;
        };
        unsigned int m_uFlags;
    };
    float m_fVolumetricDepthScale;
    Asura_PFX_QueuedRenderCommand *m_pxRenderCommand;
};
typedef char AsuraPFXParticleTemplateSize[sizeof(Asura_PFX_Particle_Template) == 152 ? 1 : -1];

// Template frees its texture frames from the particle-system resource.
inline Asura_PFX_Particle_Template::~Asura_PFX_Particle_Template()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_PFX);
    if (m_pxTextureFrames)
    {
        delete[] m_pxTextureFrames;
        m_pxTextureFrames = 0;
    }
    Asura_ResourceAllocator::PopResource();
}

// Effect sound: sounds it picks from, pitch range, falloff ranges, volume, range of delays between plays.
class Asura_PFX_Effect_SoundProperties {
public:
    // No sounds, unit pitch and volume, falloff from 1 to 20, no delay.
    Asura_PFX_Effect_SoundProperties()
    {
        m_iNumberOfSounds = 0;
        m_puSoundHash = 0;
        m_fMinPitch = 1.0f;
        m_fMaxPitch = 1.0f;
        m_fInnerRange = 1.0f;
        m_fOuterRange = 20.0f;
        m_fVolume = 1.0f;
        m_fMinTimeDelay = 0.0f;
        m_fMaxTimeDelay = 0.0f;
    }
    ~Asura_PFX_Effect_SoundProperties()
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_PFX);
        if (m_puSoundHash)
        {
            delete[] m_puSoundHash;
            m_puSoundHash = 0;
        }
        Asura_ResourceAllocator::PopResource();
    }

    int m_iNumberOfSounds;
    unsigned int *m_puSoundHash;
    float m_fMinPitch;
    float m_fMaxPitch;
    float m_fInnerRange;
    float m_fOuterRange;
    float m_fVolume;
    float m_fMinTimeDelay;
    float m_fMaxTimeDelay;
};
typedef char AsuraPFXEffectSoundPropertiesSize[sizeof(Asura_PFX_Effect_SoundProperties) == 36 ? 1 : -1];

// Template frees its sources and sound from the particle-system resource.
inline Asura_PFX_Effect_Template::~Asura_PFX_Effect_Template()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_PFX);
    if (m_pxSources)
    {
        delete[] m_pxSources;
        m_pxSources = 0;
    }
    if (m_pxSound)
    {
        delete m_pxSound;
    }
    Asura_ResourceAllocator::PopResource();
}

#endif
