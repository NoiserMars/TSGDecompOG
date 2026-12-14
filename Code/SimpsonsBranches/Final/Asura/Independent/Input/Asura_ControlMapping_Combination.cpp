// Combination mapping. Value and HUD value are the product of its two mappings' values (zero unless both exist);
// resets and the owner are passed on to both.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ControlMap.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Takes ownership of the two mappings.
Asura_ControlMapping_Combination::Asura_ControlMapping_Combination(Asura_ControlMapping *pxFirstMapping,
                                                                   Asura_ControlMapping *pxSecondMapping, float fScale)
    : Asura_ControlMapping(fScale), m_pxControlMapping1(pxFirstMapping), m_pxControlMapping2(pxSecondMapping)
{
}

Asura_ControlMapping_Combination::~Asura_ControlMapping_Combination()
{
    delete m_pxControlMapping1;
    delete m_pxControlMapping2;
}

// Updates both mappings and reports the product of their values.
void Asura_ControlMapping_Combination::UpdateValues(bool bActive, float &fValue, float &fHUDValue)
{
    m_bEnabled = bActive;
    if (m_pxControlMapping1 && m_pxControlMapping2) {
        float afValues[2], afHUDValues[2];
        m_pxControlMapping1->UpdateValues(bActive, afValues[0], afHUDValues[0]);
        m_pxControlMapping2->UpdateValues(bActive, afValues[1], afHUDValues[1]);
        m_fValueToReport = afValues[0] * afValues[1];
    } else {
        m_fValueToReport = 0.0f;
    }
    fValue = m_fValueToReport;
    fHUDValue = m_fValueToReport;
}

void Asura_ControlMapping_Combination::ResetValue()
{
    if (m_pxControlMapping1)
        m_pxControlMapping1->ResetValue();
    if (m_pxControlMapping2)
        m_pxControlMapping2->ResetValue();
    m_bEnabled = false;
    m_fValueToReport = 0.0f;
}

void Asura_ControlMapping_Combination::SetOwner(Asura_ControlMap *pxOwner)
{
    m_pxOwner = pxOwner;
    if (m_pxControlMapping1)
        m_pxControlMapping1->SetOwner(pxOwner);
    if (m_pxControlMapping2)
        m_pxControlMapping2->SetOwner(pxOwner);
}
