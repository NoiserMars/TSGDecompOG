#ifndef ASURA_GI_SOLUTION_H
#define ASURA_GI_SOLUTION_H

// Global illumination: the level's irradiance samples, used to light objects by position.
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"

class Asura_Vector_3;
class Asura_SphericalHarmonics_Order2_RGB;

// Irradiance sample: position (its words can also hold a plane-split flag) and compressed spherical-harmonic coeffs.
class Asura_GI_IrradianceSample {
public:
    union {
        float m_afPosition[3]; // 0x00
        struct {
            unsigned int m_uDummyValueX;
            unsigned int m_uPlaneSplitFlag;
            unsigned int m_uDummyValueZ;
        };
    };
    unsigned char m_aucCompressedCoefficients[12]; // 0x0C
    // NOTE: the original has this empty ctor; the sample array is then allocated as an array with a count but with no
    // ctor or dtor call.
    Asura_GI_IrradianceSample() {}
};
typedef char AsuraGIIrradianceSampleSize[sizeof(Asura_GI_IrradianceSample) == 24 ? 1 : -1];

// Irradiance samples, the six nearest found by a search plus their distances, and the coefficient decompression
// ranges.
class Asura_GI_Solution_Handler {
public:
    ~Asura_GI_Solution_Handler();
    void Reset();
    void Initialise()
    {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GLOBAL_ILLUMATION);
        m_uNumberOfSamples = 0;
        m_pxSamples = 0;
        m_ppxProximalSamples = (Asura_GI_IrradianceSample **)malloc(6 * sizeof(Asura_GI_IrradianceSample *));
        m_fProximalSampleDistancesSquared = (float *)malloc(6 * sizeof(float));
        Asura_ResourceAllocator::PopResource();
    }
    void ReleaseSamples()
    {
        if (m_pxSamples) {
            delete[] m_pxSamples;
            m_pxSamples = 0;
        }
        m_uNumberOfSamples = 0;
        m_pxSamples = 0;
    }
    void Shutdown()
    {
        if (m_fProximalSampleDistancesSquared) {
            free(m_fProximalSampleDistancesSquared);
            m_fProximalSampleDistancesSquared = 0;
        }
        if (m_ppxProximalSamples) {
            free(m_ppxProximalSamples);
            m_ppxProximalSamples = 0;
        }
        ReleaseSamples();
    }
    void GetStaticIrradiance(Asura_SphericalHarmonics_Order2_RGB &xResult, const Asura_Vector_3 &xPosition);
    void GetDynamicIrradiance(Asura_SphericalHarmonics_Order2_RGB &xResult, const Asura_Vector_3 &xPosition);

    unsigned int m_uNumberOfSamples;        // 0x00
    Asura_GI_IrradianceSample *m_pxSamples; // 0x04
private:
    Asura_GI_IrradianceSample **m_ppxProximalSamples; // 0x08
    float *m_fProximalSampleDistancesSquared;         // 0x0C
public:
    float m_afDecompressCoefficientMinimum[12]; // 0x10
    float m_afDecompressCoefficientScale[12];   // 0x40
};
typedef char AsuraGISolutionHandlerSize[sizeof(Asura_GI_Solution_Handler) == 112 ? 1 : -1];

// Static global-illumination service, its one handler, and the current render's lighting.
class Asura_GI_Solution {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();

    static Asura_SphericalHarmonics_Order2_RGB s_xSHForCurrentRender;
    static Asura_SphericalHarmonics_Order2_RGB s_xStaticSHForCurrentRender;
    static Asura_GI_Solution_Handler s_xHandler;
};

#endif
