// GI solution chunk: samples plus their twelve decompression minima and scales. Versions above 3 refused; version 3
// adds a light-set word, read and unused. Samples are allocated under the global-illumination resource and read as
// one block.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_GI_Solution.h"
#include "Asura_FileAccess.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_GI_Solution.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_GI_Solution::Process(int hFile) const
{
    if (Version > 3)
        return false;
    if (!m_uNumberOfSamples)
        return false;
    unsigned int uLightSet = 0;
    if (Version > 2)
        Asura_FileAccess::ReadData(hFile, &uLightSet, 4, false);
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_GLOBAL_ILLUMATION);
    if (Asura_GI_Solution::s_xHandler.m_pxSamples)
        Asura_GI_Solution::s_xHandler.Reset();
    Asura_GI_Solution::s_xHandler.m_uNumberOfSamples = m_uNumberOfSamples;
    for (unsigned int u = 0; u < 12; u++) {
        Asura_GI_Solution::s_xHandler.m_afDecompressCoefficientMinimum[u] = m_afDecompressCoefficientMinimum[u];
        Asura_GI_Solution::s_xHandler.m_afDecompressCoefficientScale[u] = m_afDecompressCoefficientScale[u];
    }
    if (m_uNumberOfSamples == 0)
        Asura_GI_Solution::s_xHandler.m_pxSamples = 0;
    else
        Asura_GI_Solution::s_xHandler.m_pxSamples = new Asura_GI_IrradianceSample[m_uNumberOfSamples];
    if (!Asura_GI_Solution::s_xHandler.m_pxSamples) {
        Asura_ResourceAllocator::PopResource();
        return false;
    }
    Asura_FileAccess::ReadData(hFile, Asura_GI_Solution::s_xHandler.m_pxSamples,
                               m_uNumberOfSamples * sizeof(Asura_GI_IrradianceSample), false);
    Asura_ResourceAllocator::PopResource();
    return true;
}
