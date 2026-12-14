// Shard effect, a set of triangular shards. Update: integrate vertices -> hold edges near rest length -> damp
// vertices that hit something -> stop shards that have come to rest -> gravity -> regrow the bounding box -> retire
// expired shards (the effect fades out over its alpha-out time).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Timers.h"
#include "Asura_Camera.h"
#include "Asura_Shard_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Never called; the game creates no shard effects.
Asura_Shard_Effect::Asura_Shard_Effect()
{
    m_fTimeSinceLastUpdate = 0.0f;
    m_xBB.Reset();
}

Asura_Shard_Effect::~Asura_Shard_Effect()
{
    for (int i = 0; i < m_iNumberOfActiveShards; ++i)
        Asura_Shard_System::DeallocateShard(m_apxShards[i]);
}

void Asura_Shard_Effect::Render()
{
    Asura_Vector_3 xBSCentre = m_xBB.CalculateCentre();
    float fBSRadius = m_xBB.CalculateRadius();

    unsigned int uCamVisFlags = 0;
    for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); ++i) {
        Asura_Camera::SetCameraIndex(i);
        if (Asura_Camera::IsCameraActive()) {
            if (Asura_Camera::IsSphereInFrustum(xBSCentre, fBSRadius))
                uCamVisFlags |= 1 << i;
        }
    }

    if (uCamVisFlags)
        Platform_Render(uCamVisFlags);
}

void Asura_Shard_Effect::Update()
{
    m_fTimeSinceLastUpdate += Asura_Timers::GetGameTimeSlice();
    if (m_fTimeSinceLastUpdate < 0.04f * Asura_Timers::GetGameTimeScale())
        return;

    float fTimeslice = m_fTimeSinceLastUpdate;
    if (fTimeslice == 0.0f)
        return;

    m_fTimeSinceLastUpdate = 0.0f;

    float fInvTimeslice = 1.0f / fTimeslice;

    m_xBB.Reset();
    for (int i = 0; i < m_iNumberOfActiveShards;) {
        if (m_apxShards[i]->m_fTimeToStayStill <= 0.0f) {
            Asura_Vector_3 axOldPosition[3];
            bool abCollided[3];
            for (int v = 0; v < 3; ++v) {
                axOldPosition[v] = m_apxShards[i]->m_axVertices[v];
                abCollided[v] = !m_apxShards[i]->m_axVertices[v].ApproximatelyEquals(
                                    axOldPosition[v] + m_apxShards[i]->m_axVelocities[v] * fTimeslice, 1.0e-6f);
            }

            int iRecursions;
            for (int v = 0; v < 3; ++v) {
                int iOtherVertex = v + 1;
                if (iOtherVertex == 3)
                    iOtherVertex = 0;
                Asura_Vector_3 xDiff = m_apxShards[i]->m_axVertices[iOtherVertex] - m_apxShards[i]->m_axVertices[v];
                Asura_Vector_3 xCentrePos = m_apxShards[i]->m_axVertices[v] + xDiff * 0.5f;
                xDiff.Normalise();
                // NOTE: the two required velocities are computed but never used, as in the original.
                Asura_Vector_3 xRequiredVelocityToGetToPosition =
                    (xCentrePos - xDiff * m_apxShards[i]->m_afEdgeLengths[v] * 0.5f - m_apxShards[i]->m_axVertices[v]) *
                    fInvTimeslice;
                Asura_Vector_3 xRequiredVelocityToGetToPosition2 =
                    (xCentrePos + xDiff * m_apxShards[i]->m_afEdgeLengths[v] * 0.5f -
                     m_apxShards[i]->m_axVertices[iOtherVertex]) *
                    fInvTimeslice;
            }

            for (int v = 0; v < 3; ++v) {
                if (!abCollided[v]) {
                    float fMag = m_apxShards[i]->m_axVelocities[v].Magnitude();
                    fMag *= 1.0f - 0.025f * fTimeslice;
                    m_apxShards[i]->m_axVelocities[v] = m_apxShards[i]->m_axVertices[v] - axOldPosition[v];
                    m_apxShards[i]->m_axVelocities[v].Normalise();
                    m_apxShards[i]->m_axVelocities[v] *= fMag;
                } else {
                    m_apxShards[i]->m_axVelocities[v].x *= 0.5f;
                    m_apxShards[i]->m_axVelocities[v].z *= 0.5f;
                }
            }

            for (int v = 0; v < 3; ++v) {
                int iOtherVertex = v + 1;
                if (iOtherVertex == 3)
                    iOtherVertex = 0;
                Asura_Vector_3 xVelocityDiff =
                    m_apxShards[i]->m_axVelocities[iOtherVertex] - m_apxShards[i]->m_axVelocities[v];
                if (xVelocityDiff.Magnitude() > 10.0f) {
                    m_apxShards[i]->m_axVelocities[v] += xVelocityDiff * 0.25f;
                    m_apxShards[i]->m_axVelocities[iOtherVertex] -= xVelocityDiff * 0.25f;
                }
            }

            float fTotalVelocity = 0.0f;
            unsigned int uCollisionCount = 0;
            for (int v = 0; v < 3; ++v) {
                if (abCollided[v] && uCollisionCount < 2) {
                    fTotalVelocity += m_apxShards[i]->m_axVelocities[v] * m_apxShards[i]->m_axVelocities[v];
                    ++uCollisionCount;
                }
            }
            if (uCollisionCount >= 2 && fTotalVelocity < 0.75f)
                m_apxShards[i]->m_fTimeToStayStill = m_apxShards[i]->m_fLifeTimeRemaining;

            m_apxShards[i]->m_axVelocities[0].y += 13.0f * fTimeslice;
            m_apxShards[i]->m_axVelocities[1].y += 13.0f * fTimeslice;
            m_apxShards[i]->m_axVelocities[2].y += 13.0f * fTimeslice;
        }

        for (int v = 0; v < 3; ++v)
            m_xBB.Set(m_apxShards[i]->m_axVertices[v]);

        m_apxShards[i]->m_fLifeTimeRemaining -= fTimeslice;
        m_apxShards[i]->m_fTimeToStayStill -= fTimeslice;

        if (m_apxShards[i]->m_fLifeTimeRemaining <= 0.0f) {
            Asura_Shard_System::DeallocateShard(m_apxShards[i]);
            m_apxShards[i] = m_apxShards[--m_iNumberOfActiveShards];
        } else {
            ++i;
        }
    }

    if (m_iNumberOfActiveShards == 0) {
        m_uFlags |= 1;
        return;
    }

    if (m_apxShards[0]->m_fLifeTimeRemaining < m_fAlphaOutTime)
        m_fAlpha = (m_fAlphaOutTime - m_apxShards[0]->m_fLifeTimeRemaining) / m_fAlphaOutTime;
}
