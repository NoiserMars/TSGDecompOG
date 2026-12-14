// Tap-key control mapping. Counts presses shorter than the max press time, separated by releases shorter than the max
// release time. Once the count is reached reports one, on press or on release per its hold type (debounced forms only
// on the frame the tap completes).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Input.h"
#include "Asura_ControlMap.h"
#include "Asura_Timers.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ControlMapping_TapKey::Asura_ControlMapping_TapKey(const int iKeyID, const float fMaxPressDuration, const float fScale)
    : Asura_ControlMapping(fScale), m_iKeyID(iKeyID), m_uNumTaps(1), m_eHoldType(ON_DEBOUNCED_RELEASE),
      m_fMaxPressDuration(fMaxPressDuration), m_fMaxReleaseDuration(0.0f), m_eState(INACTIVE), m_fCurrentDuration(0.0f)
{
}

void Asura_ControlMapping_TapKey::UpdateValues(bool bActive, float &fValue, float &fHUDValue)
{
    float fTimeStep = Asura_Timers::GetFrameTime();
    float fKeyValue = Asura_Input::GetKeyValue(m_pxOwner->m_uControllerIndex, m_iKeyID);
    if (bActive) {
        if (!m_bEnabled) {
            switch (m_eHoldType) {
            case ON_PRESS:
            case ON_DEBOUNCED_PRESS:
                if (m_eState == INACTIVE)
                    m_bEnabled = true;
                break;
            case ON_RELEASE:
            case ON_DEBOUNCED_RELEASE:
                if (m_eState == RELEASING || m_eState == INACTIVE)
                    m_bEnabled = true;
                break;
            }
        }
    } else {
        m_bEnabled = false;
    }
    switch (m_eState) {
    case INACTIVE:
        if (fKeyValue > 0.5f) {
            m_eState = PRESSING;
            m_uCurrentNumTaps = 1;
            m_fCurrentDuration = fTimeStep;
            if (m_uCurrentNumTaps >= m_uNumTaps && (m_eHoldType == ON_PRESS || m_eHoldType == ON_DEBOUNCED_PRESS)) {
                fValue = 1.0f;
                fHUDValue = 0.0f;
            } else {
                fValue = 0.0f;
                fHUDValue = 0.0f;
            }
        } else {
            fValue = 0.0f;
            fHUDValue = 0.0f;
        }
        break;
    case PRESSING:
        if (fKeyValue > 0.5f) {
            m_fCurrentDuration += fTimeStep;
            if (m_uCurrentNumTaps >= m_uNumTaps && m_eHoldType == ON_PRESS) {
                fValue = 1.0f;
                fHUDValue = 0.0f;
            } else {
                fValue = 0.0f;
                fHUDValue = 0.0f;
            }
        } else if (m_fCurrentDuration <= m_fMaxPressDuration) {
            m_eState = RELEASING;
            m_fCurrentDuration = fTimeStep;
            if (m_uCurrentNumTaps >= m_uNumTaps && (m_eHoldType == ON_RELEASE || m_eHoldType == ON_DEBOUNCED_RELEASE)) {
                fValue = 1.0f;
                fHUDValue = 0.0f;
            } else {
                fValue = 0.0f;
                fHUDValue = 0.0f;
            }
        } else {
            m_eState = INACTIVE;
            fValue = 0.0f;
            fHUDValue = 0.0f;
        }
        break;
    case RELEASING:
        if (fKeyValue > 0.5f) {
            if (m_fCurrentDuration <= m_fMaxReleaseDuration && m_uCurrentNumTaps < m_uNumTaps) {
                m_eState = PRESSING;
                m_uCurrentNumTaps++;
                m_fCurrentDuration = fTimeStep;
            } else {
                m_eState = PRESSING;
                m_uCurrentNumTaps = 1;
                m_fCurrentDuration = fTimeStep;
            }
            if (m_uCurrentNumTaps >= m_uNumTaps && (m_eHoldType == ON_PRESS || m_eHoldType == ON_DEBOUNCED_PRESS)) {
                fValue = 1.0f;
                fHUDValue = 0.0f;
            } else {
                fValue = 0.0f;
                fHUDValue = 0.0f;
            }
        } else {
            m_fCurrentDuration += fTimeStep;
            if (m_uCurrentNumTaps >= m_uNumTaps && m_eHoldType == ON_RELEASE) {
                fValue = 1.0f;
                fHUDValue = 0.0f;
            } else {
                fValue = 0.0f;
                fHUDValue = 0.0f;
            }
        }
        break;
    default:
        fValue = 0.0f;
        fHUDValue = 0.0f;
        break;
    }
}

void Asura_ControlMapping_TapKey::ResetValue()
{
    m_bEnabled = false;
    m_uCurrentNumTaps = 0;
    m_fCurrentDuration = 0.0f;
    m_eState = INACTIVE;
}
