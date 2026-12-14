// Navigation chunk. Reads waypoints, their connections, per-waypoint coverpoint lists, coverpoints, the waypoint tree
// and two skipped blocks, then passes the storage to the navigation handler.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Navigation.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_AABB_Tree.h"
#include "Asura_AI_Navigation.h"
#include "Asura_Mem.h"   // memset

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Reads uCount coverpoint indices (after the alignment padding from chunk version 11).
static inline void ReadIndices(Asura_Chunk_Stream &xStream, unsigned short *pusIndices, const unsigned int &uCount, int iVersion)
{
    unsigned int uNum = uCount;
    if (iVersion >= 11)
    {
        xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
    }
    for (unsigned int u = 0; u < uNum; u++) xStream >> pusIndices[u];
}
// Allocates xCount objects, or none for a zero count.
template <class T, class N> static inline void NewArray(T *&rpxArray, const N &xCount)
{
    int iCount = xCount;
    if (iCount == 0)
        rpxArray = 0;
    else
        rpxArray = new T[iCount];
}

bool Asura_Chunk_Navigation::Process(Asura_Chunk_Stream &xStream) const
{
    Asura_AI_Navigation_Handler &xNavHandler = Asura_AI_Navigation_System::s_xHandler;

    Asura_AI_NavVertex *pxWaypointStorage = xNavHandler.m_pxWaypointStorage;
    Asura_AI_NavConnection *pxNavConnectionStorage = xNavHandler.m_pxNavConnectionStorage;
    unsigned char *pucWaypointWeights = xNavHandler.m_pucWaypointWeights;
    Asura_AI_PerVertexCoverpointData *pxPerVertexCoverpointData = xNavHandler.m_pxPerVertexCoverpointData;
    unsigned short *pusCoverpointIndexStorage = xNavHandler.m_pusCoverpointIndexStorage;
    Asura_AI_Coverpoint *pxCoverpointStorage = xNavHandler.m_pxCoverpointStorage;
    Asura_AABB_Tree *pxWaypointTree = xNavHandler.m_pxWaypointTree;

    int iNastyPointer;

    if (pxWaypointStorage)
    {
        return false;
    }
    if (Version > 14)
    {
        return false;
    }

    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_WAYPOINT);
    {
        unsigned int uNumConnections = 0;
        unsigned int uNumCoverpointIndices = 0;

        if (m_iNumWaypoints)
        {
            NewArray(pxWaypointStorage, m_iNumWaypoints);
            for (int w = 0; w < m_iNumWaypoints; w++)
            {
                xStream >> pxWaypointStorage[w].m_xPosition;
                xStream >> pxWaypointStorage[w].m_fRadius;
                if (Version < 11)
                {
                    xStream >> iNastyPointer;
                }
                xStream >> pxWaypointStorage[w].m_ucNumConnections;
                xStream >> pxWaypointStorage[w].m_ucZone;
                xStream >> pxWaypointStorage[w].m_usFlags;
                if (Version >= 14)
                {
                    unsigned char ucVersion14Byte;
                    xStream >> ucVersion14Byte;
                }
                Asura_ChunkLoading_System::YieldBackgroundProcessing();
            }

            xStream >> uNumConnections;
            if (uNumConnections >= 0x200000)
            {
                Asura_ResourceAllocator::PopResource();
                return false;
            }
            NewArray(pxNavConnectionStorage, uNumConnections);
            for (unsigned int c = 0; c < uNumConnections; c++)
            {
                xStream >> pxNavConnectionStorage[c].m_usIndex;
                xStream >> pxNavConnectionStorage[c].m_usFlags;
                float fLength;
                xStream >> fLength;
                float fScaled = fLength;
                fScaled *= 100.0f;
                pxNavConnectionStorage[c].m_usLength = (unsigned short)fScaled;
                pxNavConnectionStorage[c].m_usFlags &= ~1;
                Asura_ChunkLoading_System::YieldBackgroundProcessing();
            }

            NewArray(pucWaypointWeights, m_iNumWaypoints);
            memset(pucWaypointWeights, 0, m_iNumWaypoints);
            Asura_ChunkLoading_System::YieldBackgroundProcessing();
        }

        if (m_iNumCoverpoints)
        {
            NewArray(pxPerVertexCoverpointData, m_iNumWaypoints);
            for (int w = 0; w < m_iNumWaypoints; w++)
            {
                if (Version < 11)
                {
                    xStream >> iNastyPointer;
                }
                xStream >> pxPerVertexCoverpointData[w].m_usNumCoverpoints;
                xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
                Asura_ChunkLoading_System::YieldBackgroundProcessing();
            }

            xStream >> uNumCoverpointIndices;
            NewArray(pusCoverpointIndexStorage, uNumCoverpointIndices);
            ReadIndices(xStream, pusCoverpointIndexStorage, uNumCoverpointIndices, Version);

            NewArray(pxCoverpointStorage, m_iNumCoverpoints);
            for (int c = 0; c < m_iNumCoverpoints; c++)
            {
                xStream >> pxCoverpointStorage[c].m_xCentre;
                xStream >> pxCoverpointStorage[c].m_usFlags;
                xStream >> pxCoverpointStorage[c].m_ucShortExits;
                xStream >> pxCoverpointStorage[c].m_ucLongExits;
                Asura_ChunkLoading_System::YieldBackgroundProcessing();
            }
        }

        unsigned int uCurrentNavConnection = 0;
        unsigned int uCurrentCoverpointIndex = 0;
        for (int w = 0; w < m_iNumWaypoints; w++)
        {
            if (pxWaypointStorage[w].m_ucNumConnections)
            {
                pxWaypointStorage[w].m_pxConnections = &pxNavConnectionStorage[uCurrentNavConnection];
                uCurrentNavConnection += pxWaypointStorage[w].m_ucNumConnections;
            }
            else
            {
                pxWaypointStorage[w].m_pxConnections = 0;
            }

            if (m_iNumCoverpoints)
            {
                if (pxPerVertexCoverpointData[w].m_usNumCoverpoints)
                {
                    pxPerVertexCoverpointData[w].m_pusCoverpoints = &pusCoverpointIndexStorage[uCurrentCoverpointIndex];
                    uCurrentCoverpointIndex += pxPerVertexCoverpointData[w].m_usNumCoverpoints;
                }
                else
                {
                    pxPerVertexCoverpointData[w].m_pusCoverpoints = 0;
                }
            }
            Asura_ChunkLoading_System::YieldBackgroundProcessing();
        }

        if (m_iNumWaypoints)
        {
            if (pxWaypointTree)
            {
                delete pxWaypointTree;
            }
            pxWaypointTree = new Asura_AABB_Tree;
            xStream >> pxWaypointTree->RootBoundingBox;
            Asura_ChunkLoading_System::YieldBackgroundProcessing();

            if (m_iNumWaypoints > 1)
            {
                Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_AABB_TREE);
                NewArray(pxWaypointTree->Nodes, m_iNumWaypoints - 1);
                Asura_ResourceAllocator::PopResource();
                for (int n = 0; n < m_iNumWaypoints - 1; n++)
                {
                    pxWaypointTree->Nodes[n].ReadFromChunkStream(xStream);
                    Asura_ChunkLoading_System::YieldBackgroundProcessing();
                }
            }
        }

        if (Flags & 1)
        {
            unsigned int uNumberOfEntries = 0;
            xStream >> uNumberOfEntries;
            for (unsigned int u = 0; u < uNumberOfEntries; u++)
            {
                Asura_Vector_3 xUnused;
                xStream >> xUnused;
            }
            if (Version >= 13)
            {
                for (unsigned int u = 0; u < uNumberOfEntries; u++)
                {
                    unsigned int uUnused;
                    xStream >> uUnused;
                }
            }
            Asura_ChunkLoading_System::YieldBackgroundProcessing();
        }

        if (Flags & 4)
        {
            unsigned int uNumberOfEntries;
            xStream >> uNumberOfEntries;
            xStream.Skip(uNumberOfEntries * 8);
        }

        if (Flags & 2)
        {
            unsigned int uNumberOfEntries;
            xStream >> uNumberOfEntries;
            xStream.Skip(uNumberOfEntries * 24);
        }

        xNavHandler.m_usNumWaypoints = m_iNumWaypoints;
        xNavHandler.m_uNumConnections = uNumConnections;
        xNavHandler.m_uNumCoverpointIndices = uNumCoverpointIndices;
        xNavHandler.m_iNumCoverpoints = m_iNumCoverpoints;

        xNavHandler.m_pxWaypointStorage = pxWaypointStorage;
        xNavHandler.m_pxNavConnectionStorage = pxNavConnectionStorage;
        xNavHandler.m_pucWaypointWeights = pucWaypointWeights;
        xNavHandler.m_pxPerVertexCoverpointData = pxPerVertexCoverpointData;
        xNavHandler.m_pusCoverpointIndexStorage = pusCoverpointIndexStorage;
        xNavHandler.m_pxCoverpointStorage = pxCoverpointStorage;
        xNavHandler.m_pxWaypointTree = pxWaypointTree;

        if (m_iNumWaypoints > 0)
        {
            xNavHandler.m_bWaypointsValid = true;
            Asura_AI_Navigation_System::s_xHandler.InitialiseAStarStorage();
        }
    }
    Asura_ResourceAllocator::PopResource();

    return true;
}

bool Asura_Chunk_Navigation::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    return Process(xStream);
}
