// Shape instance lighting solution: its position and the irradiance recalculated for it; the static part is stored
// for reuse.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Shape_Instance.h"
#include "Asura_SphericalHarmonics.h"
#include "Asura_GI_Solution.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// True when the position is within 0.1 of the lighting position, and the stored-irradiance path.
static inline bool IsNearLightingPosition(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xLightingPosition)
{
    return PSVECSquareDistance((const Vec *)&xPosition, (const Vec *)&xLightingPosition) < 0.1f * 0.1f;
}

static inline void UseStoredIrradiance(const Asura_Lighting_Solution *pxSolution)
{
    if (pxSolution->m_bStaticValid) {
        Asura_GI_Solution::s_xStaticSHForCurrentRender = *pxSolution->m_pxStoredStaticIrradiance;
        Asura_GI_Solution::s_xSHForCurrentRender = *pxSolution->m_pxStoredStaticIrradiance;
        if (pxSolution->m_bDynamicValid)
            Asura_GI_Solution::s_xSHForCurrentRender += *pxSolution->m_pxStoredDynamicIrradiance;
    } else if (pxSolution->m_bDynamicValid) {
        Asura_GI_Solution::s_xSHForCurrentRender = *pxSolution->m_pxStoredDynamicIrradiance;
    } else {
        Asura_GI_Solution::s_xSHForCurrentRender.Zero();
    }
}

Asura_Lighting_Solution::Asura_Lighting_Solution(bool bKeepStatic, bool bKeepDynamic)
{
    m_xLightingPosition.Zero();
    m_bKeepStatic = bKeepStatic;
    m_bKeepDynamic = bKeepDynamic;
    m_pxStoredStaticIrradiance = bKeepStatic ? new Asura_SphericalHarmonics_Order2_RGB : 0;
    m_pxStoredDynamicIrradiance = bKeepDynamic ? new Asura_SphericalHarmonics_Order2_RGB : 0;
    m_bStaticValid = false;
    m_bDynamicValid = false;
}

Asura_Lighting_Solution::~Asura_Lighting_Solution()
{
    delete m_pxStoredStaticIrradiance;
    delete m_pxStoredDynamicIrradiance;
}

void Asura_Lighting_Solution::SetPosition(const Asura_Vector_3 &xPosition)
{
    if (m_bStaticValid || m_bDynamicValid) {
        if (IsNearLightingPosition(xPosition, m_xLightingPosition))
            return;
        m_bStaticValid = false;
        m_bDynamicValid = false;
    }
    m_xLightingPosition = xPosition;
}

void Asura_Lighting_Solution::RecalculateLighting(const bool bIncludeStaticLight, const bool bIncludeDynamicLight)
{
    if (bIncludeStaticLight == m_bStaticValid && bIncludeDynamicLight == m_bDynamicValid) {
        UseStoredIrradiance(this);
    } else {
        Asura_GI_Solution::s_xSHForCurrentRender.Zero();
        if (bIncludeStaticLight) {
            if (m_bStaticValid) {
                Asura_GI_Solution::s_xSHForCurrentRender += *m_pxStoredStaticIrradiance;
            } else {
                Asura_SphericalHarmonics_Order2_RGB xTemp;
                Asura_GI_Solution::s_xHandler.GetStaticIrradiance(xTemp, m_xLightingPosition);
                if (m_bKeepStatic) {
                    *m_pxStoredStaticIrradiance = xTemp;
                    m_bStaticValid = true;
                }
                Asura_GI_Solution::s_xSHForCurrentRender += xTemp;
            }
        }
        if (bIncludeDynamicLight) {
            if (m_bDynamicValid) {
                Asura_GI_Solution::s_xSHForCurrentRender += *m_pxStoredDynamicIrradiance;
            } else {
                Asura_SphericalHarmonics_Order2_RGB xTemp;
                Asura_GI_Solution::s_xHandler.GetDynamicIrradiance(xTemp, m_xLightingPosition);
                if (m_bKeepDynamic) {
                    *m_pxStoredDynamicIrradiance = xTemp;
                    m_bDynamicValid = true;
                }
                Asura_GI_Solution::s_xSHForCurrentRender += xTemp;
            }
        }
    }
}
