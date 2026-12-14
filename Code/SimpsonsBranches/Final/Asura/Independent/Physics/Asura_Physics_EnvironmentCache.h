#ifndef ASURA_PHYSICS_ENVIRONMENTCACHE_H
#define ASURA_PHYSICS_ENVIRONMENTCACHE_H

#include "Asura_Bounding_Box.h"

class Asura_Physics_Contact;

// Environment cache face, with its contact and the last separation plane.
class Asura_Physics_EnvironmentCache_Face {
public:
    static Asura_Physics_EnvironmentCache_Face *Create();
    static void Destroy(Asura_Physics_EnvironmentCache_Face *pxFace);

    unsigned int m_uFaceID;                                             // 0x0
    Asura_Physics_Contact *m_pxContact;                                 // 0x4
    unsigned int m_uLastSeparationPlane;                                // 0x8
    Asura_Physics_EnvironmentCache_Face *m_pxNext;                      // 0xC

private:
    Asura_Physics_EnvironmentCache_Face();
    ~Asura_Physics_EnvironmentCache_Face();
};
typedef char AsuraPhysicsEnvironmentCacheFaceSize[sizeof(Asura_Physics_EnvironmentCache_Face) == 16 ? 1 : -1];

// Environment cache edge (two vertices) with its contact.
class Asura_Physics_EnvironmentCache_Edge {
public:
    static Asura_Physics_EnvironmentCache_Edge *Create();
    static void Destroy(Asura_Physics_EnvironmentCache_Edge *pxEdge);

    unsigned int m_uEdgeVertex0ID;                                      // 0x0
    unsigned int m_uEdgeVertex1ID;                                      // 0x4
    Asura_Physics_Contact *m_pxContact;                                 // 0x8
    Asura_Physics_EnvironmentCache_Edge *m_pxNext;                      // 0xC

private:
    Asura_Physics_EnvironmentCache_Edge();
    ~Asura_Physics_EnvironmentCache_Edge();
};
typedef char AsuraPhysicsEnvironmentCacheEdgeSize[sizeof(Asura_Physics_EnvironmentCache_Edge) == 16 ? 1 : -1];

// Environment cache vertex, with its contact and the object face that last rejected it.
class Asura_Physics_EnvironmentCache_Vertex {
public:
    static Asura_Physics_EnvironmentCache_Vertex *Create();
    static void Destroy(Asura_Physics_EnvironmentCache_Vertex *pxVertex);

    unsigned int m_uVertexID;                                           // 0x0
    unsigned int m_uObjectFaceLastRejectedBy;                           // 0x4
    Asura_Physics_Contact *m_pxContact;                                 // 0x8
    Asura_Physics_EnvironmentCache_Vertex *m_pxNext;                    // 0xC

private:
    Asura_Physics_EnvironmentCache_Vertex();
    ~Asura_Physics_EnvironmentCache_Vertex();
};
typedef char AsuraPhysicsEnvironmentCacheVertexSize[sizeof(Asura_Physics_EnvironmentCache_Vertex) == 16 ? 1 : -1];

// Cache of the environment faces, edges and vertices around a bounding box, each with its contact; Update refreshes
// it. Polygons with the ignored flags are left out. Can be set to hold faces only.
class Asura_Physics_EnvironmentCache {
public:
    Asura_Physics_EnvironmentCache()
    {
        m_pxFaceList = 0;
        m_pxEdgeList = 0;
        m_pxVertexList = 0;
        Reset();
    }
    ~Asura_Physics_EnvironmentCache() { Reset(); }
    void Reset();
    void Flush();
    void Update(const Asura_Bounding_Box &xBoundingBox, const float fTolerance);
    inline unsigned short GetFlagsOfPolysToIgnore() const;
    inline void SetFlagsOfPolysToIgnore(const unsigned short usFlags);
    inline bool GetFacesOnly() const;
    inline void SetFacesOnly(const bool bFacesOnly);
    inline Asura_Physics_EnvironmentCache_Face *GetFaceList() const;
    inline Asura_Physics_EnvironmentCache_Edge *GetEdgeList() const;
    inline Asura_Physics_EnvironmentCache_Vertex *GetVertexList() const;
    inline const Asura_Bounding_Box &GetCacheBoundingBox() const;
    void AddFaceToCache(unsigned int uFaceID);
    void AddEdgeToCache(unsigned int uVertex0Index, unsigned int uVertex1Index);
    void AddVertexToCache(unsigned int uVertexID);

    static unsigned int s_uNumberOfCacheUpdates;

private:
    void PruneCache();

    Asura_Bounding_Box m_xCacheBoundingBox;                             // 0x0
    Asura_Physics_EnvironmentCache_Face *m_pxFaceList;                  // 0x18
    Asura_Physics_EnvironmentCache_Edge *m_pxEdgeList;                  // 0x1C
    Asura_Physics_EnvironmentCache_Vertex *m_pxVertexList;              // 0x20
    unsigned short m_usFlagsOfPolysToIgnore;                            // 0x24
    unsigned short m_bFacesOnly : 1;                                    // 0x26
};
typedef char AsuraPhysicsEnvironmentCacheSize[sizeof(Asura_Physics_EnvironmentCache) == 40 ? 1 : -1];

inline unsigned short Asura_Physics_EnvironmentCache::GetFlagsOfPolysToIgnore() const
{
    return m_usFlagsOfPolysToIgnore;
}

inline void Asura_Physics_EnvironmentCache::SetFlagsOfPolysToIgnore(const unsigned short usFlags)
{
    m_usFlagsOfPolysToIgnore = usFlags;
}

inline bool Asura_Physics_EnvironmentCache::GetFacesOnly() const
{
    return m_bFacesOnly;
}

inline void Asura_Physics_EnvironmentCache::SetFacesOnly(const bool bFacesOnly)
{
    m_bFacesOnly = bFacesOnly;
}

inline Asura_Physics_EnvironmentCache_Face *Asura_Physics_EnvironmentCache::GetFaceList() const
{
    return m_pxFaceList;
}

inline Asura_Physics_EnvironmentCache_Edge *Asura_Physics_EnvironmentCache::GetEdgeList() const
{
    return m_pxEdgeList;
}

inline Asura_Physics_EnvironmentCache_Vertex *Asura_Physics_EnvironmentCache::GetVertexList() const
{
    return m_pxVertexList;
}

inline const Asura_Bounding_Box &Asura_Physics_EnvironmentCache::GetCacheBoundingBox() const
{
    return m_xCacheBoundingBox;
}

#endif
