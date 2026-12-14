// Environment system: environments in a hash tree by name hash. The first one created becomes current; Reset and
// Shutdown empty the tree and clear the current environment.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Environment_System.h"
#include "Asura_Hash.h"

Asura_TemplateHashTree<Asura_Environment> Asura_Environment_System::s_xEnvironmentTree;
Asura_Environment *Asura_Environment_System::s_pxCurrentEnvironment;

// Looks an environment up by hash; only the destroy's lookup is kept.
bool Asura_Environment_System::DestroyEnvironment(const unsigned int uHash)
{
    Asura_Environment *pxEnvironment = s_xEnvironmentTree.GetDataByHash(uHash, true);
    return pxEnvironment != 0;
}

void Asura_Environment_System::Initialise()
{
    Platform_Initialise();
}

void Asura_Environment_System::Reset()
{
    Platform_Reset();
    s_xEnvironmentTree.Reset();
    s_pxCurrentEnvironment = 0;
}

void Asura_Environment_System::Shutdown()
{
    Platform_Shutdown();
    s_xEnvironmentTree.Reset();
    s_pxCurrentEnvironment = 0;
}

void Asura_Environment_System::Update()
{
    Platform_Update();
    if (s_pxCurrentEnvironment) {
        s_pxCurrentEnvironment->ResetReqdAndVisRgnsForThisFrame();
    }
}

Asura_Environment *Asura_Environment_System::CreateEnvironment(const char *szName)
{
    unsigned int uHash = Asura_GetHashID(szName);
    Asura_Environment *pxEnvironment = s_xEnvironmentTree.GetDataByHash(uHash, true);
    if (!pxEnvironment) {
        pxEnvironment = s_xEnvironmentTree.AddNode(uHash);
        pxEnvironment->Name = szName;
    }
    if (!s_pxCurrentEnvironment) {
        s_pxCurrentEnvironment = pxEnvironment;
    }
    return pxEnvironment;
}
