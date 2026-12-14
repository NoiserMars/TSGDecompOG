// Particle source. Created from its template. Per-frame update: move the source, camera range test, age / remove
// particles, release new ones, light them. Also rendering, stopping, the bounding box its particles can reach, and
// pre-generating particles over a span of the source's life.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_PFX_Source.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Templates.h"
#include "Asura_GI_Solution.h"
#include "Asura_SphericalHarmonics.h"
#include "Asura_Camera.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_Dynamics_System.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Quat_Rotation.h"
#include "MSL_math.h"

// A scale written on the left, for the vector graphs' blends.
inline Asura_Vector_3 operator*(float fScale, const Asura_Vector_3 &xVector)
{
    Asura_Vector_3 xRetVal;
    PSVECScale((const Vec *)&xVector, (Vec *)&xRetVal, fScale);
    return xRetVal;
}

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_PFX_Lighting::UpdateLighting(const Asura_PFX_Particle_Template *pxParticleTemplate, const Asura_Vector_3 &xPos)
{
    float fScale = pxParticleTemplate->m_fLightingScale;

    if (!pxParticleTemplate->m_bPreLighting || !m_xLightingSolution.IsStaticValid())
        m_xLightingSolution.SetPosition(xPos);

    if (m_xLightingSolution.IsStaticValid() ? m_fCachedScale != fScale : true) {
        m_xLightingSolution.RecalculateLighting(true, false);

        const Asura_SphericalHarmonics_Order2_RGB &xSH = Asura_GI_Solution::s_xSHForCurrentRender;
        m_xLightingValues.m_fR = Asura_Maths::Abs(xSH.m_afRedCoefficients[0]) + Asura_Maths::Abs(xSH.m_afRedCoefficients[1]) +
                                 Asura_Maths::Abs(xSH.m_afRedCoefficients[2]) + Asura_Maths::Abs(xSH.m_afRedCoefficients[3]);
        m_xLightingValues.m_fG = Asura_Maths::Abs(xSH.m_afGreenCoefficients[0]) +
                                 Asura_Maths::Abs(xSH.m_afGreenCoefficients[1]) +
                                 Asura_Maths::Abs(xSH.m_afGreenCoefficients[2]) +
                                 Asura_Maths::Abs(xSH.m_afGreenCoefficients[3]);
        m_xLightingValues.m_fB = Asura_Maths::Abs(xSH.m_afBlueCoefficients[0]) +
                                 Asura_Maths::Abs(xSH.m_afBlueCoefficients[1]) +
                                 Asura_Maths::Abs(xSH.m_afBlueCoefficients[2]) +
                                 Asura_Maths::Abs(xSH.m_afBlueCoefficients[3]);
        m_xLightingValues.m_fA = 1.0f;

        // Below full scale the lighting is blended towards white.
        if (fScale < 1.0f) {
            m_xLightingValues.m_fR = Asura_Graph_Lerp(1.0f, m_xLightingValues.m_fR, fScale);
            m_xLightingValues.m_fG = Asura_Graph_Lerp(1.0f, m_xLightingValues.m_fG, fScale);
            m_xLightingValues.m_fB = Asura_Graph_Lerp(1.0f, m_xLightingValues.m_fB, fScale);
        }

        m_fCachedScale = fScale;
    }
}

Asura_PFX_Source::Asura_PFX_Source(Asura_PFX_Effect *pxEffect, const Asura_Vector_3 &xPosition,
                                   const Asura_Matrix_3x3 &xDirection, unsigned int uTemplateHash,
                                   const Asura_PFX_Volume &xVolume)
    : m_pxEffect(pxEffect), m_xPosition(xPosition), m_xDirection(xDirection), m_xVolume(xVolume), m_pxParticles(0),
      m_uNumParticles(0), m_pxTemplate(0), m_pxParticleTemplate(0), m_fParticleReleaseCounter(0.0f), m_fAge(0.0f),
      m_fRangeTimer(0.0f), m_pxLighting(0), m_uFlags(0)
{
    m_pxTemplate = Asura_PFX_System::GetSourceTempByHash(uTemplateHash);

    if (!m_pxTemplate)
        return;

    m_fRangeTimer = m_pxTemplate->m_fRangeDelayTime;

    m_pxParticleTemplate = Asura_PFX_System::GetParticleTempByHash(m_pxTemplate->m_uParticleTemplateHash);

    if (m_pxParticleTemplate && m_pxParticleTemplate->m_bUseLighting)
        m_pxLighting = new Asura_PFX_Lighting;

    m_bInRange = true;
}

Asura_PFX_Source::~Asura_PFX_Source()
{
    if (m_pxLighting)
        delete m_pxLighting;
    RemoveAllParticles();
    delete[] m_pxParticles;
}

void Asura_PFX_Source::Update(bool bVisible)
{
    if (!m_pxTemplate || !m_pxParticleTemplate || m_pxTemplate->m_fDuration == 0.0f)
        return;

    bool bFirstUpdate = m_fAge == 0.0f;
    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    if (m_pxTemplate->m_bUseTimeScale)
        fTimeSlice *= m_pxTemplate->m_fTimeScale;

    m_fAge += fTimeSlice / m_pxTemplate->m_fDuration;

    // The source itself moves and falls.
    if (m_pxTemplate->m_bUseSourceDynamics) {
        Asura_Dynamics_System::MoveParticle(m_xPosition, m_xVelocity, m_pxTemplate->m_fSourceBounce);
        m_xVelocity.y += fTimeSlice * Asura_Dynamics_System::GetGravity();
    }

    unsigned int uInitialNumParticles = m_uNumParticles;

    // Ranged source: releases only while an active camera is within range, after the range delay.
    if (m_pxTemplate->m_bUseRange) {
        bool bInRange = false;
        for (int iCamera = 0; iCamera < Asura_Camera::GetNumberOfCameras(); iCamera++) {
            Asura_Camera::SetCameraIndex(iCamera);
            if (Asura_Camera::s_pxCurrentCamera->m_bIsActive) {
                float fDistance = (Asura_Camera::s_pxCurrentCamera->Position - m_xPosition).Magnitude();
                if (fDistance > m_pxTemplate->m_fRangeMin && fDistance < m_pxTemplate->m_fRangeMax) {
                    bInRange = true;
                    break;
                }
            }
        }

        if (bInRange)
            m_fRangeTimer += Asura_Timers::GetGameTimeSlice();
        else
            m_fRangeTimer -= Asura_Timers::GetGameTimeSlice();

        if (m_bInRange) {
            if (m_fRangeTimer <= 0.0f)
                m_bInRange = false;
        } else if (m_fRangeTimer > m_pxTemplate->m_fRangeDelayTime) {
            m_bInRange = true;
        }

        m_fRangeTimer = Asura_Maths::ClampToRange(m_fRangeTimer, 0.0f, m_pxTemplate->m_fRangeDelayTime);
    }

    // Age the particles; expired ones loop or are removed.
    if (m_uNumParticles) {
        if (m_pxParticleTemplate->m_bRandomLifetime) {
            unsigned int uParticle = 0;
            while (uParticle < m_uNumParticles) {
                m_pxParticles[uParticle].m_fAge +=
                    fTimeSlice / m_pxParticleTemplate->GetLifetimeFromSeed(m_pxParticles[uParticle].m_fSeed);

                if (m_pxParticles[uParticle].m_fAge > 1.0f) {
                    if (m_pxParticleTemplate->m_bLooped) {
                        m_pxParticles[uParticle].m_fAge = 0.0f;
                        uParticle++;
                        continue;
                    }

                    RemoveParticle(uParticle);
                    continue;
                }

                uParticle++;
            }
        } else {
            float fAgeIncrement = fTimeSlice / m_pxParticleTemplate->m_fMinLifetime;
            unsigned int uParticle = 0;
            while (uParticle < m_uNumParticles) {
                m_pxParticles[uParticle].m_fAge += fAgeIncrement;

                if (m_pxParticles[uParticle].m_fAge > 1.0f) {
                    if (m_pxParticleTemplate->m_bLooped && m_pxEffect->m_eState != ASURA_PFX_EFFECT_STOPPING) {
                        m_pxParticles[uParticle].m_fAge = 0.0f;
                        uParticle++;
                        continue;
                    }

                    RemoveParticle(uParticle);
                    continue;
                }

                uParticle++;
            }
        }
    }

    // Particles to update this frame; the ones released now are already in place.
    unsigned int uNumParticles = m_uNumParticles;

    // Release new particles: a burst all at once on the first update, otherwise at the template's rate.
    if (m_fAge < 1.0f && bVisible && m_pxParticleTemplate && m_bInRange) {
        if (m_pxTemplate->m_bBurst) {
            if (bFirstUpdate) {
                for (unsigned int uParticle = uNumParticles; uParticle < m_pxTemplate->m_uMaxParticles; uParticle++)
                    CreateParticle(fTimeSlice);
            }
        } else {
            float fReleaseRate = m_pxTemplate->m_xReleaseRate.GetValueAtTime_Discrete(m_fAge) *
                                 m_pxEffect->GetReleaseRateScale();
            if (fReleaseRate > 0.0f) {
                m_fParticleReleaseCounter += fReleaseRate * fTimeSlice;
                float fTimeBetweenParticles = 1.0f / fReleaseRate;
                while (m_fParticleReleaseCounter >= 1.0f) {
                    m_fParticleReleaseCounter -= 1.0f;
                    float fTimer = m_fParticleReleaseCounter * fTimeBetweenParticles;
                    CreateParticle(fTimer);
                }
            }
        }
    }

    if (m_pxParticleTemplate->m_bUseLighting && m_uNumParticles && bVisible && m_pxLighting)
        m_pxLighting->UpdateLighting(m_pxParticleTemplate, m_xPosition);

    if (bVisible && m_uNumParticles)
        m_pxEffect->UpdateParticles(m_pxParticles, uNumParticles, m_pxTemplate, m_pxParticleTemplate);

    // A source that has lost every particle frees its storage.
    if (m_pxParticles && !m_uNumParticles && !uInitialNumParticles) {
        delete[] m_pxParticles;
        m_pxParticles = 0;
    }
}

void Asura_PFX_Source::Render(bool bDontQueue)
{
    if (!m_pxTemplate || !m_pxParticleTemplate)
        return;

    if (!m_uNumParticles)
        return;

    if (IsHeatHazeSource()) {
        if (Asura_PFX_System::AddHeatHazeSource(this))
            return;
    }

    if (bDontQueue || m_pxParticleTemplate->m_eTranslucency == ASURA_TRANSLUCENCY_SPECIAL_HEATHAZE) {
        m_pxEffect->RenderParticles(m_pxParticles, m_uNumParticles, m_pxParticleTemplate,
                                    m_pxLighting ? m_pxLighting->GetLighting() : Asura_RGBA(1.0f, 1.0f, 1.0f, 1.0f),
                                    0);
    } else {
        Asura_PFX_System::QueueParticles(m_pxParticleTemplate, m_pxParticles, m_uNumParticles,
                                         m_pxLighting ? m_pxLighting->GetLighting()
                                                      : Asura_RGBA(1.0f, 1.0f, 1.0f, 1.0f),
                                         m_pxEffect, 0);
    }
}

void Asura_PFX_Source::Stop(bool bInstantly)
{
    if (m_pxTemplate && m_pxTemplate->m_bStopInstantly)
        bInstantly = true;

    if (bInstantly)
        RemoveAllParticles();
}

#pragma opt_lifetimes off
void Asura_PFX_Source::CreateParticle(float fReleaseTimer)
{
    if (m_pxEffect->GetState() != ASURA_PFX_EFFECT_RUNNING)
        return;

    float fProbability = m_pxTemplate->m_xReleaseRand.GetValueAtTime_Discrete(m_fAge);
    if (Asura_Random::GetSharedGenerator()->GetFloat() > fProbability)
        return;

    if (m_uNumParticles >= m_pxTemplate->m_uMaxParticles)
        return;

    float fTimeSlice = Asura_Timers::GetGameTimeSlice();
    if (m_pxTemplate->m_bUseTimeScale)
        fTimeSlice *= m_pxTemplate->m_fTimeScale;

    Asura_Vector_3 xEffectVelocity =
        fTimeSlice <= 0.0f ? Asura_Vector_3(0.0f, 0.0f, 0.0f) : m_pxEffect->GetDelta() * (1.0f / fTimeSlice);

    // A source can spawn its particles at random particles of another source.
    const Asura_PFX_Particle *pxPrevParticle = 0;
    if (m_pxTemplate->m_iSpawnSourceIndex != -1) {
        Asura_PFX_Source *pxSource = m_pxEffect->GetSource(m_pxTemplate->m_iSpawnSourceIndex);
        if (pxSource) {
            pxPrevParticle = pxSource->GetRandomParticle();
            if (!pxPrevParticle)
                return;
        }
    }

    float fSourceAge = Asura_Maths::ClampToRange(m_fAge - fReleaseTimer / m_pxTemplate->m_fDuration, 0.0f, 1.0f);

    if (!m_pxParticles)
        m_pxParticles = new Asura_PFX_Particle[m_pxTemplate->m_uMaxParticles];

    Asura_PFX_Particle *pxParticle = &m_pxParticles[m_uNumParticles];
    m_uNumParticles++;

    if (pxPrevParticle)
        pxParticle->m_xPosition = pxPrevParticle->m_xPosition - pxPrevParticle->m_xVelocity * fReleaseTimer;
    else
        pxParticle->m_xPosition = m_xPosition;

    if (m_pxTemplate->m_bUseSourceDynamics)
        pxParticle->m_xPosition -= m_xVelocity * fReleaseTimer;

    if (!m_pxTemplate->m_bMovePclesWithSource)
        pxParticle->m_xPosition -= xEffectVelocity * fReleaseTimer;

    if (m_xVolume.m_bUseOrientation)
        pxParticle->m_xPosition += m_xVolume.GeneratePointInVolume(Asura_Random::GetSharedGenerator()) * m_xDirection;
    else
        pxParticle->m_xPosition += m_xVolume.GeneratePointInVolume(Asura_Random::GetSharedGenerator());

    float fSpeed = m_pxTemplate->m_xSpeed.GetValueAtTime_Discrete(fSourceAge);
    Asura_Vector_3 xTemplateAngle = m_pxTemplate->m_xAngle.GetValueAtTime_Discrete(fSourceAge);
    float fSpeedSpread = m_pxTemplate->m_xSpeedSpread.GetValueAtTime_Discrete(fSourceAge);
    Asura_Vector_3 xAngleSpread = m_pxTemplate->m_xAngleSpread.GetValueAtTime_Discrete(fSourceAge);

    Asura_Vector_3 xVelocity(0.0f, 0.0f, fSpeed * (1.0f - fSpeedSpread * Asura_Random::GetSharedGenerator()->GetFloat()));

    if (m_pxTemplate->m_bUseSpeedScale)
        xVelocity *= m_pxEffect->GetSpeedScale();

    Asura_Euler_3 xEuler(xTemplateAngle.x * 3.14159265f +
                             xAngleSpread.x * Asura_Random::GetSharedGenerator()->GetFloat(-3.14159265f, 3.14159265f),
                         xTemplateAngle.y * 3.14159265f +
                             xAngleSpread.y * Asura_Random::GetSharedGenerator()->GetFloat(-3.14159265f, 3.14159265f),
                         0.0f);
    Asura_Quat xPitchYawQuat(xEuler);
    Asura_Euler_3 xRollEuler(0.0f, 0.0f,
                             xTemplateAngle.z * 3.14159265f +
                                 xAngleSpread.z * Asura_Random::GetSharedGenerator()->GetFloat(-3.14159265f, 3.14159265f));
    Asura_Quat xRollQuat(xRollEuler);
    Asura_Quat xQuat = xRollQuat * xPitchYawQuat;
    xQuat.RotateVector(xVelocity, xVelocity);

    pxParticle->m_xVelocity = xVelocity * m_xDirection;

    if (m_pxTemplate->m_bInheritVelocity)
        pxParticle->m_xVelocity += xEffectVelocity * m_pxTemplate->m_fVelocityInheritance;

    if (!m_pxParticleTemplate)
        return;

    pxParticle->m_fSeed = Asura_Random::GetSharedGenerator()->GetFloat();
    pxParticle->m_fAge =
        Asura_Maths::Min(1.0f, fReleaseTimer / m_pxParticleTemplate->GetLifetimeFromSeed(pxParticle->m_fSeed));

    pxParticle->m_xPosition += pxParticle->m_xVelocity * fReleaseTimer;

    // Particles released earlier in the frame have already fallen.
    if (m_pxTemplate->m_bDirectionalGravity)
        pxParticle->m_xPosition += m_pxTemplate->m_xGravityVector * (0.5f * fReleaseTimer * fReleaseTimer);
}

#pragma opt_lifetimes reset

void Asura_PFX_Source::ExpandBoundingBox(Asura_Bounding_Box &xOutputBB) const
{
    if (!m_pxTemplate || !m_pxParticleTemplate)
        return;

    // The volume particles are released from.
    Asura_Bounding_Box xSourceBB;
    switch (m_xVolume.m_eType) {
    case Asura_Volume_Point:
        xSourceBB.Zero();
        break;
    case Asura_Volume_Cuboid:
        xSourceBB = m_xVolume.m_xCuboidDesc.m_xBB;
        break;
    case Asura_Volume_Sphere:
        xSourceBB.MinX = -m_xVolume.m_xSphereDesc.m_fRadius;
        xSourceBB.MinY = -m_xVolume.m_xSphereDesc.m_fRadius;
        xSourceBB.MinZ = -m_xVolume.m_xSphereDesc.m_fRadius;
        xSourceBB.MaxX = m_xVolume.m_xSphereDesc.m_fRadius;
        xSourceBB.MaxY = m_xVolume.m_xSphereDesc.m_fRadius;
        xSourceBB.MaxZ = m_xVolume.m_xSphereDesc.m_fRadius;
        break;
    case Asura_Volume_Spheroid:
        xSourceBB.MinX = -m_xVolume.m_xSpheroidDesc.m_fExtentX;
        xSourceBB.MinY = -m_xVolume.m_xSpheroidDesc.m_fExtentY;
        xSourceBB.MinZ = -m_xVolume.m_xSpheroidDesc.m_fExtentZ;
        xSourceBB.MaxX = m_xVolume.m_xSpheroidDesc.m_fExtentX;
        xSourceBB.MaxY = m_xVolume.m_xSpheroidDesc.m_fExtentY;
        xSourceBB.MaxZ = m_xVolume.m_xSpheroidDesc.m_fExtentZ;
        break;
    default:
        xSourceBB.Zero();
        break;
    }

    if (m_xVolume.m_bUseOrientation) {
        if (m_xVolume.m_eType == Asura_Volume_Spheroid || m_xVolume.m_eType == Asura_Volume_Cuboid)
            xSourceBB.FromOBB(xSourceBB, m_xDirection, false);
    }

    xSourceBB.Displace(m_xPosition);

    // How far the particles can travel in their lifetime, within the cone of their angles.
    Asura_Bounding_Box xTravelBB;

    float fMaxSpeed = 0.0f;
    GetGraphMax(m_pxTemplate->m_xSpeed, fMaxSpeed);

    float fMaxSpread = 0.0f;
    GetGraphMax(m_pxTemplate->m_xAngleSpread, fMaxSpread, fMaxSpread);

    float fMaxAngle = 0.0f;
    GetGraphMax(m_pxTemplate->m_xAngle, fMaxAngle, fMaxAngle);

    fMaxAngle = Asura_Maths::Min(1.0f, fMaxAngle + fMaxSpread);

    float fMaxPcleLifetime = m_pxParticleTemplate->GetMaxLifetime();
    float fDistance = fMaxSpeed * fMaxPcleLifetime;

    xTravelBB.MaxZ = fDistance;

    if (fMaxAngle > 0.5f) {
        xTravelBB.MinZ = fDistance * cosf(3.14159265f * fMaxAngle);
        fMaxAngle = 0.5f;
    } else {
        xTravelBB.MinZ = 0.0f;
    }

    float fSideDistance = fDistance * sinf(3.14159265f * fMaxAngle);
    xTravelBB.MinX = -fSideDistance;
    xTravelBB.MinY = -fSideDistance;
    xTravelBB.MaxX = fSideDistance;
    xTravelBB.MaxY = fSideDistance;

    xTravelBB.FromOBB(xTravelBB, m_xDirection, false);

    xSourceBB.MaxX += xTravelBB.MaxX;
    xSourceBB.MinX += xTravelBB.MinX;
    xSourceBB.MaxY += xTravelBB.MaxY;
    xSourceBB.MinY += xTravelBB.MinY;
    xSourceBB.MaxZ += xTravelBB.MaxZ;
    xSourceBB.MinZ += xTravelBB.MinZ;

    // Gravity pulls the particles along the gravity vector, or towards the gravity position in any direction.
    if (m_pxTemplate->m_bDirectionalGravity || m_pxTemplate->m_bPointGravity) {
        float fMinGravity = 0.0f;
        float fMaxGravity = 0.0f;
        GetGraphMinAndMax(m_pxTemplate->m_xGravityStrength, fMinGravity, fMaxGravity);

        if (m_pxTemplate->m_bDirectionalGravity) {
            if (fMinGravity < 0.0f) {
                Asura_Vector_3 xTravel = m_pxTemplate->m_xGravityVector * fMinGravity *
                                         (0.5f * fMaxPcleLifetime * fMaxPcleLifetime);
                ApplyGravity(xSourceBB, xTravel);
            }
            if (fMaxGravity > 0.0f) {
                Asura_Vector_3 xTravel = m_pxTemplate->m_xGravityVector * fMaxGravity *
                                         (0.5f * fMaxPcleLifetime * fMaxPcleLifetime);
                ApplyGravity(xSourceBB, xTravel);
            }
        } else {
            float fTravel = 0.5f * fMaxPcleLifetime * fMaxPcleLifetime * Asura_Maths::Max(fMaxGravity, -fMinGravity);
            xSourceBB.MaxX += fTravel;
            xSourceBB.MinX -= fTravel;
            xSourceBB.MaxY += fTravel;
            xSourceBB.MinY -= fTravel;
            xSourceBB.MaxZ += fTravel;
            xSourceBB.MinZ -= fTravel;
        }
    }

    // A moving source carries its particles with it, and falls.
    if (m_pxTemplate->m_bUseSourceDynamics) {
        float fTravel = m_pxTemplate->m_fDuration * m_xVelocity.Magnitude();
        xSourceBB.MinX -= fTravel;
        xSourceBB.MaxX += fTravel;
        xSourceBB.MinY -= fTravel;
        xSourceBB.MaxY += fTravel;
        xSourceBB.MinZ -= fTravel;
        xSourceBB.MaxZ += fTravel;

        fTravel = m_pxTemplate->m_fDuration * (m_pxTemplate->m_fDuration * (0.5f * Asura_Dynamics_System::GetGravity()));
        xSourceBB.MaxY += fTravel;
    }

    // The particles' own size.
    float fMaxSize = 0.0f;
    GetGraphMax(m_pxParticleTemplate->m_xSize, fMaxSize);
    xSourceBB.MinX -= fMaxSize;
    xSourceBB.MaxX += fMaxSize;
    xSourceBB.MinY -= fMaxSize;
    xSourceBB.MaxY += fMaxSize;
    xSourceBB.MinZ -= fMaxSize;
    xSourceBB.MaxZ += fMaxSize;

    xOutputBB.Set(xSourceBB);
}

void Asura_PFX_Source::Generate(float fStart, float fDuration)
{
    float fReleaseRate = m_pxTemplate->m_xReleaseRate.GetValueAtTime_Discrete(m_fAge) * m_pxEffect->GetReleaseRateScale();
    float fTimeBetweenParticles = 1.0f / fReleaseRate;

    m_fParticleReleaseCounter = fReleaseRate * Asura_Maths::Min(m_pxParticleTemplate->GetMaxLifetime(), fDuration);

    while (m_fParticleReleaseCounter >= 1.0f) {
        m_fParticleReleaseCounter -= 1.0f;
        float fTimer = m_fParticleReleaseCounter * fTimeBetweenParticles;
        CreateParticle(fTimer + fStart);
    }
}
