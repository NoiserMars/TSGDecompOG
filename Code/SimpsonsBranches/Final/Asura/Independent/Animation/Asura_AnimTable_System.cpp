// Animation-table system. Loaded tables live in a hash tree keyed by name hash. Added by the level's animation-table
// chunks; reset and shutdown free them all. Animation-state hashes go through the project's own table.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_AnimTable_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_AnimTable_Handler Asura_AnimTable_System::s_xHandler;

// Frees every loaded table and the tree's pending deletions.
void Asura_AnimTable_Handler::Reset()
{
    m_xLoadedTables.Reset();
}

// Adds an empty table for a new name, recording its primary and secondary state counts. Returns 0 if the name is
// already loaded or the tree is being traversed.
Asura_AnimTable *Asura_AnimTable_Handler::AddNewTable(unsigned int uNameHash, unsigned int uNoOfPrimaryStates,
                                                      unsigned int uNoOfSecondaryStates)
{
    Asura_AnimTable *pxNewTable = m_xLoadedTables.AddNode(uNameHash);

    if (!pxNewTable)
    {
        return 0;
    }

    pxNewTable->SetNameAndStateCounts(uNameHash, uNoOfPrimaryStates, uNoOfSecondaryStates);

    return pxNewTable;
}

// Finds a loaded table by its name hash, searching the parent tree too.
Asura_AnimTable *Asura_AnimTable_Handler::FindTable(unsigned int uNameHash)
{
    return m_xLoadedTables.GetDataByHash(uNameHash, true);
}

void Asura_AnimTable_System::Initialise()
{
}

// Frees every loaded table.
void Asura_AnimTable_System::Reset()
{
    s_xHandler.Reset();
}

// Frees every table at shutdown; same as Reset.
void Asura_AnimTable_System::Shutdown()
{
    s_xHandler.Reset();
}

// Animation-state hash through the project hook; unknown hash (-1) -> state 0.
int Asura_AnimTable_System::ConvertHashToAnimState(unsigned int uHash)
{
    int iState = Project_ConvertHashToAnimState(uHash);

    return (iState == -1) ? 0 : iState;
}
