// Shape sound chunk (sounds of the level's shapes). Only taken while the handler holds none.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_ShapeSound.h"
#include "Asura_FileAccess.h"
#include "Asura_Shape_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ShapeSound::Process(int iFileHandle) const
{
    if (Asura_ShapeSound_System::s_xHandler.m_xShapeSoundTree.m_iNumberOfNodes != 0)
        return false;
    for (int i = 0; i < m_iNumberOfShapeSounds; i++) {
        Asura_ShapeSounds xShapeSound;
        Asura_FileAccess::ReadData(iFileHandle, &xShapeSound.m_uShapeHash, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &xShapeSound.m_iHitSound, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &xShapeSound.m_iDestroyedSound, 4, false);
        Asura_ShapeSound_System::s_xHandler.AddShapeSounds(xShapeSound);
    }
    return true;
}
