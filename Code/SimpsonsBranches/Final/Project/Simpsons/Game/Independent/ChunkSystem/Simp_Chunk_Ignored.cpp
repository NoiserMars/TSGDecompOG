// Ignored chunk. The game reads past it without using it.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Chunk_Ignored.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Skips the payload. The chunk size includes the header, which has already been read.
void Simp_Chunk_Ignored::ReadFromChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream.Skip(Size - sizeof(Asura_Chunk_Header));
}
