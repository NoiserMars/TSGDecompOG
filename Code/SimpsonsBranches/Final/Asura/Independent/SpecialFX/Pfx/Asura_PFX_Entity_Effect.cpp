// Particle effect placed in the world. Sources come from the template's source properties, placed relative to the
// effect. Also age and looping, the bounding box its particles can reach, photons (one for the effect, or one per
// particle) and sounds.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Source.h"
#include "Asura_PFX_Templates.h"
#include "Asura_PFX_Classes.h"
#include "Asura_Photon.h"
#include "Asura_Sound_System.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"

static inline bool HasRandomDelay(const Asura_PFX_Effect_SoundProperties *pxSound)
{
    return pxSound->m_fMaxTimeDelay != 0.0f;
}

// A scale written on the left, for the colour graphs' blends.
inline Asura_RGBA operator*(float fScale, const Asura_RGBA &xColour)
{
    return Asura_RGBA(xColour.m_fR * fScale, xColour.m_fG * fScale, xColour.m_fB * fScale, xColour.m_fA * fScale);
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline void Asura_PFX_Entity_Effect::CalculateBoundingBox()
{
    if (m_ppxSources) {
        Asura_Bounding_Box xBB;
        xBB.Reset();
        for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++)
            m_ppxSources[uSource]->ExpandBoundingBox(xBB);
        m_xRelativeStaticBB = xBB;
        m_xRelativeStaticBB.Displace(-m_xPosition);
        SetBoundingBox(xBB);
    }
}

inline void Asura_PFX_Entity_Effect::ShutdownPhotons()
{
    if (m_ppxPhotons) {
        while (m_uCurrentNumberOfPhotons)
            Asura_Photon_System::DestroyPhoton(m_ppxPhotons[--m_uCurrentNumberOfPhotons]);
        delete[] m_ppxPhotons;
        m_ppxPhotons = 0;
    }
}

// Effect finished: goes on standby if preserved while inactive, else destroyed.
inline void Asura_PFX_Entity_Effect::OnFinish()
{
    if (m_bPreserveWhileInactive)
        m_eState = ASURA_PFX_EFFECT_STANDBY;
    else
        m_eState = ASURA_PFX_EFFECT_DESTROYED;
    ShutdownPhotons();
    if (m_iSoundID != -1)
        Asura_Sound_System::DestroySound(m_iSoundID);
    if (m_iSoundEventHandle != -1)
        Asura_Sound_Event_System::Stop(m_iSoundEventHandle);
}

unsigned int Asura_PFX_Entity_Effect::Create(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                             unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                                             unsigned short usPFXFlags)
{
    if (Asura_PFX_System::CanCreateEffect()) {
        Asura_PFX_Entity_Effect *pxEffect =
            new Asura_PFX_Entity_Effect(xPosition, xDirection, uTemplate, pxVolumeOverride, usPFXFlags);
        if (pxEffect && pxEffect->m_eState != ASURA_PFX_EFFECT_DESTROYED)
            return pxEffect->m_uEffectID;
    }
    return 0;
}

unsigned int Asura_PFX_Entity_Effect::Create(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection,
                                             unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                                             unsigned short usPFXFlags)
{
    Asura_Matrix_3x3 xOri;
    Asura_Maths::OrientationFromDirection(xOri, xDirection);
    return Create(xPosition, xOri, uTemplate, pxVolumeOverride, usPFXFlags);
}

// Sources are placed by their offsets and orientations unless a volume overrides them all. Missing template, or no
// valid source -> the effect is destroyed at once.
Asura_PFX_Entity_Effect::Asura_PFX_Entity_Effect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                                 unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                                                 unsigned short usPFXFlags)
    : Asura_PFX_Effect(usPFXFlags), m_xPosition(xPosition), m_xDirection(xDirection), m_ppxPhotons(0),
      m_uCurrentNumberOfPhotons(0), m_iSoundID(-1), m_fSoundDelay(-1.0f), m_iSoundEventHandle(-1), m_fAge(0.0f),
      m_ppxSources(0)
{
    m_bSourceVolumeOverridden = pxVolumeOverride != 0;
    m_bHasCollisionPlane = false;
    m_bPreserveWhileInactive = (usPFXFlags & 0x100) > 0;
    m_bNeedToPregenerate = true;
    m_fMaxParticleLifespan = 0.0f;

    m_xMovementBB.SetToPoint(m_xPosition);
    m_xPrevMovementBB.SetToPoint(m_xPosition);
    m_fMovementBBTimer = 0.0f;
    m_bUsingMovementBBs = false;

    m_pxTemplate = Asura_PFX_System::GetEffectTempByHash(uTemplate);

    if (m_pxTemplate) {
        m_pxTemplate->m_uNumInstances++;

        m_ppxSources = new Asura_PFX_Source *[m_pxTemplate->m_uNumSources];
        bool bValidSource = false;
        const Asura_PFX_Effect_SourceProperties *pxSourceProp = m_pxTemplate->m_pxSources;
        for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++, pxSourceProp++) {
            if (pxVolumeOverride) {
                m_ppxSources[uSource] =
                    new Asura_PFX_Source(this, xPosition, xDirection, pxSourceProp->m_uTemplate, *pxVolumeOverride);
            } else {
                m_ppxSources[uSource] = new Asura_PFX_Source(this, pxSourceProp->m_xOffset * xDirection + xPosition,
                                                             xDirection * pxSourceProp->m_xOrient,
                                                             pxSourceProp->m_uTemplate, pxSourceProp->m_xVolume);
            }

            if (m_ppxSources[uSource]->m_pxTemplate && m_ppxSources[uSource]->m_pxParticleTemplate) {
                if (m_ppxSources[uSource]->m_pxTemplate->m_bUseSourceDynamics)
                    m_ppxSources[uSource]->m_xVelocity = pxSourceProp->m_xVelocity * xDirection;
                bValidSource = true;
            }

            if (m_ppxSources[uSource]->m_pxParticleTemplate) {
                m_fMaxParticleLifespan = Asura_Maths::Max(m_fMaxParticleLifespan,
                                                          m_ppxSources[uSource]->m_pxParticleTemplate->GetMaxLifetime());
            }
        }

        if (bValidSource) {
            if (usPFXFlags & 0x200)
                m_eState = ASURA_PFX_EFFECT_STANDBY;
            else
                OnStart();
            CalculateBoundingBox();
        } else {
            m_eState = ASURA_PFX_EFFECT_DESTROYED;
        }

        if (m_pxTemplate->m_bAlwaysOnTop)
            m_usPFXFlags |= 0x810;
    } else {
        m_eState = ASURA_PFX_EFFECT_DESTROYED;
    }

    m_usPFXFlags |= 0x1000;
}

Asura_PFX_Entity_Effect::~Asura_PFX_Entity_Effect()
{
    if (m_pxTemplate) {
        m_pxTemplate->m_uNumInstances--;
        if (m_ppxSources) {
            for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++)
                delete m_ppxSources[uSource];
            delete[] m_ppxSources;
        }
    }
    ShutdownPhotons();
    if (m_iSoundID != -1)
        Asura_Sound_System::DestroySound(m_iSoundID);
    if (m_iSoundEventHandle != -1)
        Asura_Sound_Event_System::Stop(m_iSoundEventHandle);
}

void Asura_PFX_Entity_Effect::Update()
{
    if (m_ppxSources) {
        float fTimeSlice = Asura_Timers::GetGameTimeSlice();

        // A moving effect's box covers where its particles can still be, i.e. the area it moved through in the last
        // particle lifespan.
        if (m_bUsingMovementBBs) {
            m_fMovementBBTimer += fTimeSlice;
            if (m_fMovementBBTimer >= m_fMaxParticleLifespan) {
                m_fMovementBBTimer = 0.0f;
                m_xPrevMovementBB = m_xMovementBB;
                m_xMovementBB.SetToPoint(m_xPosition);
                m_bUsingMovementBBs = !(m_xMovementBB == m_xPrevMovementBB);
                Asura_Bounding_Box xBB = m_xPrevMovementBB;
                xBB.MinX += m_xRelativeStaticBB.MinX;
                xBB.MinY += m_xRelativeStaticBB.MinY;
                xBB.MinZ += m_xRelativeStaticBB.MinZ;
                xBB.MaxX += m_xRelativeStaticBB.MaxX;
                xBB.MaxY += m_xRelativeStaticBB.MaxY;
                xBB.MaxZ += m_xRelativeStaticBB.MaxZ;
                SetBoundingBox(xBB);
            }
        }

        bool bVisible = GetCameraFlags(false) != 0;

        float fAgeIncrement = 0.0f;
        if (m_pxTemplate->m_fLifeTime > 0.0f)
            fAgeIncrement = fTimeSlice / m_pxTemplate->m_fLifeTime;
        m_fAge += fAgeIncrement;
        if (m_fAge > 1.0f) {
            if (m_pxTemplate->m_bLooping && m_eState == ASURA_PFX_EFFECT_RUNNING) {
                Start();
                m_fAge = fAgeIncrement;
            } else {
                m_eState = ASURA_PFX_EFFECT_STOPPING;
            }
        }

        UpdatePhotons();

        float fSeconds = m_fAge * m_pxTemplate->m_fLifeTime;
        const Asura_PFX_Effect_SourceProperties *pxSourceProp = m_pxTemplate->m_pxSources;
        for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++, pxSourceProp++) {
            if (fSeconds > pxSourceProp->m_fTimeOffset)
                m_ppxSources[uSource]->Update(bVisible);
        }

        UpdateSound(fTimeSlice);

        if (m_eState == ASURA_PFX_EFFECT_STOPPING) {
            bool bFinish = true;
            if (m_pxTemplate->m_bHasSound && m_iSoundID != -1) {
                if (m_pxTemplate->m_bSoundLoops)
                    Asura_Sound_System::DestroySound(m_iSoundID);
                else
                    bFinish = !Asura_Sound_System::SoundIsPlaying(m_iSoundID);
            }
            if (m_iSoundEventHandle != -1) {
                if (Asura_Sound_Event_System::IsLooping(m_iSoundEventHandle))
                    Asura_Sound_Event_System::Stop(m_iSoundEventHandle);
                else
                    bFinish = !Asura_Sound_Event_System::IsPlaying(m_iSoundEventHandle);
            }
            if (bFinish) {
                for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++) {
                    if (m_ppxSources[uSource]->m_uNumParticles)
                        bFinish = false;
                }
            }
            if (bFinish)
                OnFinish();
        }
    }
}

void Asura_PFX_Entity_Effect::Render()
{
    if (m_ppxSources) {
        for (int iSource = m_pxTemplate->m_uNumSources - 1; iSource >= 0; iSource--)
            m_ppxSources[iSource]->Render(m_pxTemplate->m_bOrderedRender);
    }
}

void Asura_PFX_Entity_Effect::Stop(bool bImmediate)
{
    if (bImmediate)
        OnFinish();
    else
        m_eState = ASURA_PFX_EFFECT_STOPPING;

    if (m_ppxSources) {
        for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++)
            m_ppxSources[uSource]->Stop(bImmediate);
    }
}

// Restarts the effect: every source goes back to its place relative to the effect.
void Asura_PFX_Entity_Effect::Start()
{
    m_fAge = 0.0f;
    const Asura_PFX_Effect_SourceProperties *pxSourceProp = m_pxTemplate->m_pxSources;
    for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++, pxSourceProp++) {
        m_ppxSources[uSource]->m_fAge = 0.0f;
        if (m_bSourceVolumeOverridden) {
            m_ppxSources[uSource]->m_xPosition = m_xPosition;
            m_ppxSources[uSource]->m_xDirection = m_xDirection;
        } else {
            m_ppxSources[uSource]->m_xPosition = pxSourceProp->m_xOffset * m_xDirection + m_xPosition;
            m_ppxSources[uSource]->m_xDirection = m_xDirection * pxSourceProp->m_xOrient;
        }
        if (m_ppxSources[uSource]->m_pxTemplate && m_ppxSources[uSource]->m_pxTemplate->m_bUseSourceDynamics)
            m_ppxSources[uSource]->m_xVelocity = pxSourceProp->m_xVelocity * m_xDirection;
    }
    OnStart();
}

void Asura_PFX_Entity_Effect::SetPosition(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection,
                                          bool bTeleport)
{
    SetPosAndOri(xPosition, &xDirection, bTeleport);
}

void Asura_PFX_Entity_Effect::SetPosition(const Asura_Vector_3 &xPosition, bool bTeleport)
{
    SetPosAndOri(xPosition, 0, bTeleport);
}

// Moves the effect (and turns it if given an orientation). The box follows. Sources whose particles move with them
// carry their particles along (every source, for an effect that ignores module linking or moves with the effect).
void Asura_PFX_Entity_Effect::SetPosAndOri(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 *pxOri,
                                           bool bTeleport)
{
    if (m_pxTemplate) {
        if (m_xPosition != xPosition) {
            if (m_usPFXFlags & 0x80) {
                Asura_Bounding_Box xBB = m_xRelativeStaticBB;
                xBB.Displace(xPosition);
                SetBoundingBox(xBB);
            } else {
                if (!m_bUsingMovementBBs) {
                    m_bUsingMovementBBs = true;
                    m_xMovementBB.SetToPoint(m_xPosition);
                    m_xPrevMovementBB.SetToPoint(m_xPosition);
                    m_fMovementBBTimer = 0.0f;
                }
                m_xMovementBB.Set(xPosition);
                Asura_Bounding_Box xBB = m_xMovementBB;
                xBB.Set(m_xPrevMovementBB);
                xBB.MinX += m_xRelativeStaticBB.MinX;
                xBB.MinY += m_xRelativeStaticBB.MinY;
                xBB.MinZ += m_xRelativeStaticBB.MinZ;
                xBB.MaxX += m_xRelativeStaticBB.MaxX;
                xBB.MaxY += m_xRelativeStaticBB.MaxY;
                xBB.MaxZ += m_xRelativeStaticBB.MaxZ;
                SetBoundingBox(xBB);
            }
        }

        if (m_ppxSources) {
            const Asura_PFX_Effect_SourceProperties *pxSourceProp = m_pxTemplate->m_pxSources;
            for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++, pxSourceProp++) {
                if (m_bSourceVolumeOverridden) {
                    m_ppxSources[uSource]->m_xPosition = xPosition;
                    if (pxOri)
                        m_ppxSources[uSource]->m_xDirection = *pxOri;
                } else {
                    if (pxOri) {
                        m_ppxSources[uSource]->m_xPosition = pxSourceProp->m_xOffset * *pxOri + xPosition;
                        m_ppxSources[uSource]->m_xDirection = *pxOri * pxSourceProp->m_xOrient;
                    } else {
                        m_ppxSources[uSource]->m_xPosition = pxSourceProp->m_xOffset * m_xDirection + xPosition;
                    }
                }

                bool bMoveParticles = false;
                if (m_ppxSources[uSource]->m_pxTemplate) {
                    if (m_ppxSources[uSource]->m_pxTemplate->m_bMovePclesWithSource)
                        bMoveParticles = true;
                    else if (m_ppxSources[uSource]->m_pxTemplate->m_bUseSourceDynamics && pxOri)
                        m_ppxSources[uSource]->m_xVelocity = pxSourceProp->m_xVelocity * *pxOri;
                }
                if ((m_usPFXFlags & 0x80) || m_pxTemplate->m_bMoveWithEffect)
                    bMoveParticles = true;

                if (bMoveParticles) {
                    Asura_Vector_3 xDisplacement = xPosition - m_xPosition;
                    for (unsigned int i = 0; i < m_ppxSources[uSource]->m_uNumParticles; i++)
                        m_ppxSources[uSource]->m_pxParticles[i].m_xPosition += xDisplacement;
                }
            }
        }

        if (bTeleport) {
            m_xDelta.x = m_xDelta.y = m_xDelta.z = 0.0f;
        } else if (!(m_usPFXFlags & 0x80) && !m_pxTemplate->m_bMoveWithEffect) {
            m_xDelta = xPosition - m_xPosition;
        }

        m_xPosition = xPosition;
        if (pxOri)
            m_xDirection = *pxOri;
    }
}

// Turns the sources with this orientation ID; ID 0 also turns the effect.
void Asura_PFX_Entity_Effect::SetOrientation(const Asura_Matrix_3x3 &xOrientation, int iOrientationID)
{
    if (m_pxTemplate) {
        if (m_ppxSources) {
            const Asura_PFX_Effect_SourceProperties *pxSourceProp = m_pxTemplate->m_pxSources;
            for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++, pxSourceProp++) {
                if (pxSourceProp->m_iOrientationID == iOrientationID) {
                    if (m_bSourceVolumeOverridden) {
                        m_ppxSources[uSource]->m_xDirection = xOrientation;
                    } else {
                        m_ppxSources[uSource]->m_xPosition = pxSourceProp->m_xOffset * xOrientation + m_xPosition;
                        m_ppxSources[uSource]->m_xDirection = xOrientation * pxSourceProp->m_xOrient;
                    }
                }
            }
        }
        if (iOrientationID == 0)
            m_xDirection = xOrientation;
    }
}

void Asura_PFX_Entity_Effect::SetAge(float fAge)
{
    m_fAge = fAge;
    float fAgeInSeconds = m_fAge * m_pxTemplate->m_fLifeTime;
    for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++) {
        if (m_ppxSources[uSource]->m_pxTemplate) {
            if (m_ppxSources[uSource]->m_pxTemplate->m_fDuration > 0.0f)
                m_ppxSources[uSource]->m_fAge = fAgeInSeconds / m_ppxSources[uSource]->m_pxTemplate->m_fDuration;
            else
                m_ppxSources[uSource]->m_fAge = 1.0f;
        }
    }
}

// Starts the effect: photons, sound delay, sound event, plus the particles of a looping effect that starts full.
void Asura_PFX_Entity_Effect::OnStart()
{
    m_eState = ASURA_PFX_EFFECT_RUNNING;

    if (m_pxTemplate->m_bHasPhoton && !(m_usPFXFlags & 0x40)) {
        unsigned int uMaxTotalParticles = 0;
        for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++) {
            if (m_pxTemplate->m_iPhotonPerParticleSource == -1 || m_pxTemplate->m_iPhotonPerParticleSource == (int)uSource) {
                if (m_ppxSources[uSource]->m_pxTemplate)
                    uMaxTotalParticles += m_ppxSources[uSource]->m_pxTemplate->m_uMaxParticles;
            }
        }
        InitialisePhotons(uMaxTotalParticles);
        UpdatePhotons();
    }

    if (m_pxTemplate->m_bHasSound) {
        if (m_pxTemplate->m_bSoundLoops) {
            if (m_iSoundID == -1)
                m_fSoundDelay = Asura_Random::GetFloat(m_pxTemplate->m_pxSound->m_fMinTimeDelay,
                                                       m_pxTemplate->m_pxSound->m_fMaxTimeDelay);
        } else {
            if (m_iSoundID != -1)
                Asura_Sound_System::DestroySound(m_iSoundID);
            float fMaxDelay = m_pxTemplate->m_pxSound->m_fMaxTimeDelay;
            float fMinDelay = m_pxTemplate->m_pxSound->m_fMinTimeDelay;
            m_fSoundDelay = Asura_Random::GetFloat(fMinDelay, fMaxDelay);
        }
    }

    if (m_pxTemplate->m_uSoundEvent) {
        if (m_iSoundEventHandle != -1 && !Asura_Sound_Event_System::IsLooping(m_iSoundEventHandle))
            Asura_Sound_Event_System::Stop(m_iSoundEventHandle);
        if (m_iSoundEventHandle == -1) {
            const Asura_Sound_Event *pxEvent =
                Asura_Sound_Event_Storage::s_xHandler.FindEvent(m_pxTemplate->m_uSoundEvent);
            if (pxEvent)
                Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSoundEventHandle, &m_xPosition, 1.0f);
        }
    }

    if (m_pxTemplate->m_bPregenerate && m_bNeedToPregenerate && m_pxTemplate->m_bLooping && m_ppxSources) {
        Asura_PFX_Source *pThisSource;
        for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++) {
            pThisSource = m_ppxSources[uSource];
            if (!pThisSource->m_pxTemplate || !pThisSource->m_pxParticleTemplate)
                return;
            if (!pThisSource->m_bInRange)
                return;
            float fSourceLifeTime = pThisSource->m_pxTemplate->m_fDuration;
            float fParticleLifeTime = pThisSource->m_pxParticleTemplate->GetMaxLifetime();
            if (fSourceLifeTime < m_pxTemplate->m_fLifeTime) {
                for (float fTime = 0.0f; fTime < fParticleLifeTime; fTime += m_pxTemplate->m_fLifeTime)
                    pThisSource->Generate(fTime, fSourceLifeTime);
            } else {
                pThisSource->Generate(0.0f, fParticleLifeTime);
            }
        }
        m_bNeedToPregenerate = false;
    }
}

// Plays one of the template's sounds (picked at random) at the effect, with a random pitch.
void Asura_PFX_Entity_Effect::CreateSound()
{
    if (m_pxTemplate->m_pxSound && m_pxTemplate->m_pxSound->m_iNumberOfSounds) {
        unsigned int iSoundIndex = 0;
        if (m_pxTemplate->m_pxSound->m_iNumberOfSounds > 1)
            iSoundIndex = Asura_Random::GetIntU() % m_pxTemplate->m_pxSound->m_iNumberOfSounds;
        Asura_Sound_ID eSoundID = Asura_Sound_System::GetSoundIDFromHash(m_pxTemplate->m_pxSound->m_puSoundHash[iSoundIndex]);
        if (eSoundID) {
            m_iSoundID = Asura_Sound_System::Create3dSound(eSoundID, &m_xPosition, -1.0f, -1.0f);
            if (m_iSoundID != -1) {
                Asura_Sound_System::SetSoundPitch(m_iSoundID, Asura_Random::GetFloat(m_pxTemplate->m_pxSound->m_fMinPitch,
                                                                                     m_pxTemplate->m_pxSound->m_fMaxPitch));
                if (m_pxTemplate->m_bUseSoundRadiusAndVolume) {
                    Asura_Sound_System::SetSoundVolume(m_iSoundID, m_pxTemplate->m_pxSound->m_fVolume);
                    Asura_Sound_System::SetSoundRadius(m_iSoundID, m_pxTemplate->m_pxSound->m_fInnerRange,
                                                       m_pxTemplate->m_pxSound->m_fOuterRange);
                }
                Asura_Sound_System::PlaySound(m_iSoundID, m_pxTemplate->m_bSoundLoops &&
                                                              !HasRandomDelay(m_pxTemplate->m_pxSound));
            }
        }
    }
    m_fSoundDelay = -1.0f;
}

Asura_PFX_Source *Asura_PFX_Entity_Effect::GetSource(unsigned int uSourceNum) const
{
    if (uSourceNum < m_pxTemplate->m_uNumSources)
        return m_ppxSources[uSourceNum];
    return 0;
}

// One photon for the effect, or (for particle photons) room for one per particle.
void Asura_PFX_Entity_Effect::InitialisePhotons(unsigned int uMaxTotalParticles)
{
    if (!m_ppxPhotons) {
        unsigned int uPhotonArraySize = 1;
        if (m_pxTemplate->m_bParticlePhotons)
            uPhotonArraySize = uMaxTotalParticles;
        m_ppxPhotons = new Asura_Photon *[uPhotonArraySize];
        for (unsigned int uPhoton = 0; uPhoton < uPhotonArraySize; uPhoton++)
            m_ppxPhotons[uPhoton] = 0;
        m_uCurrentNumberOfPhotons = 0;
    }

    if (!m_pxTemplate->m_bParticlePhotons) {
        if (!m_uCurrentNumberOfPhotons) {
            m_ppxPhotons[0] = Asura_Photon_System::CreatePhoton();
            if (m_ppxPhotons[0])
                m_uCurrentNumberOfPhotons = 1;
        } else if (m_uCurrentNumberOfPhotons > 1) {
            for (unsigned int uPhoton = 1; uPhoton < m_uCurrentNumberOfPhotons; uPhoton++) {
                Asura_Photon_System::DestroyPhoton(m_ppxPhotons[uPhoton]);
                m_ppxPhotons[uPhoton] = 0;
            }
        }
    }
}

// The photons take the template's photon colour and radius at the particle's (or the effect's) age.
void Asura_PFX_Entity_Effect::UpdatePhotons()
{
    if (m_ppxPhotons) {
        if (m_pxTemplate->m_bParticlePhotons) {
            unsigned int uPhoton = 0;
            for (unsigned int uSource = 0; uSource < m_pxTemplate->m_uNumSources; uSource++) {
                if (m_pxTemplate->m_iPhotonPerParticleSource == -1 || m_pxTemplate->m_iPhotonPerParticleSource == (int)uSource) {
                    for (unsigned int uParticle = 0; uParticle < m_ppxSources[uSource]->m_uNumParticles; uParticle++) {
                        if (!m_ppxPhotons[uPhoton]) {
                            m_ppxPhotons[uPhoton] = Asura_Photon_System::CreatePhoton();
                            if (!m_ppxPhotons[uPhoton])
                                continue;
                        }
                        float fAge = m_ppxSources[uSource]->m_pxParticles[uParticle].m_fAge;
                        Asura_RGBA xPhotonColour = m_pxTemplate->m_xPhotonColour.GetValueAtTime_Discrete(fAge);
                        m_ppxPhotons[uPhoton]->SetColours(xPhotonColour.m_fR, xPhotonColour.m_fG, xPhotonColour.m_fB);
                        m_ppxPhotons[uPhoton]->SetRange(m_pxTemplate->m_xPhotonRadius.GetValueAtTime_Discrete(fAge));
                        m_ppxPhotons[uPhoton]->SetPosition(m_ppxSources[uSource]->m_pxParticles[uParticle].m_xPosition);
                        uPhoton++;
                    }
                }
            }
            unsigned int uNewNumPhotons = uPhoton;
            for (; uPhoton < m_uCurrentNumberOfPhotons; uPhoton++) {
                Asura_Photon_System::DestroyPhoton(m_ppxPhotons[uPhoton]);
                m_ppxPhotons[uPhoton] = 0;
            }
            m_uCurrentNumberOfPhotons = uNewNumPhotons;
        } else if (m_ppxPhotons[0]) {
            Asura_RGBA xPhotonColour = m_pxTemplate->m_xPhotonColour.GetValueAtTime_Discrete(m_fAge);
            m_ppxPhotons[0]->SetColours(xPhotonColour.m_fR, xPhotonColour.m_fG, xPhotonColour.m_fB);
            m_ppxPhotons[0]->SetRange(m_pxTemplate->m_xPhotonRadius.GetValueAtTime_Discrete(m_fAge));
            m_ppxPhotons[0]->SetPosition(m_xPosition);
        }
    }
}

// Keeps the sound at the effect, and for a repeating sound counts down to the next play.
void Asura_PFX_Entity_Effect::UpdateSound(float fTimeSlice)
{
    if (m_pxTemplate->m_bHasSound) {
        if (m_iSoundID != -1) {
            if (Asura_Sound_System::SoundIsPlaying(m_iSoundID)) {
                Asura_Sound_System::SetSoundPosition(m_iSoundID, m_xPosition, Asura_Sound_System::s_b3dSoundEQDefault);
                Asura_PFX_System::s_uNumPFXSounds++;
            } else {
                Asura_Sound_System::DestroySound(m_iSoundID);
            }
        }
        if (m_iSoundID == -1) {
            if (m_fSoundDelay >= 0.0f) {
                m_fSoundDelay -= fTimeSlice;
                if (m_fSoundDelay <= 0.0f)
                    CreateSound();
            } else if (m_pxTemplate->m_bSoundLoops && m_eState != ASURA_PFX_EFFECT_STOPPING) {
                m_fSoundDelay = Asura_Random::GetFloat(m_pxTemplate->m_pxSound->m_fMinTimeDelay,
                                                       m_pxTemplate->m_pxSound->m_fMaxTimeDelay);
            }
        }
    }

    if (m_iSoundEventHandle != -1) {
        if (Asura_Sound_Event_System::IsPlaying(m_iSoundEventHandle))
            Asura_Sound_Event_System::UpdatePosition(m_iSoundEventHandle, m_xPosition);
        else
            Asura_Sound_Event_System::Stop(m_iSoundEventHandle);
    }
}
