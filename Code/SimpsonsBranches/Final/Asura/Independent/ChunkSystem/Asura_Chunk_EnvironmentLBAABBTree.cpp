// Environment module tree chunk: header, (N + 1) / 2 double nodes, then N + 1 module conversion words. Not loaded if
// a module tree already exists.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_EnvironmentLBAABBTree.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_LBAABB_Tree.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Module_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates the tree's nodes (none for count 0).
static inline void AllocateNodes(Asura_LBAABB_Tree *pxTree, int iNumberOfNodes)
{
    if (iNumberOfNodes == 0)
        pxTree->m_pxNodes = 0;
    else
        pxTree->m_pxNodes = new Asura_LBAABB_Tree_Double_Node[iNumberOfNodes];
}

bool Asura_Chunk_EnvironmentLBAABBTrees::Process(Asura_Chunk_Stream &xStream) const
{
    unsigned int uNumberOfEntries;
    unsigned int uNumberOfNodes;
    if (Version > 0)
        return false;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    Asura_Module_Handler &xHandler = Asura_Module_System::s_xHandler;
    if (xHandler.m_pxLBAABBModuleTree) {
        Asura_ResourceAllocator::PopResource();
        return false;
    }
    Asura_LBAABB_Tree *pxLBAABBModuleTree = xHandler.CreateLBAABBModuleTree();
    pxLBAABBModuleTree->ReadHeaderFromChunkStream(xStream);
    {
        uNumberOfNodes = (pxLBAABBModuleTree->m_uNumberOfNodes + 1) / 2;
        if (uNumberOfNodes) {
            AllocateNodes(pxLBAABBModuleTree, uNumberOfNodes);
            for (unsigned int n = 0; n < uNumberOfNodes; n++)
                pxLBAABBModuleTree->m_pxNodes[n].ReadFromChunkStream(xStream);
        } else {
            pxLBAABBModuleTree->m_pxNodes = 0;
        }
    }
    unsigned int *puModuleTreeLBAABBConversionArray =
        xHandler.CreateModuleTreeLBAABBConversionArray(pxLBAABBModuleTree->m_uNumberOfNodes + 1);
    {
        uNumberOfEntries = pxLBAABBModuleTree->m_uNumberOfNodes + 1;
        for (unsigned int u = 0; u < uNumberOfEntries; u++)
            xStream >> puModuleTreeLBAABBConversionArray[u];
    }
    Asura_ResourceAllocator::PopResource();
    return true;
}

bool Asura_Chunk_EnvironmentLBAABBTrees::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    return Process(xStream);
}
