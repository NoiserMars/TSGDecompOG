// Hold-key control mapping. Nothing is reported until the key has been held for the minimum duration (ramping up to it
// per the ramp type); the hold type then decides when the value is reported: on press, on release, or only on the
// frame it changes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Input.h"
#include "Asura_ControlMap.h"
#include "Asura_Timers.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ControlMapping_HoldKey::Asura_ControlMapping_HoldKey(const int iKeyID, const float fMinDuration, const float fScale,
                                                           const RampType eRampType, const KeyHoldType eHoldType)
    : Asura_ControlMapping(fScale), m_iKeyID(iKeyID), m_fMinDuration(fMinDuration), m_fValueToReport(0.0f),
      m_eHoldType(eHoldType), m_eRampType(eRampType), m_fCurrentDuration(0.0f)
{
}

void Asura_ControlMapping_HoldKey::UpdateValues(bool bActive, float &fValue, float &fHUDValue)
{
    float fKeyValue = Asura_Input::GetKeyValue(m_pxOwner->m_uControllerIndex, m_iKeyID);
    float fOldValue = m_fValueToReport;
    if (fKeyValue > 0.0f) {
        m_fCurrentDuration += Asura_Timers::GetFrameTime();
        if (m_fCurrentDuration >= m_fMinDuration) {
            switch (m_eRampType) {
            case NO_RAMPING:
            case KEY_SCALED_LINEAR_RAMPING:
                m_fValueToReport = fKeyValue;
                break;
            case LINEAR_RAMPING:
                m_fValueToReport = 1.0f;
                break;
            default:
                m_fValueToReport = 0.0f;
                break;
            }
        } else {
            switch (m_eRampType) {
            case NO_RAMPING:
                m_fValueToReport = 0.0f;
                break;
            case LINEAR_RAMPING:
                m_fValueToReport = m_fCurrentDuration / m_fMinDuration;
                break;
            case KEY_SCALED_LINEAR_RAMPING:
                m_fValueToReport = fKeyValue * (m_fCurrentDuration / m_fMinDuration);
                break;
            default:
                m_fValueToReport = 0.0f;
                break;
            }
        }
    } else {
        m_fCurrentDuration = 0.0f;
        if (m_eHoldType != ON_DEBOUNCED_RELEASE)
            m_fValueToReport = 0.0f;
    }
    if (bActive) {
        if (!m_bEnabled && fKeyValue == 0.0f)
            m_bEnabled = true;
    } else {
        m_bEnabled = false;
    }
    switch (m_eHoldType) {
    case ON_PRESS:
        fValue = m_fValueToReport;
        fHUDValue = m_fValueToReport;
        break;
    case ON_DEBOUNCED_PRESS:
        if (fKeyValue > 0.0f && fOldValue > 0.0f)
            fValue = 0.0f;
        else
            fValue = m_fValueToReport;
        fHUDValue = fValue;
        break;
    case ON_RELEASE:
        if (fKeyValue > 0.0f) {
            fValue = 0.0f;
            fHUDValue = m_fValueToReport;
        } else {
            m_fValueToReport = 1.0f;
            fValue = m_fValueToReport;
            fHUDValue = m_fValueToReport;
        }
        break;
    case ON_DEBOUNCED_RELEASE:
        if (fKeyValue > 0.0f) {
            fValue = 0.0f;
            fHUDValue = m_fValueToReport;
        } else {
            fValue = m_fValueToReport;
            fHUDValue = m_fValueToReport;
            m_fValueToReport = 0.0f;
        }
        break;
    default:
        fValue = 0.0f;
        fHUDValue = m_fValueToReport;
        break;
    }
}

void Asura_ControlMapping_HoldKey::ResetValue()
{
    m_bEnabled = false;
    m_fValueToReport = 0.0f;
    m_fCurrentDuration = 0.0f;
}
