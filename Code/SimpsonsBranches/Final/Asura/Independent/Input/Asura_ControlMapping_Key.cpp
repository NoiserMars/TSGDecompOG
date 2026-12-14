// Key control mapping: value on press, inverse on release; the debounced forms only on the frame the value crosses one
// half. Re-enables itself once released while its map is active.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Input.h"
#include "Asura_ControlMap.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ControlMapping_Key::Asura_ControlMapping_Key(const int iKeyID, const KeyHoldType eKeyHoldType, const float fScale)
    : Asura_ControlMapping(fScale), m_iKeyID(iKeyID), m_eKeyHoldType(eKeyHoldType), m_fOldValue(0.0f), m_fNewValue(0.0f)
{
}

void Asura_ControlMapping_Key::UpdateValues(bool bActive, float &rfValue, float &rfHUDValue)
{
    m_fOldValue = m_fNewValue;
    m_fNewValue = Asura_Input::GetKeyValue(m_pxOwner->m_uControllerIndex, m_iKeyID);
    float fValue = m_fNewValue;
    float fOldValue = m_fOldValue;
    switch (m_eKeyHoldType) {
    case ON_PRESS:
        break;
    case ON_RELEASE:
        fValue = 1.0f - fValue;
        break;
    case ON_DEBOUNCED_PRESS:
        if (fOldValue < 0.5f && fValue >= 0.5f)
            break;
        fValue = 0.0f;
        break;
    case ON_DEBOUNCED_RELEASE:
        if (fOldValue >= 0.5f && fValue < 0.5f) {
            fValue = 1.0f - fValue;
            break;
        }
        fValue = 0.0f;
        break;
    default:
        fValue = 0.0f;
        break;
    }
    rfValue = fValue;
    rfHUDValue = 0.0f;
    if (m_eKeyHoldType != ON_RELEASE) {
        if (bActive) {
            if (!m_bEnabled && rfValue == 0.0f)
                m_bEnabled = true;
        } else {
            m_bEnabled = false;
        }
    } else {
        m_bEnabled = bActive;
    }
}

void Asura_ControlMapping_Key::ResetValue()
{
    m_bEnabled = false;
    m_fNewValue = 0.0f;
    m_fOldValue = 0.0f;
}
