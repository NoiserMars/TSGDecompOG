// Physics environment chunk: a physics zone's sectors, vertices, faces and face flags, polygon flags and material IDs
// (converted to loaded material indices), each padded to four bytes; then the sector tree. Its nodes and every
// sector's face-tree nodes share one node array.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_PhysicsEnvironment.h"
#include "Asura_Physics_Zone.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Material.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates uCount elements, or stores 0 for none.
template <class T> static inline void NewArray(T *&rpxArray, unsigned int uCount)
{
    if (uCount == 0)
        rpxArray = 0;
    else
        rpxArray = new T[uCount];
}

bool Asura_Physics_Zone::Process(int hFile, const Asura_Chunk_PhysicsEnvironment &xChunk)
{
    Asura_Physics_Environment_Face *pxFaces;
    Asura_Physics_Environment_FaceFlags *pxFaceFlags;
    Asura_Physics_Environment_Sector *pxSectors;
    Asura_Physics_Environment_Vertex *pxVertices;
    unsigned short *pusPolygonFlags;

    if (xChunk.m_uNumberOfSectors) {
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_COLLISION_MESH);

        NewArray(pxSectors, xChunk.m_uNumberOfSectors);
        for (unsigned int s = 0; s < xChunk.m_uNumberOfSectors; s++) {
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_uFaceIndexOffset, sizeof(unsigned int), false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_uVertexIndexOffset, sizeof(unsigned int), false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_uNumberOfFaces, sizeof(unsigned int), false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_xFaceTree.m_uNumberOfNodes, sizeof(unsigned int), false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_xFaceTree.m_xRootBoundingBox, sizeof(Asura_Bounding_Box),
                                       false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_uPolygonFlagOffset, sizeof(unsigned int), false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_uMaterialIDOffset, sizeof(unsigned int), false);
            Asura_FileAccess::ReadData(hFile, &pxSectors[s].m_usFlags, sizeof(unsigned short), false);
            Asura_FileAccess::SkipData(hFile, 2);
            Asura_ChunkLoading_System::YieldBackgroundProcessing();
        }

        NewArray(pxVertices, xChunk.m_uNumberOfVertices);
        Asura_Physics_Environment_Vertex *pxVertex = pxVertices;
        for (unsigned int u = 0; u < xChunk.m_uNumberOfVertices; u++) {
            Asura_FileAccess::ReadData(hFile, pxVertex++, sizeof(Asura_Physics_Environment_Vertex), false);
            Asura_ChunkLoading_System::YieldBackgroundProcessing();
        }

        NewArray(pxFaces, xChunk.m_uNumberOfFaces);
        Asura_FileAccess::ReadData(hFile, pxFaces, xChunk.m_uNumberOfFaces * sizeof(Asura_Physics_Environment_Face), false);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();

        NewArray(pxFaceFlags, xChunk.m_uNumberOfFaces);
        Asura_FileAccess::ReadData(hFile, pxFaceFlags, xChunk.m_uNumberOfFaces * sizeof(Asura_Physics_Environment_FaceFlags),
                                   false);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
        unsigned int uBytesToSkip = (4 - xChunk.m_uNumberOfFaces * sizeof(Asura_Physics_Environment_FaceFlags)) & 3;
        if (uBytesToSkip)
            Asura_FileAccess::SkipData(hFile, uBytesToSkip);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();

        NewArray(pusPolygonFlags, xChunk.m_uNumberOfPolyFlags);
        Asura_FileAccess::ReadData(hFile, pusPolygonFlags, xChunk.m_uNumberOfPolyFlags * sizeof(unsigned short), false);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
        uBytesToSkip = (4 - xChunk.m_uNumberOfPolyFlags * sizeof(unsigned short)) & 3;
        if (uBytesToSkip)
            Asura_FileAccess::SkipData(hFile, uBytesToSkip);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();

        if (xChunk.Flags & 1)
            Asura_FileAccess::SkipData(hFile, xChunk.m_uNumberOfMaterialIDs * 4);
        NewArray(m_psMaterialIDs, xChunk.m_uNumberOfMaterialIDs);
        Asura_FileAccess::ReadData(hFile, m_psMaterialIDs, xChunk.m_uNumberOfMaterialIDs * sizeof(short), false);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
        for (unsigned int uMaterial = 0; uMaterial < xChunk.m_uNumberOfMaterialIDs; uMaterial++)
            m_psMaterialIDs[uMaterial] = Asura_Material_System::ConvertIndex(m_psMaterialIDs[uMaterial]);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();
        uBytesToSkip = (4 - xChunk.m_uNumberOfMaterialIDs * sizeof(short)) & 3;
        if (uBytesToSkip)
            Asura_FileAccess::SkipData(hFile, uBytesToSkip);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();

        Asura_FileAccess::ReadData(hFile, &m_xSectorsTree.m_uNumberOfNodes, sizeof(unsigned int), false);
        Asura_FileAccess::ReadData(hFile, &m_xSectorsTree.m_xRootBoundingBox, sizeof(Asura_Bounding_Box), false);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();

        m_bTreesUseOneHugeNodeArray = true;
        NewArray(m_pxOneHugeNodeArray, xChunk.m_uNumberOfDoubleNodes);
        if (xChunk.m_uNumberOfDoubleNodes)
            Asura_FileAccess::ReadData(hFile, m_pxOneHugeNodeArray,
                                       xChunk.m_uNumberOfDoubleNodes * sizeof(Asura_LBAABB_Tree_Double_Node), false);
        Asura_ChunkLoading_System::YieldBackgroundProcessing();

        Asura_LBAABB_Tree_Double_Node *pxNodes = m_pxOneHugeNodeArray;
        m_xSectorsTree.m_pxNodes = pxNodes;
        pxNodes += (m_xSectorsTree.m_uNumberOfNodes + 1) / 2;
        for (unsigned int u = 0; u < xChunk.m_uNumberOfSectors; u++) {
            pxSectors[u].m_xFaceTree.m_pxNodes = pxNodes;
            pxNodes += (pxSectors[u].m_xFaceTree.m_uNumberOfNodes + 1) / 2;
        }

        Asura_ResourceAllocator::PopResource();

        m_pxFaces = pxFaces;
        m_pxFaceFlags = pxFaceFlags;
        m_pxSectors = pxSectors;
        m_pxVertices = pxVertices;
        m_pusPolygonFlags = pusPolygonFlags;
        m_uNumberOfSectors = xChunk.m_uNumberOfSectors;
        m_uTotalNumberOfVertices = xChunk.m_uNumberOfVertices;
        m_uTotalNumberOfFaces = xChunk.m_uNumberOfFaces;
        m_uTotalNumberOfPolygonFlags = xChunk.m_uNumberOfPolyFlags;
        m_uTotalNumberOfMaterialIDs = xChunk.m_uNumberOfMaterialIDs;
    } else {
        m_pxSectors = 0;
        m_pxVertices = 0;
        m_pxFaces = 0;
        m_pxFaceFlags = 0;
        m_pxOneHugeNodeArray = 0;
        m_uNumberOfSectors = 0;
        m_uTotalNumberOfVertices = 0;
        m_uTotalNumberOfFaces = 0;
        m_uTotalNumberOfPolygonFlags = 0;
        m_uTotalNumberOfMaterialIDs = 0;
    }
    return true;
}

bool Asura_Chunk_PhysicsEnvironment::Process(int fileHandle) const
{
    if (Version > 6)
        return false;
    if (Version < 6)
        return false;
    return Asura_Physics_Environment::s_xZone.Process(fileHandle, *this);
}
