// Shape system: every loaded shape in a hash tree keyed by its hash. NewShape adds a shape from a chunk stream and
// records its hash; SetShapeData sets a loaded shape's flags and bounding box.
// NOTE: the handler's Reset is defined after Shutdown, as in the original.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Shape.h"
#include "Asura_Shape_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Shape_Handler Asura_Shape_System::s_xHandler;

// Finds a shape by hash, searching the parent tree too; SetShapeData and NewShape inline it.
inline Asura_Shape *Asura_Shape_Handler::GetShape(unsigned int uHash)
{
    return m_xShapeTree.GetDataByHash(uHash, true);
}

void Asura_Shape_Handler::SetShapeData(unsigned int uHashID,
                                       unsigned int uFlags,
                                       Asura_Bounding_Box *pxBB)
{
    Asura_Shape *pxShape = GetShape(uHashID);

    if (pxShape)
    {
        pxShape->SetShapeData(uFlags, pxBB);
    }
}

Asura_Shape *Asura_Shape_Handler::NewShape(unsigned int uHash,
                                           Asura_Chunk_Stream &xStream)
{
    if (m_xShapeTree.AddNode(uHash, xStream))
    {
        Asura_Shape *pxShape = GetShape(uHash);

        if (pxShape)
        {
            pxShape->m_uHashID = uHash;
        }

        return pxShape;
    }

    return 0;
}

void Asura_Shape_System::Initialise()
{
}

void Asura_Shape_System::Shutdown()
{
    Asura_Shape_Handler &xHandler = GetCurrentHandler();

    xHandler.Reset();
}

// Frees every shape node and the deletion list, then clears the count and root.
inline void Asura_Shape_Handler::Reset()
{
    m_xShapeTree.Reset();
}

void Asura_Shape_System::Reset()
{
    Asura_Shape_Handler &xHandler = GetCurrentHandler(); xHandler.Reset();
}
