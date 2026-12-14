// The resource file list chunk. The game skips its entries.
#include "Asura_Chunk_ResourceFileList.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_FileAccess.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ResourceFileList::Process(int fileHandle) const
{
    Asura_FileAccess::SkipData(fileHandle, Size - sizeof(*this));
    return true;
}

typedef char ResourceFileListSizeCheck[sizeof(Asura_Chunk_ResourceFileList) == 20 ? 1 : -1];
