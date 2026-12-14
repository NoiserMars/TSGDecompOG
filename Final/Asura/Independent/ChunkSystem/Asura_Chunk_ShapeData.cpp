// Shape data chunk: shape flags and bounding box. Flag bit 0 = explicit bounding box in the chunk.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_ShapeData.h"
#include "Asura_FileAccess.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Shape_System.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ShapeData::Process(int iFileHandle) const
{
    unsigned int uFlags;
    Asura_Bounding_Box *pxBB;
    unsigned int uHashID;

    Asura_FileAccess::ReadData(iFileHandle, &uHashID, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &uFlags, 4, false);
    if (uFlags & 1) {
        pxBB = new Asura_Bounding_Box;
        Asura_FileAccess::ReadData(iFileHandle, pxBB, sizeof(Asura_Bounding_Box), false);
    } else {
        pxBB = 0;
    }
    Asura_Shape_System::s_xHandler.SetShapeData(uHashID, uFlags, pxBB);
    if (pxBB)
        delete pxBB;
    return true;
}
