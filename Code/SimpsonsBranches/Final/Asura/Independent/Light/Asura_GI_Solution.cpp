// Global-illumination solution. Static irradiance = inverse-distance weighted sum of the six nearest compressed
// samples, found in the samples' implicit k-d tree (node i's children are 2i and 2i + 1; split axis in the sample's
// flag word). Dynamic irradiance adds each active dynamic photon in range to the first-order bands.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GI_Solution.h"
#include "Asura_SphericalHarmonics.h"
#include "Asura_Photon.h"
#include "Asura_Corona_System.h"   // Asura_TrackingHandlePool

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_SphericalHarmonics_Order2_RGB Asura_GI_Solution::s_xSHForCurrentRender;
Asura_SphericalHarmonics_Order2_RGB Asura_GI_Solution::s_xStaticSHForCurrentRender;
Asura_GI_Solution_Handler Asura_GI_Solution::s_xHandler;

void Asura_GI_Solution::Initialise()
{
    s_xHandler.Initialise();
}

void Asura_GI_Solution::Shutdown()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GLOBAL_ILLUMATION);
    s_xHandler.Shutdown();
    Asura_ResourceAllocator::PopResource();
}

void Asura_GI_Solution::Reset()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GLOBAL_ILLUMATION);
    s_xHandler.ReleaseSamples();
    Asura_ResourceAllocator::PopResource();
}

// The search's explicit stack (32 entries).
static unsigned int g_auStack[32];

Asura_GI_Solution_Handler::~Asura_GI_Solution_Handler()
{
}

void Asura_GI_Solution_Handler::Reset()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GLOBAL_ILLUMATION);
    if (m_pxSamples) {
        delete[] m_pxSamples;
        m_pxSamples = 0;
    }
    m_pxSamples = 0;
    m_uNumberOfSamples = 0;
    Asura_ResourceAllocator::PopResource();
}

void Asura_GI_Solution_Handler::GetStaticIrradiance(Asura_SphericalHarmonics_Order2_RGB &xResult,
                                                    const Asura_Vector_3 &xPosition)
{
    xResult.Zero();
    Asura_GI_IrradianceSample **ppxProximalSamples = m_ppxProximalSamples;
    float *pfProximalSampleDistancesSquared = m_fProximalSampleDistancesSquared;
    if (!m_pxSamples || !m_uNumberOfSamples) {
        xResult.m_afRedCoefficients[2] = xResult.m_afGreenCoefficients[2] = xResult.m_afBlueCoefficients[2] = -1.0f;
        return;
    }
    float fMaxDistanceSquared = 0.0f;
    unsigned int uNumberOfProximalSamples = 0;
    unsigned int uFurthestSample = 0;
    unsigned int *puStack = g_auStack;
    *puStack++ = 0;
    unsigned int uIndex = 1;
    float fPositionX = xPosition.x;
    float fPositionY = xPosition.y;
    float fPositionZ = xPosition.z;
    for (;;) {
        Asura_GI_IrradianceSample &xSample = m_pxSamples[uIndex];
        unsigned int uAxis = xSample.m_uPlaneSplitFlag & 3;
        float fPlaneDist = (&xPosition.x)[uAxis] - xSample.m_afPosition[uAxis];
        unsigned int uLeftIndex = uIndex * 2;
        unsigned int uRightIndex = uLeftIndex;
        if (uLeftIndex < m_uNumberOfSamples - 1) {
            bool bPositive = fPlaneDist > 0.0f;
            if (bPositive)
                uRightIndex = uLeftIndex + 1;
            if (!bPositive)
                uLeftIndex = uLeftIndex + 1;
            if (uNumberOfProximalSamples < 6 || fPlaneDist * fPlaneDist < fMaxDistanceSquared)
                *puStack++ = uLeftIndex;
            *puStack++ = uRightIndex;
        }
        uIndex = *--puStack;
        if (!uIndex)
            break;
        float fDistX = xSample.m_afPosition[0] - fPositionX;
        float fDistY = xSample.m_afPosition[1] - fPositionY;
        float fDistZ = xSample.m_afPosition[2] - fPositionZ;
        float fDistanceSquared = fDistX * fDistX + fDistY * fDistY + fDistZ * fDistZ;
        if (uNumberOfProximalSamples < 6) {
            if (fDistanceSquared > fMaxDistanceSquared) {
                fMaxDistanceSquared = fDistanceSquared;
                uFurthestSample = uNumberOfProximalSamples;
            }
            ppxProximalSamples[uNumberOfProximalSamples] = &xSample;
            pfProximalSampleDistancesSquared[uNumberOfProximalSamples] = fDistanceSquared;
            uNumberOfProximalSamples++;
        } else if (fDistanceSquared < fMaxDistanceSquared) {
            ppxProximalSamples[uFurthestSample] = &xSample;
            pfProximalSampleDistancesSquared[uFurthestSample] = fDistanceSquared;
            uFurthestSample = 0;
            fMaxDistanceSquared = pfProximalSampleDistancesSquared[0];
            for (unsigned int uSample = 1; uSample < 6; uSample++) {
                if (fMaxDistanceSquared < pfProximalSampleDistancesSquared[uSample]) {
                    fMaxDistanceSquared = pfProximalSampleDistancesSquared[uSample];
                    uFurthestSample = uSample;
                }
            }
        }
    }
    if (uNumberOfProximalSamples) {
        float fTotal = 0.0f;
        for (unsigned int u = 0; u < uNumberOfProximalSamples; u++) {
            pfProximalSampleDistancesSquared[u] += 0.001f;
            float fScale = 1.0f / pfProximalSampleDistancesSquared[u];
            fTotal += fScale;
            Asura_SphericalHarmonics_Order2_RGB xSample;
            for (int v = 0; v < 12; v++) {
                xSample.m_afCoefficient[v] =
                    (float)ppxProximalSamples[u]->m_aucCompressedCoefficients[v] * m_afDecompressCoefficientScale[v];
                xSample.m_afCoefficient[v] += m_afDecompressCoefficientMinimum[v];
            }
            xResult.ScaledAdd(xSample, fScale);
        }
        xResult.Scale(1.0f / fTotal);
    }
}

// Reverse iterator over a tracking handle pool's used handles. Starts at the first used element of the first node that
// has one; done test; step moves to the next node's last handle.
template <class T> class Asura_TrackingHandlePool_ReverseIt {
public:
    Asura_TrackingHandlePool_ReverseIt(const Asura_TrackingHandlePool<T> *pxPool)
        : m_iIndex(0), m_pxNode(0), m_pxList(0), m_pxCurrent(0)
    {
        if (pxPool->m_pxHeadOfPoolList) {
            for (m_pxNode = pxPool->m_pxHeadOfPoolList; m_pxNode; m_pxNode = m_pxNode->m_pxNextNode) {
                m_pxList = m_pxNode->m_pxHandleList;
                m_iIndex = m_pxList->Position - 1;
                if (m_iIndex >= 0) {
                    m_pxCurrent = &m_pxNode->m_pxElementPool[m_pxList->List[m_iIndex]];
                    break;
                }
            }
        }
    }
    bool IsDone() const { return !m_pxNode || m_iIndex < 0; }
    void Next()
    {
        m_iIndex--;
        while (m_iIndex < 0) {
            m_pxNode = m_pxNode->m_pxNextNode;
            if (!m_pxNode)
                return;
            m_pxList = m_pxNode->m_pxHandleList;
            m_iIndex = m_pxList->Position - 1;
        }
        m_pxCurrent = &m_pxNode->m_pxElementPool[m_pxList->List[m_iIndex]];
    }
    T *GetCurrent() const { return m_pxCurrent; }

    int m_iIndex;
    Asura_TrackingHandlePool_Node<T> *m_pxNode;
    Asura_Tracking_Handle_List *m_pxList;
    T *m_pxCurrent;
};

void Asura_GI_Solution_Handler::GetDynamicIrradiance(Asura_SphericalHarmonics_Order2_RGB &xResult,
                                                     const Asura_Vector_3 &xPosition)
{
    xResult.Zero();
    for (Asura_TrackingHandlePool_ReverseIt<Asura_Photon> xIt(Asura_Photon_System::s_pxDynamicPhotonList); !xIt.IsDone();
         xIt.Next()) {
        Asura_Photon *pxPhoton = xIt.GetCurrent();
        float fRange = pxPhoton->m_fRange;
        if (fRange <= 0.0f || !pxPhoton->m_bActive)
            continue;
        {
            Asura_Vector_3 xDir = pxPhoton->m_xPosition - xPosition;
            float fMag = xDir.Normalise();
            if (fMag < fRange) {
                float fPhotonR = pxPhoton->m_fR;
                float fPhotonG = pxPhoton->m_fG;
                float fPhotonB = pxPhoton->m_fB;
                float fBrightness = 1.0f - fMag / fRange;
                float fR = fBrightness * fPhotonR;
                float fG = fBrightness * fPhotonG;
                float fB = fBrightness * fPhotonB;
                xResult.m_afRedCoefficients[0] += fR;
                xResult.m_afRedCoefficients[1] += fR * xDir.x;
                xResult.m_afRedCoefficients[2] += fR * xDir.y;
                xResult.m_afRedCoefficients[3] += fR * xDir.z;
                xResult.m_afGreenCoefficients[0] += fG;
                xResult.m_afGreenCoefficients[1] += fG * xDir.x;
                xResult.m_afGreenCoefficients[2] += fG * xDir.y;
                xResult.m_afGreenCoefficients[3] += fG * xDir.z;
                xResult.m_afBlueCoefficients[0] += fB;
                xResult.m_afBlueCoefficients[1] += fB * xDir.x;
                xResult.m_afBlueCoefficients[2] += fB * xDir.y;
                xResult.m_afBlueCoefficients[3] += fB * xDir.z;
            }
        }
    }
    xResult.m_afRedCoefficients[0] *= 0.23529412f;
    xResult.m_afRedCoefficients[1] *= 0.47058827f;
    xResult.m_afRedCoefficients[2] *= 0.47058827f;
    xResult.m_afRedCoefficients[3] *= 0.47058827f;
    xResult.m_afGreenCoefficients[0] *= 0.23529412f;
    xResult.m_afGreenCoefficients[1] *= 0.47058827f;
    xResult.m_afGreenCoefficients[2] *= 0.47058827f;
    xResult.m_afGreenCoefficients[3] *= 0.47058827f;
    xResult.m_afBlueCoefficients[0] *= 0.23529412f;
    xResult.m_afBlueCoefficients[1] *= 0.47058827f;
    xResult.m_afBlueCoefficients[2] *= 0.47058827f;
    xResult.m_afBlueCoefficients[3] *= 0.47058827f;
}
