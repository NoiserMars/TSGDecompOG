#ifndef ASURA_MODULEREVERB_SYSTEM_H
#define ASURA_MODULEREVERB_SYSTEM_H

// Module reverb: per-module reverb type, and conversion of a level's module indices.
#include "Asura_ResourceAllocator.h"

class Asura_Vector_3;
// One module's reverb type.
class Asura_ModuleReverb {
public:
    int m_iReverbType;
};

// Default reverb plus every module's reverb, allocated under the module-reverb resource.
class Asura_ModuleReverb_Handler {
public:
    Asura_ModuleReverb_Handler() : m_iNumberOfModules(0), m_pxModuleReverbArray(0)
    {
        m_xDefaultReverb.m_iReverbType = 0;
    }
    // Resets the default reverb and frees the module array.
    void ClearModuleData()
    {
        m_xDefaultReverb.m_iReverbType = 0;
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE_REVERB);
        if (m_pxModuleReverbArray) {
            delete[] m_pxModuleReverbArray;
            m_pxModuleReverbArray = 0;
        }
        Asura_ResourceAllocator::PopResource();
        m_pxModuleReverbArray = 0;
        m_iNumberOfModules = 0;
    }
    ~Asura_ModuleReverb_Handler();
    void AllocateModuleData(int iNumberOfModules);
    void SetModuleReverbType(int iModule, int iReverbType);

    Asura_ModuleReverb m_xDefaultReverb;
    int m_iNumberOfModules;
    Asura_ModuleReverb *m_pxModuleReverbArray;
};

// Module reverb system (static service); reverb settings at a position.
class Asura_ModuleReverb_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static Asura_ModuleReverb *GetReverbSettings(const Asura_Vector_3 *pxPosition);
    static Asura_ModuleReverb_Handler s_xHandler;
};

// Converts a level chunk's module indices to the loaded modules, after checking the chunk's module count.
class Asura_ModuleIndex_Conversion {
public:
    static void ClearArray();
    static void CheckNumberOfModules(int iNumberInChunk, int iNumberOfModules);
    static int ConvertIndex(int iIndex);

    static int NumberOfModules;
private:
    static int *ConversionArray;
    static bool ConversionValid;
};

typedef char AsuraModuleReverbHandlerSize[sizeof(Asura_ModuleReverb_Handler) == 12 ? 1 : -1];

#endif
