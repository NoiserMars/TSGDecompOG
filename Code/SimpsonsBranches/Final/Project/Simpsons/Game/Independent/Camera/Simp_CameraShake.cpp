// Camera shake. Amplitude decays linearly over the duration (held if duration is 0) and, with a max distance, by
// the camera's distance from the source (an entity's current pos, or a fixed point). The camera orientation is
// then rotated by sines about the three axes: 1x / 0.7x / 2.3x frequency, 1x / 0.3x / 0.5x amplitude.
#include "Asura_MemoryManagement_System.h"
#include "Simp_CameraShake.h"
#include "Asura_Timers.h"
#include "Asura_CombinedList.h"       // Asura_Entity_Renderable::FindEntity
#include "Asura_StreamValueViews.h"   // Asura_Euler_3::ToMatrix, Asura_Matrix_3x3
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Starts a shake that follows an entity (the source guid).
void Simp_CameraShake::Start(float fAmplitude, float fFrequency, float fDuration, unsigned int uSourceGuid, float fMaxDist)
{
    m_fAmplitude = m_fInitialAmplitude = fAmplitude;
    m_fFrequency = fFrequency;
    m_fPreviousLocalScaledTime = Asura_Timers::GetLocalScaledTime();
    m_fDuration = fDuration;
    m_uSourceGuid = uSourceGuid;
    m_fMaxDist = fMaxDist;
    m_xPosition.Zero();

    m_bActive = true;
}

// Starts a shake from a fixed point.
void Simp_CameraShake::Start(float fAmplitude, float fFrequency, float fDuration, const Asura_Vector_3 &xSourcePosition,
                             float fMaxDist)
{
    m_fAmplitude = m_fInitialAmplitude = fAmplitude;
    m_fFrequency = fFrequency;
    m_fPreviousLocalScaledTime = Asura_Timers::GetLocalScaledTime();
    m_fDuration = fDuration;
    m_uSourceGuid = ASURA_GUID_UNREGISTERED;
    m_fMaxDist = fMaxDist;
    m_xPosition = xSourcePosition;

    m_bActive = true;
}

// Decays the amplitude over the duration and with the camera's distance from the source.
void Simp_CameraShake::Update(const Asura_Vector_3 *pxCameraPos)
{
    if (!m_bActive)
        return;

    if (m_fDuration > 0.0f)
    {
        float fElapsedTime = Asura_Timers::GetLocalScaledTime() - m_fPreviousLocalScaledTime;

        m_fAmplitude = m_fInitialAmplitude * (1.0f - fElapsedTime / m_fDuration);

        if (fElapsedTime > m_fDuration)
        {
            m_bActive = false;
        }
    }
    else
    {
        m_fAmplitude = m_fInitialAmplitude;
    }

    if (m_fMaxDist > 0.0f)
    {
        if (m_uSourceGuid != ASURA_GUID_UNREGISTERED)
        {
            Asura_Entity_Renderable *pxRenderableEntity = Asura_Entity_Renderable::FindEntity(m_uSourceGuid);

            if (pxRenderableEntity)
            {
                m_xPosition = *pxRenderableEntity->GetCurrentPosition();
            }
        }

        float fDist = (m_xPosition - *pxCameraPos).Magnitude();
        m_fAmplitude *= 1.0f - fDist / m_fMaxDist;
    }

    if (m_fAmplitude < 0.0f)
    {
        m_fAmplitude = 0.0f;
    }
}

// Rotates the camera orientation by the three wobbles.
void Simp_CameraShake::Apply(Asura_Matrix_3x3 *pxOrientation)
{
    if (!m_bActive)
        return;

    float fElapsedTime = Asura_Timers::GetLocalScaledTime() - m_fPreviousLocalScaledTime;

    float fX = m_fAmplitude * sinf(m_fFrequency * fElapsedTime);
    float fY = m_fAmplitude * 0.3f * sinf(fElapsedTime * (m_fFrequency * 0.7f));
    float fZ = m_fAmplitude * 0.5f * sinf(fElapsedTime * (m_fFrequency * 2.3f));

    Asura_Matrix_3x3 xMatrix;
    Asura_Euler_3(fX, fY, fZ).ToMatrix(xMatrix);

    *pxOrientation = *pxOrientation * xMatrix;
}
