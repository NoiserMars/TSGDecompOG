// Axis control mapping. Reported value eases toward the axis value: over the response time while its magnitude grows,
// over the decay time otherwise, at once when both are zero. Negative decay time means "same as the
// response time".
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Input.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_ControlMap.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ControlMapping_Axis::Asura_ControlMapping_Axis(const unsigned int uPositiveID, const unsigned int uNegativeID,
                                                     const float fScale, const float fResponseTime,
                                                     const float fDecayTime, const ASURA_CONTROLMAPPING_AXIS_MASK eSection)
    : Asura_ControlMapping(fScale), m_uPositiveID(uPositiveID), m_uNegativeID(uNegativeID), m_fValueToReport(0.0f),
      m_fResponseTime(fResponseTime), m_fDecayTime(fDecayTime), m_eSection(eSection)
{
    if (m_fDecayTime < 0.0f)
        m_fDecayTime = m_fResponseTime;
}

void Asura_ControlMapping_Axis::UpdateValues(bool bActive, float &fValue, float &fHUDValue)
{
    m_bEnabled = bActive;
    float fAxisValue = Asura_Input::GetAxisValue(m_pxOwner->m_uControllerIndex, m_uPositiveID, m_uNegativeID);
    if (m_fResponseTime == 0.0f && m_fDecayTime == 0.0f) {
        m_fValueToReport = fAxisValue;
    } else {
        float fTimeStep = Asura_Timers::GetFrameTime();
        float fTimeScale = 1.0f;
        if ((fAxisValue > 0.0f && fAxisValue - m_fValueToReport > 0.0f) ||
            (fAxisValue < 0.0f && fAxisValue - m_fValueToReport < 0.0f)) {
            if (m_fResponseTime > 0.0f)
                fTimeScale = Asura_Maths::Min(fTimeStep / m_fResponseTime, 1.0f);
        } else {
            if (m_fDecayTime > 0.0f)
                fTimeScale = Asura_Maths::Min(fTimeStep / m_fDecayTime, 1.0f);
        }
        m_fValueToReport = m_fValueToReport + fTimeScale * (fAxisValue - m_fValueToReport);
    }
    fValue = m_fValueToReport;
    fHUDValue = 0.0f;
}

void Asura_ControlMapping_Axis::ResetValue()
{
    m_bEnabled = false;
    m_fValueToReport = 0.0f;
}
