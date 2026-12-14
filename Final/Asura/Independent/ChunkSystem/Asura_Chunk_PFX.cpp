// PFX template chunks. Each reads a particle, source or effect template from the file and adds it to the particle
// system under its name hash; deleted again if it can't be added.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_PFX.h"
#include "Asura_FileAccess.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Templates.h"
#include "Asura_PFX_Classes.h"
#include "Asura_TextureManagement.h"
#include "Asura_Hash.h"
#include "Asura_String.h"
#include "Asura_NewArray.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_PFX_ParticleTemp::Process(int iFileHandle) const
{
    Asura_FileAccess::ReadString(iFileHandle, 0, 0);

    Asura_PFX_Particle_Template *pxTemplate = new Asura_PFX_Particle_Template(iFileHandle, Version);

    if (Asura_PFX_System::AddParticleTemplate(m_uNameHash, pxTemplate) < 0)
        delete pxTemplate;

    return true;
}

bool Asura_Chunk_PFX_SourceTemp::Process(int iFileHandle) const
{
    Asura_FileAccess::ReadString(iFileHandle, 0, 0);

    Asura_PFX_Source_Template *pxTemplate = new Asura_PFX_Source_Template(iFileHandle, Version);

    if (Asura_PFX_System::AddSourceTemplate(m_uNameHash, pxTemplate) < 0)
        delete pxTemplate;

    return true;
}

bool Asura_Chunk_PFX_EffectTemp::Process(int iFileHandle) const
{
    Asura_FileAccess::ReadString(iFileHandle, 0, 0);

    Asura_PFX_Effect_Template *pxTemplate = new Asura_PFX_Effect_Template(iFileHandle, Version);

    if (Asura_PFX_System::AddEffectTemplate(m_uNameHash, pxTemplate) < 0)
        delete pxTemplate;

    return true;
}

// Older versions: no far camera fade (100 to 200), frame rate, texture name (system default particle texture used) or
// volumetric depth scale.
Asura_PFX_Particle_Template::Asura_PFX_Particle_Template(int iFileHandle, int iVersion)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_PFX);

    m_pxRenderCommand = 0;

    m_xColour.ProcessFromFileHandle(iFileHandle);
    m_xSize.ProcessFromFileHandle(iFileHandle);
    m_xRotation.ProcessFromFileHandle(iFileHandle);
    m_xSizeVariation.ProcessFromFileHandle(iFileHandle);

    Asura_FileAccess::ReadData(iFileHandle, &m_uNumTextureFrames, 4, false);
    if (m_uNumTextureFrames == 0)
        m_pxTextureFrames = 0;
    else
        m_pxTextureFrames = new Asura_PFX_TextureFrame[m_uNumTextureFrames];
    for (unsigned int u = 0; u < m_uNumTextureFrames; u++) {
        Asura_FileAccess::ReadData(iFileHandle, &m_pxTextureFrames[u], sizeof(Asura_PFX_TextureFrame), false);
    }

    Asura_FileAccess::ReadData(iFileHandle, &m_eTranslucency, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fMinLifetime, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fMaxLifetimeDiff, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fBlurLength, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fFixedRotation, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uNumFixedRotations, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fLightingScale, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fNearFadeDistance, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fNearZeroDistance, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uFlags, 4, false);

    if (iVersion < 10) {
        m_fFarFadeDistance = 100.0f;
        m_fFarZeroDistance = 200.0f;
    } else {
        Asura_FileAccess::ReadData(iFileHandle, &m_fFarFadeDistance, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &m_fFarZeroDistance, 4, false);
    }

    if (iVersion < 11) {
        m_fFPS = 1.0f;
        m_bLoopAnimation = false;
        m_bUseFPS = false;
    } else {
        Asura_FileAccess::ReadData(iFileHandle, &m_fFPS, 4, false);
    }

    {
        Asura_String xTextureName;
        if (iVersion < 12)
            xTextureName = Asura_PFX_System::GetParticleTextureName();
        else
            xTextureName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);

        if (iVersion < 13)
            m_fVolumetricDepthScale = 0.0f;
        else
            Asura_FileAccess::ReadData(iFileHandle, &m_fVolumetricDepthScale, 4, false);

        m_iTextureHandle =
            Asura_Texture_Management::GetIndexFromHashID(Asura_GetHashID_IgnoreExtension(xTextureName.GetString()));
    }

    Asura_ResourceAllocator::PopResource();
}

// Versions before 5 have no spawn source.
Asura_PFX_Source_Template::Asura_PFX_Source_Template(int iFileHandle, int iVersion)
{
    m_xSpeed.ProcessFromFileHandle(iFileHandle);
    m_xAngle.ProcessFromFileHandle(iFileHandle);
    m_xSpeedSpread.ProcessFromFileHandle(iFileHandle);
    m_xAngleSpread.ProcessFromFileHandle(iFileHandle);
    m_xReleaseRate.ProcessFromFileHandle(iFileHandle);
    m_xReleaseRand.ProcessFromFileHandle(iFileHandle);
    m_xGravityStrength.ProcessFromFileHandle(iFileHandle);
    m_xTurbulenceStrength.ProcessFromFileHandle(iFileHandle);

    Asura_FileAccess::ReadData(iFileHandle, &m_xGravityVector, 12, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uParticleTemplateHash, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fDuration, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fAirResistance, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fParticleBounce, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fSourceBounce, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fParticleFriction, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fTimeScale, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fVelocityInheritance, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fTurbulenceFrequency, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fRangeMin, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fRangeMax, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_fRangeDelayTime, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uMaxParticles, 4, false);

    if (iVersion < 5) {
        m_iSpawnSourceIndex = -1;
    } else {
        Asura_FileAccess::ReadData(iFileHandle, &m_iSpawnSourceIndex, 4, false);
    }

    Asura_FileAccess::ReadData(iFileHandle, &m_uFlags, 4, false);
}

// Older versions: fewer sound properties (none before version 3), no photons per particle source, no always-on-top or
// particle photon flags, no sound event.
Asura_PFX_Effect_Template::Asura_PFX_Effect_Template(int iFileHandle, int iVersion)
{
    m_uNumInstances = 0;

    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_PFX);

    m_xPhotonColour.ProcessFromFileHandle(iFileHandle);
    m_xPhotonRadius.ProcessFromFileHandle(iFileHandle);
    if (iVersion >= 13) {
        Asura_FileAccess::ReadData(iFileHandle, &m_iPhotonPerParticleSource, 4, false);
    } else {
        m_iPhotonPerParticleSource = -1;
    }

    Asura_FileAccess::ReadData(iFileHandle, &m_uNumSources, 4, false);
    unsigned int uSource;
    AsuraNewArray(m_pxSources, m_uNumSources);
    Asura_PFX_Effect_SourceProperties *pxSource = m_pxSources;

    for (uSource = 0; uSource < m_uNumSources; uSource++, pxSource++) {
        Asura_FileAccess::ReadData(iFileHandle, &pxSource->m_uTemplate, 4, false);

        Asura_PFX_System::DoesSourceHashExist(pxSource->m_uTemplate);

        Asura_FileAccess::ReadData(iFileHandle, &pxSource->m_xOffset, 12, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxSource->m_xOrient, 36, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxSource->m_xVelocity, 12, false);
        Asura_FileAccess::ReadData(iFileHandle, &pxSource->m_fTimeOffset, 4, false);
        pxSource->m_xVolume.ProcessFromFileHandle(iFileHandle);
        Asura_FileAccess::ReadData(iFileHandle, &pxSource->m_iOrientationID, 4, false);
    }

    Asura_FileAccess::ReadData(iFileHandle, &m_fLifeTime, 4, false);

    m_pxSound = 0;
    if (iVersion >= 3) {
        if (iVersion < 10) {
            Asura_FileAccess::SkipData(iFileHandle, 16);
        } else {
            int iNumberOfSounds;
            Asura_FileAccess::ReadData(iFileHandle, &iNumberOfSounds, 4, false);
            if (iNumberOfSounds) {
                if (!m_pxSound)
                    m_pxSound = new Asura_PFX_Effect_SoundProperties;
                m_pxSound->m_iNumberOfSounds = iNumberOfSounds;
            }

            if (m_pxSound) {
                Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fMinPitch, 4, false);
                Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fMaxPitch, 4, false);
                if (iVersion >= 11) {
                    Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fInnerRange, 4, false);
                    Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fOuterRange, 4, false);
                    Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fVolume, 4, false);
                }
                if (iVersion >= 12) {
                    Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fMinTimeDelay, 4, false);
                    Asura_FileAccess::ReadData(iFileHandle, &m_pxSound->m_fMaxTimeDelay, 4, false);
                }

                AsuraNewArray(m_pxSound->m_puSoundHash, m_pxSound->m_iNumberOfSounds);

                for (int i = 0; i < m_pxSound->m_iNumberOfSounds; i++) {
                    const char *pszSoundName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
                    m_pxSound->m_puSoundHash[i] = Asura_GetHashID(pszSoundName);
                }
            } else {
                int iAmountToSkip = 8;
                if (iVersion >= 11)
                    iAmountToSkip = 20;
                if (iVersion >= 12)
                    iAmountToSkip += 8;
                Asura_FileAccess::SkipData(iFileHandle, iAmountToSkip);
            }
        }
    }

    Asura_FileAccess::ReadData(iFileHandle, &m_uFlags, 4, false);
    if (!m_pxSound)
        m_bHasSound = false;

    if (iVersion < 9)
        m_bAlwaysOnTop = false;

    if (iVersion < 8)
        m_bParticlePhotons = false;

    if (iVersion >= 7) {
        unsigned int uNumPlatformOverrides;
        Asura_FileAccess::ReadData(iFileHandle, &uNumPlatformOverrides, 4, false);
        if (uNumPlatformOverrides)
            Asura_FileAccess::SkipData(iFileHandle, uNumPlatformOverrides * 8);
    }

    if (iVersion >= 14) {
        Asura_FileAccess::ReadData(iFileHandle, &m_uSoundEvent, 4, false);
    } else {
        m_uSoundEvent = 0;
    }

    Asura_ResourceAllocator::PopResource();
}
