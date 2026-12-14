// Fog: distance fog colour, near / far planes and far-plane value, skybox blend, and the optional graph shaping the
// fog curve. Every change goes through to the platform.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Fog.h"
#include "Asura_Graph.h"
#include "Asura_RGBA_Packing.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Straight graph from the start value to the end value over the domain, sampled into the given number of samples.
template <class T>
inline Asura_Graph<T>::Asura_Graph(unsigned int uNumberOfDiscreteSamples, float fStartValue, float fEndValue,
                                   float fDomainMin, float fDomainMax)
    : m_pxGraphSourceData(0), m_uNumberOfDiscreteSamples(0), m_pxDiscreteSamples(0)
{
    Initialise(uNumberOfDiscreteSamples, fStartValue, fEndValue, fDomainMin, fDomainMax);
}

bool Asura_Fog::s_bFogIsEnabled;
Asura_RGBA Asura_Fog::s_xFogColour;
unsigned int Asura_Fog::s_uFogColourRGB;
float Asura_Fog::s_fFogNearPlane;
float Asura_Fog::s_fFogFarPlane;
float Asura_Fog::s_fFogValueAtFarPlane;
float Asura_Fog::s_fOneOverFogPlaneSeparation;
float Asura_Fog::s_fSkyboxFogBlendFactor;
bool Asura_Fog::s_bGraphFogEnabled;
Asura_Vector_2 Asura_Fog::s_xGraphFogExtraPoint(0.5f, 0.5f);
Asura_Graph<float> *Asura_Fog::s_pxGraphFogGraph;

void Asura_Fog::Initialise()
{
}

void Asura_Fog::Reset()
{
    if (s_pxGraphFogGraph) {
        delete s_pxGraphFogGraph;
        s_pxGraphFogGraph = 0;
    }
}

void Asura_Fog::Shutdown()
{
    if (s_pxGraphFogGraph) {
        delete s_pxGraphFogGraph;
        s_pxGraphFogGraph = 0;
    }
}

void Asura_Fog::EnableFog(bool bEnable)
{
    s_bFogIsEnabled = bEnable;
    Platform_UpdateForNewParameters();
}

// Colour kept without alpha, and packed for the platform.
void Asura_Fog::SetFogColour(const Asura_RGBA &xColour)
{
    s_xFogColour.Set(xColour.m_fR, xColour.m_fG, xColour.m_fB, 0.0f);
    s_uFogColourRGB = PackColour(s_xFogColour);
    Platform_UpdateForNewParameters();
}

// Reciprocal of the distance between the planes (1 when they meet).
inline void Asura_Fog::CalculateLerpConstant()
{
    float fSeparation = s_fFogFarPlane - s_fFogNearPlane;
    s_fOneOverFogPlaneSeparation = (fSeparation != 0.0f) ? 1.0f / fSeparation : 1.0f;
}

void Asura_Fog::SetFogNearPlane(float fNearPlane)
{
    s_fFogNearPlane = fNearPlane;
    CalculateLerpConstant();
    Platform_UpdateForNewParameters();
}

void Asura_Fog::SetFogFarPlane(float fFarPlane)
{
    s_fFogFarPlane = fFarPlane;
    CalculateLerpConstant();
    Platform_UpdateForNewParameters();
}

void Asura_Fog::SetFogValueAtFarPlane(float fValue)
{
    s_fFogValueAtFarPlane = fValue;
    Platform_UpdateForNewParameters();
}

// The blend is clamped to 0..1.
void Asura_Fog::SetSkyboxFogBlendFactor(float fFactor)
{
    if (fFactor > 1.0f) {
        fFactor = 1.0f;
    } else if (fFactor < 0.0f) {
        fFactor = 0.0f;
    }
    s_fSkyboxFogBlendFactor = fFactor;
    Platform_UpdateForNewParameters();
}

// Graph fog on: builds the graph (none at the near plane, the far-plane value at the far plane, plus the extra point).
// Off: frees it.
void Asura_Fog::EnableGraphFog(bool bEnable)
{
    s_bGraphFogEnabled = bEnable;
    if (bEnable != (s_pxGraphFogGraph != 0)) {
        if (s_pxGraphFogGraph) {
            delete s_pxGraphFogGraph;
            s_pxGraphFogGraph = 0;
        }
        if (s_bGraphFogEnabled) {
            Asura_Graph<float> *pxGraph = new Asura_Graph<float>(2, 0.0f, s_fFogValueAtFarPlane, 0.0f, 1.0f);
            s_pxGraphFogGraph = pxGraph;
            pxGraph->AddPointInternal(s_xGraphFogExtraPoint.y, s_xGraphFogExtraPoint.x);
            pxGraph->ReCalculateEndPoints();
        }
    }
    Platform_UpdateForNewParameters();
}

// Moves the extra point; rebuilds the graph if graph fog is on.
void Asura_Fog::SetGraphFogPoint(const Asura_Vector_2 &xGraphPoint)
{
    s_xGraphFogExtraPoint = xGraphPoint;
    if (s_pxGraphFogGraph) {
        delete s_pxGraphFogGraph;
        Asura_Graph<float> *pxGraph = new Asura_Graph<float>(2, 0.0f, s_fFogValueAtFarPlane, 0.0f, 1.0f);
        s_pxGraphFogGraph = pxGraph;
        pxGraph->AddPointInternal(s_xGraphFogExtraPoint.y, s_xGraphFogExtraPoint.x);
        pxGraph->ReCalculateEndPoints();
    }
    Platform_UpdateForNewParameters();
}
