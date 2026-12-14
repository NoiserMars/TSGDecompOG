// Shape chunk: shape hash, then the shape's stream, read into a temporary 4-byte aligned resource block.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_Shape.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_FileAccess.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Shape_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_Shape::Process(int iFileHandle) const
{
    Asura_Shape *pxShape;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEMPORARY);
    {
        int iSize = Size - sizeof(Asura_Chunk_Header);
        char *pcChunkBuffer;
        Asura_ResourceAllocator::AllocateMemoryBlock(pcChunkBuffer, iSize, 1, ASURA_ALIGN_4_BYTE);
        if (!pcChunkBuffer) {
            pxShape = 0;
        } else {
            Asura_FileAccess::ReadData(iFileHandle, pcChunkBuffer, iSize, false);
            {
                unsigned int uHash = *(unsigned int *)pcChunkBuffer;
                {
                    Asura_Chunk_Memory_Stream xStream((unsigned char *)pcChunkBuffer + 4, iSize - 4);
                    pxShape = Asura_Shape_System::s_xHandler.NewShape(uHash, xStream);
                }
            }
            Asura_ResourceAllocator::DeallocateMemoryBlock(pcChunkBuffer);
        }
    }
    Asura_ResourceAllocator::PopResource();
    return pxShape != 0;
}
