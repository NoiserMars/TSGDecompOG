// Control map: one controller's control mappings. Each frame every mapping chain is combined into one value (largest
// positive and most negative scaled inputs) plus a HUD value clamped to -1..1.
extern "C" void *malloc(unsigned long);
extern "C" void free(void *);
#include "Asura_Platform_MemoryManagement.h"   // shared global allocators
#include "Asura_ControlMap.h"
#include "Asura_MemoryManagement_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline void Asura_ControlMapping::SetOwner(Asura_ControlMap *owner) { m_pxOwner = owner; }

Asura_ControlMap::Asura_ControlMap()
    : m_uControllerIndex(0), m_bActive(true), m_uNumberOfMappings(0),
      m_ppxMappings(0), m_pfScales(0), m_pfValues(0), m_pfHUDValues(0) {}

Asura_ControlMap::~Asura_ControlMap() { DeleteMappings(); }

void Asura_ControlMap::CreateMappings(unsigned uNumberOfMappings)
{
    if (!m_ppxMappings) {
        m_uNumberOfMappings = uNumberOfMappings;
        m_ppxMappings = new Asura_ControlMapping *[uNumberOfMappings];
        m_pfScales = new float[uNumberOfMappings];
        m_pfValues = new float[uNumberOfMappings];
        m_pfHUDValues = new float[uNumberOfMappings];
        for (unsigned u = 0; u < uNumberOfMappings; ++u) {
            m_ppxMappings[u] = 0;
            m_pfScales[u] = 1.0f;
            m_pfValues[u] = 0.0f;
            m_pfHUDValues[u] = 0.0f;
        }
    }
}

void Asura_ControlMap::DeleteMappings()
{
    if (m_ppxMappings)
        for (unsigned u = 0; u < m_uNumberOfMappings; ++u)
            delete m_ppxMappings[u];
    delete[] m_ppxMappings;
    delete[] m_pfScales;
    delete[] m_pfValues;
    delete[] m_pfHUDValues;
    m_uNumberOfMappings = 0;
    m_ppxMappings = 0;
    m_pfScales = 0;
    m_pfValues = 0;
    m_pfHUDValues = 0;
}

void Asura_ControlMap::AddAxisMapping(unsigned uMapping, unsigned uPositiveID,
    unsigned uNegativeID, float fScale, float fResponseTime, float fDecayTime,
    ASURA_CONTROLMAPPING_AXIS_MASK eSection)
{
    Asura_ControlMapping *pxMapping = new Asura_ControlMapping_Axis(
        uPositiveID, uNegativeID, fScale, fResponseTime, fDecayTime, eSection);
    AppendMapping(uMapping, pxMapping);
}
void Asura_ControlMap::AddKeyMapping(unsigned uMapping, int iKeyID,
    Asura_ControlMapping::KeyHoldType eHoldType, float fScale)
{
    Asura_ControlMapping *pxMapping = new Asura_ControlMapping_Key(iKeyID, eHoldType, fScale);
    AppendMapping(uMapping, pxMapping);
}
void Asura_ControlMap::AddHoldKeyMapping(unsigned uMapping, int iKeyID,
    float fMinDuration, float fScale, Asura_ControlMapping_HoldKey::RampType eRampType,
    Asura_ControlMapping::KeyHoldType eHoldType)
{
    Asura_ControlMapping *pxMapping = new Asura_ControlMapping_HoldKey(
        iKeyID, fMinDuration, fScale, eRampType, eHoldType);
    AppendMapping(uMapping, pxMapping);
}
void Asura_ControlMap::AddTapKeyMapping(unsigned uMapping, int iKeyID,
    float fMaxPressDuration, float fScale)
{
    Asura_ControlMapping *pxMapping = new Asura_ControlMapping_TapKey(iKeyID, fMaxPressDuration, fScale);
    AppendMapping(uMapping, pxMapping);
}
void Asura_ControlMap::AddCombinationMapping(unsigned uMapping, Asura_ControlMapping_Combination *pxMapping)
{
    AppendMapping(uMapping, pxMapping);
}
void Asura_ControlMap::DeleteMapping(unsigned uMapping)
{
    delete m_ppxMappings[uMapping];
    m_ppxMappings[uMapping] = 0;
}
void Asura_ControlMap::Activate() { if (!m_bActive) m_bActive = true; }

template <class T> inline T ControlMaximum(const T &a, const T &b) { return a > b ? a : b; }
template <class T> inline T ControlMinimum(const T &a, const T &b) { return a < b ? a : b; }
template <class T> inline T ControlClamp(const T &value, const T &low, const T &high)
{ return value < low ? low : value > high ? high : value; }

void Asura_ControlMap::Update()
{
    if (m_ppxMappings) {
        for (unsigned u = 0; u < m_uNumberOfMappings; ++u) {
            Asura_ControlMapping *pxMapping = m_ppxMappings[u];
            float fScale;
            float fMax = 0.0f, fMin = 0.0f, fHUDTotal = 0.0f;
            while (pxMapping) {
                float fValue, fHUDValue;
                fScale = pxMapping->m_fScale;
                pxMapping->UpdateValues(m_bActive, fValue, fHUDValue);
                if (pxMapping->m_bEnabled) {
                    float fTotal = fValue * fScale;
                    if (fTotal >= 0.0f) fMax = ControlMaximum(fMax, fTotal);
                    else fMin = ControlMinimum(fMin, fTotal);
                    fHUDTotal += fHUDValue * fScale;
                }
                pxMapping = pxMapping->m_pxNextMapping;
            }
            m_pfValues[u] = fMin + fMax;
            m_pfValues[u] *= m_pfScales[u];
            m_pfHUDValues[u] = ControlClamp(fHUDTotal, -1.0f, 1.0f);
        }
    }
}
void Asura_ControlMap::Deactivate() { if (m_bActive) m_bActive = false; }
float Asura_ControlMap::GetValue(unsigned uMapping) const
{
    if (uMapping < m_uNumberOfMappings) return m_pfValues[uMapping];
    return 0.0f;
}
void Asura_ControlMap::ResetValues()
{
    if (m_ppxMappings) {
        for (unsigned u = 0; u < m_uNumberOfMappings; ++u) {
            Asura_ControlMapping *pxMapping = m_ppxMappings[u];
            while (pxMapping) {
                pxMapping->ResetValue();
                pxMapping = pxMapping->m_pxNextMapping;
            }
            m_pfValues[u] = 0.0f;
            m_pfHUDValues[u] = 0.0f;
        }
    }
}
