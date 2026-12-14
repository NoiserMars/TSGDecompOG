// The Wii temporary-chunk memory hooks: plain malloc / free.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

extern "C" void *malloc(unsigned long);
extern "C" void free(void *);
#include "Asura_ChunkLoading_System.h"
char *Asura_ChunkLoading_System::Platform_GetTempChunkMemory(unsigned int size)
{
    return static_cast<char *>(malloc(size));
}
void Asura_ChunkLoading_System::Platform_ReturnTempChunkMemory(char *memory)
{
    free(memory);
}
