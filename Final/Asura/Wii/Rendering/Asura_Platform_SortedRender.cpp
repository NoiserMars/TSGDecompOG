// Wii sorted-renderer layer: an item's sort bias is its type.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

#include "Asura_SortedRender.h"
unsigned int Asura_SortedRenderItem::Platform_GetSortBias() const
{
    return m_eType;
}
