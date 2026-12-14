#ifndef ASURA_PHYSICS_SPATIALHASH_H
#define ASURA_PHYSICS_SPATIALHASH_H

// Broadphase spatial hash. A body goes into every grid cell its bounding box touches; each cell hashes into one of
// a fixed number of buckets. Entries come from one preallocated buffer.
#include "Asura_Platform_MemoryManagement.h"

class Asura_Bounding_Box;
class Asura_OBB;
class Asura_Physics_RigidBodyInstance;
class Asura_Physics_Broadphase_Query;

// One body in one hashed grid cell.
class Asura_Physics_SpatialHash_Entry {
public:
    Asura_Physics_RigidBodyInstance *m_pxInstance;
    unsigned int m_uHash;
    Asura_Physics_SpatialHash_Entry *m_pxNextEntry;
};
typedef char AsuraPhysicsSpatialHashEntrySize[sizeof(Asura_Physics_SpatialHash_Entry) == 12 ? 1 : -1];

// Grid cell -> bodies in it.
class Asura_Physics_SpatialHash {
public:
    enum { uHASH_ENTRIES = 31 };
    enum { uBUFFER_SIZE = 0x20000 };

    Asura_Physics_SpatialHash()
    {
        for (unsigned int u = 0; u < uHASH_ENTRIES; u++)
            m_apxFirstNodes[u] = 0;
        m_pucBuffer = (unsigned char *)malloc(uBUFFER_SIZE);
        m_pucFreeMem = m_pucBuffer;
        m_fLargestObjectExtent = 0.0f;
        m_fBestGuessSpatialHashScale = 0.25f;
    }
    ~Asura_Physics_SpatialHash()
    {
        free(m_pucBuffer);
    }

    void Reset();
    void ResetBetweenLevels();
    void AddObjectWithHash(const unsigned int uHash, Asura_Physics_RigidBodyInstance *pxInstance,
                           const bool bMakePairings, const bool bAddObjectToHash);
    void AddObject(Asura_Physics_RigidBodyInstance *pxInstance, const Asura_Bounding_Box &xBoundingBox,
                   const bool bMakePairings, const bool bAddObjectToHash);
    bool TestForIntersection(const unsigned int uHash, const Asura_OBB &xOBB, int iHandleToIgnore);
    bool DoesOBBIntersectAnyObjects(const Asura_OBB &xOBB, int iHandleToIgnore);
    void BroadphaseQuery(const Asura_Bounding_Box &xAABB, Asura_Physics_Broadphase_Query *pxQuery,
                         bool bConsiderOnlyExternalControl);
    // Grid scale to suit the largest body entered so far.
    float GetBestGuessSpatialHashScale()
    {
        if (m_fLargestObjectExtent != 0.0f)
            return 1.0f / m_fLargestObjectExtent;
        return 0.25f;
    }

private:
    // The hash of one grid cell.
    unsigned int GetHash(int iX, int iY, int iZ) { return iX * 7 + iY * 503 + iZ * 24847; }

    Asura_Physics_SpatialHash_Entry *m_apxFirstNodes[uHASH_ENTRIES];    // +0
    unsigned char *m_pucFreeMem;                                        // +124
    unsigned char *m_pucBuffer;                                         // +128
    float m_fLargestObjectExtent;                                       // +132
    float m_fBestGuessSpatialHashScale;                                 // +136
};
typedef char AsuraPhysicsSpatialHashSize[sizeof(Asura_Physics_SpatialHash) == 140 ? 1 : -1];

#endif
