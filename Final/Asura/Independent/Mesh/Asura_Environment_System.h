#ifndef ASURA_ENVIRONMENT_SYSTEM_H
#define ASURA_ENVIRONMENT_SYSTEM_H

// Loaded environments (levels), their modules and start positions, and the current one.

#include "Asura_StringView.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

#include "Asura_TemplateHashTree.h"
// Environment module: region, the regions it needs, flags.
class Asura_Environment_Module {
public:
    Asura_Environment_Module() : m_uRegion(0), m_uReqdRegions(0), m_uModuleFlags(0) {}
    ~Asura_Environment_Module() {}

    unsigned int m_uRegion;      // 0x00
    unsigned int m_uReqdRegions; // 0x04
    unsigned int m_uModuleFlags; // 0x08
};

// Environment start position with orientation and team.
class Asura_Environment_StartPosition {
public:
    Asura_Vector_3 Position;      // 0x00
    Asura_Matrix_3x3 Orientation; // 0x0C
    int TeamNumber;               // 0x30
};
typedef char AsuraEnvironmentStartPositionSize[sizeof(Asura_Environment_StartPosition) == 52 ? 1 : -1];

// One environment: name, modules, start positions, regions needed / visible this frame.
class Asura_Environment {
public:
    Asura_Environment()
    {
        Valid = false;
        NumberOfModules = 0;
        NumberOfStartPositions = 0;
        StartPositions = 0;
        ResetReqdAndVisRgnsForThisFrame();
    }
    ~Asura_Environment()
    {
        if (Valid) {
            if (NumberOfModules) {
                delete[] Modules;
                NumberOfModules = 0;
            }
        }
        delete[] StartPositions;
    }
    void ResetReqdAndVisRgnsForThisFrame()
    {
        m_uReqdRegionsThisFrame = 0;
        m_uVisRegionsThisFrame = 0;
    }

    Asura_String Name;                               // 0x00
    int NumberOfModules;                             // 0x0C
    Asura_Environment_Module *Modules;               // 0x10
    int NumberOfStartPositions;                      // 0x14
    Asura_Environment_StartPosition *StartPositions; // 0x18
    bool Valid;                                      // 0x1C
    unsigned int m_uReqdRegionsThisFrame;            // 0x20
    unsigned int m_uVisRegionsThisFrame;             // 0x24
};
typedef char AsuraEnvironmentSize[sizeof(Asura_Environment) == 40 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Static environment service.
//-----------------------------------------------------------------------------
// Environments by name hash, plus the current one.
class Asura_Environment_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Update();
    static Asura_Environment *CreateEnvironment(const char *szName);
    static bool DestroyEnvironment(const unsigned int uHash);
private:
    static void Platform_Initialise();
    static void Platform_Reset();
    static void Platform_Shutdown();
    static void Platform_Update();

public:
    static Asura_Environment *s_pxCurrentEnvironment;
    static Asura_TemplateHashTree<Asura_Environment> s_xEnvironmentTree;
};

#endif
