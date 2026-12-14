#ifndef ASURA_ANIMTABLE_SYSTEM_H
#define ASURA_ANIMTABLE_SYSTEM_H

// Animation-table system.
#include "Asura_AnimTable.h"
#include "Asura_TemplateHashTree.h"

//-----------------------------------------------------------------------------
// Purpose: Every loaded animation table, in a hash tree keyed by the table's name hash.
//-----------------------------------------------------------------------------
class Asura_AnimTable_Handler {
public:
    ~Asura_AnimTable_Handler() {}
    // Frees every loaded table and the tree's pending deletions.
    void Reset();
    // Finds a loaded table by its name hash, searching the parent tree too.
    Asura_AnimTable *FindTable(unsigned int uNameHash);
    // Adds an empty table for a new name; returns 0 when the name is already loaded.
    Asura_AnimTable *AddNewTable(unsigned int uNameHash, unsigned int uNoOfPrimaryStates, unsigned int uNoOfSecondaryStates);

    Asura_TemplateHashTree<Asura_AnimTable> m_xLoadedTables;   // 0x00
};
typedef char AsuraAnimTableHandlerSize[sizeof(Asura_AnimTable_Handler) == 24 ? 1 : -1];

// Static animation-table service + its one handler. Animation-state hashes go through the project's own hook.
class Asura_AnimTable_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static int ConvertHashToAnimState(unsigned int uHash);
    static int Project_ConvertHashToAnimState(unsigned int uHash);

    static Asura_AnimTable_Handler s_xHandler;
};

#endif
