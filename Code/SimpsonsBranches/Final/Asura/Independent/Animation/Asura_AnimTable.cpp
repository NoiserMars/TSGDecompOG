// The animation table's default animation flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_AnimTable.h"

#if defined(__MWERKS__)
#endif
// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

Asura_AnimTable_AnimFlags Asura_AnimTable::s_xDefaultAnimFlags;
