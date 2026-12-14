// Control manager. Default control maps live in stacks kept in a hash tree (one stack per unique hash); override maps
// go on a stack of their own. An active override map deactivates the default maps; with the command console down,
// every map is deactivated. Every map is updated each frame.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ControlManager.h"
#include "Asura_List.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_ControlMap.h"
#include "Asura_CommandConsole.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_ControlManager::s_bCommandConsoleDown;
unsigned int Asura_ControlManager::s_uDefaultControlsUniqueHash;
Asura_ControlMap *Asura_ControlManager::s_pxControlMapToFind;
unsigned int Asura_ControlManager::s_uFoundStackHash;
Asura_List<Asura_ControlMap> Asura_ControlManager::s_xOverrideControlMapStack;
Asura_TemplateHashTree<Asura_List<Asura_ControlMap> > Asura_ControlManager::s_xDefaultStackTree;

void Asura_ControlManager::Initialise()
{
}

void Asura_ControlManager::Shutdown()
{
}

void Asura_ControlManager::Reset()
{
}

// Console opening deactivates every map, closing reactivates them; then every map is updated.
void Asura_ControlManager::Update()
{
    bool bCommandConsoleDown = Asura_CommandConsole::IsConsoleDown();
    if (bCommandConsoleDown) {
        if (!s_bCommandConsoleDown) {
            for (Asura_List_It<Asura_ControlMap> xIt(s_xOverrideControlMapStack); !xIt.Done(); xIt.Next()) {
                if (xIt.GetCurrent())
                    xIt.GetCurrent()->Deactivate();
            }
            s_xDefaultStackTree.Traverse(Traverse_Deactivate);
        }
    } else if (s_bCommandConsoleDown) {
        for (Asura_List_It<Asura_ControlMap> xIt(s_xOverrideControlMapStack); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent())
                xIt.GetCurrent()->Activate();
        }
        s_xDefaultStackTree.Traverse(Traverse_Activate);
    }
    s_bCommandConsoleDown = bCommandConsoleDown;
    for (Asura_List_It<Asura_ControlMap> xIt(s_xOverrideControlMapStack); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent())
                xIt.GetCurrent()->Update();
        }
    s_xDefaultStackTree.Traverse(Traverse_Update);
}

// Resets every map's values and updates twice so held inputs read as released.
#pragma dont_inline on
void Asura_ControlManager::ResetAllControlMapValues()
{
    s_xDefaultStackTree.Traverse(Traverse_Reset);
    Reset(s_xOverrideControlMapStack);
    Update();
    Update();
}
#pragma dont_inline reset

// Puts the map on a new stack under the hash; false when the hash is taken.
bool Asura_ControlManager::AddDefaultControls(const unsigned int uStackHash, Asura_ControlMap *pxGameControlMap)
{
    if (s_xDefaultStackTree.GetDataByHash(uStackHash, true))
        return false;
    Asura_List<Asura_ControlMap> *pxStack = s_xDefaultStackTree.AddNode(uStackHash);
    if (pxStack) {
        pxStack->PushHead(pxGameControlMap);
        pxGameControlMap->ResetValues();
    }
    return true;
}

// Puts the map on a stack of its own under a new unique hash.
void Asura_ControlManager::AddDefaultControls(Asura_ControlMap *pxGameControlMap)
{
    AddDefaultControls(++s_uDefaultControlsUniqueHash, pxGameControlMap);
    pxGameControlMap->ResetValues();
}

// Finds the stack holding the map and deletes it.
void Asura_ControlManager::RemoveDefaultControls(Asura_ControlMap *pxControlMap)
{
    s_pxControlMapToFind = pxControlMap;
    s_uFoundStackHash = 0;
    s_xDefaultStackTree.Traverse(Traverse_FindControlMap);
    if (s_uFoundStackHash)
        s_xDefaultStackTree.DeleteNodeByHash(s_uFoundStackHash);
}

// Deactivates the current override map (or every default map), then pushes and activates the new one.
Asura_ControlMap *Asura_ControlManager::PushOverrideControls(Asura_ControlMap *pxControlMap)
{
    Asura_ControlMap *pxCurrent = s_xOverrideControlMapStack.GetHeadObject();
    if (!pxCurrent)
        s_xDefaultStackTree.Traverse(Traverse_Deactivate);
    else
        pxCurrent->Deactivate();
    pxControlMap->ResetValues();
    pxControlMap->Activate();
    s_xOverrideControlMapStack.PushHead(pxControlMap);
    return pxControlMap;
}

// Pops the top override map and activates the one below it (or every default map); returns the new top.
Asura_ControlMap *Asura_ControlManager::PopOverrideControls(Asura_ControlMap *pxControlMap)
{
    Asura_ControlMap *pxPopped = s_xOverrideControlMapStack.PopHeadObject();
    Asura_ControlMap *pxCurrent = s_xOverrideControlMapStack.GetHeadObject();
    pxPopped->Deactivate();
    if (!pxCurrent)
        s_xDefaultStackTree.Traverse(Traverse_Activate);
    else
        pxCurrent->Activate();
    return pxCurrent;
}

void Asura_ControlManager::Traverse_FindControlMap(unsigned int uHash, Asura_List<Asura_ControlMap> *pxStack)
{
    if (pxStack && pxStack->FindObject(s_pxControlMapToFind))
        s_uFoundStackHash = uHash;
}

void Asura_ControlManager::Traverse_Reset(unsigned int uHash, Asura_List<Asura_ControlMap> *pxStack)
{
    if (pxStack) {
        for (Asura_List_It<Asura_ControlMap> xIt(*pxStack); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent())
                xIt.GetCurrent()->ResetValues();
        }
    }
}

void Asura_ControlManager::Traverse_Activate(unsigned int uDefaultControlMapHash, Asura_List<Asura_ControlMap> *pxStack)
{
    if (pxStack) {
        for (Asura_List_It<Asura_ControlMap> xIt(*pxStack); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent())
                xIt.GetCurrent()->Activate();
        }
    }
}

void Asura_ControlManager::Traverse_Update(unsigned int uDefaultControlMapHash, Asura_List<Asura_ControlMap> *pxStack)
{
    if (pxStack) {
        for (Asura_List_It<Asura_ControlMap> xIt(*pxStack); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent())
                xIt.GetCurrent()->Update();
        }
    }
}

void Asura_ControlManager::Traverse_Deactivate(unsigned int uDefaultControlMapHash, Asura_List<Asura_ControlMap> *pxStack)
{
    if (pxStack) {
        for (Asura_List_It<Asura_ControlMap> xIt(*pxStack); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent())
                xIt.GetCurrent()->Deactivate();
        }
    }
}

// Resets the values of every map of a stack.
void Asura_ControlManager::Reset(Asura_List<Asura_ControlMap> &xStack)
{
    for (Asura_List_It<Asura_ControlMap> xIt(xStack); !xIt.Done(); xIt.Next()) {
        if (xIt.GetCurrent())
            xIt.GetCurrent()->ResetValues();
    }
}
