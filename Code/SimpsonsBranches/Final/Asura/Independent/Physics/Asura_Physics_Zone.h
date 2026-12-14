#ifndef ASURA_PHYSICS_ZONE_H
#define ASURA_PHYSICS_ZONE_H

// Physics environment. The level's collision zone is split into sectors of faces and vertices, each with its own
// face tree.
#include "Asura_AVector3.h"
#include "Asura_LBAABB_Tree.h"
#include "Asura_Material.h"

class Asura_Chunk_PhysicsEnvironment;
class Asura_Physics_EnvironmentCache;
class Asura_Collision_Object;
class Asura_Matrix_3x3;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;

// One vertex of the environment.
class Asura_Physics_Environment_Vertex {
public:
    Asura_AVector3 m_xPosition;                                           // 0x0
};
typedef char AsuraPhysicsEnvironmentVertexSize[sizeof(Asura_Physics_Environment_Vertex) == 12 ? 1 : -1];

// Environment face, up to four vertex indices.
class Asura_Physics_Environment_Face {
public:
    unsigned short m_usVertexID[4];                                       // 0x0
};
typedef char AsuraPhysicsEnvironmentFaceSize[sizeof(Asura_Physics_Environment_Face) == 8 ? 1 : -1];

// Convexity of each edge and vertex of a face.
class Asura_Physics_Environment_FaceFlags {
public:
    union {
        struct {
            unsigned char m_bEdge0IsConvex : 1;
            unsigned char m_bEdge1IsConvex : 1;
            unsigned char m_bEdge2IsConvex : 1;
            unsigned char m_bEdge3IsConvex : 1;
            unsigned char m_bVertex0IsConvex : 1;
            unsigned char m_bVertex1IsConvex : 1;
            unsigned char m_bVertex2IsConvex : 1;
            unsigned char m_bVertex3IsConvex : 1;
        };
        unsigned char m_ucFlags;
    };
};
typedef char AsuraPhysicsEnvironmentFaceFlagsSize[sizeof(Asura_Physics_Environment_FaceFlags) == 1 ? 1 : -1];

// Zone sector. Start indices of its faces, vertices, polygon flags and material IDs in the zone's tables; its face
// tree; flag for all faces sharing one polygon flag or material.
class Asura_Physics_Environment_Sector {
public:
    unsigned int m_uFaceIndexOffset;                                      // 0x0
    unsigned int m_uVertexIndexOffset;                                    // 0x4
    unsigned int m_uNumberOfFaces;                                        // 0x8
    Asura_LBAABB_Tree m_xFaceTree;                                        // 0xC
    unsigned int m_uPolygonFlagOffset;                                    // 0x2C
    unsigned int m_uMaterialIDOffset;                                     // 0x30
    union {                                                               // 0x34
        struct {
            unsigned short m_bAllFacesUseSamePolygonFlag : 1;
            unsigned short m_bAllFacesUseSameMaterialID : 1;
        };
        unsigned short m_usFlags;
    };
};
typedef char AsuraPhysicsEnvironmentSectorSize[sizeof(Asura_Physics_Environment_Sector) == 56 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Collision zone, read from the physics environment chunk.
//-----------------------------------------------------------------------------
// Sectors + their tree, faces, face flags, vertices, polygon flags, material IDs. Fills environment caches, tests
// faces against boxes, finds the polygon a line of sight hits. Static callbacks use the current search's zone/cache.
class Asura_Physics_Zone {
public:
    Asura_Physics_Zone();
    ~Asura_Physics_Zone();
    void Reset();
    bool Process(int hFile, const Asura_Chunk_PhysicsEnvironment &xChunk);
private:
    static void FillCache_SectorCallback(const unsigned int uIndex);
    static void FaceSearchCallback(const unsigned int uIndex);
public:
    bool DoesFaceIntersectAABB(const unsigned int uFaceID, const Asura_Bounding_Box &xTestBB) const;
    bool DoesFaceIntersectOBB(const unsigned int uFaceID, const Asura_Collision_Object &xTestObject, const Asura_Vector_3 xObjectPosition,
                              const Asura_Matrix_3x3 xObjectOrientation) const;
    bool FindPolyInLOS(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData);
    void FillCache(Asura_Physics_EnvironmentCache *pxCache);
    // Vertex ID: sector in the high 16 bits, vertex within the sector in the low 16.
    const Asura_AVector3 &GetVertex(unsigned int uVertexID) const
    {
        return m_pxVertices[(uVertexID & 0xFFFF) + m_pxSectors[uVertexID >> 16].m_uVertexIndexOffset].m_xPosition;
    }
    unsigned short GetFaceFlags(unsigned int uFaceID) const;
    const Asura_AVector3 &GetFaceVertex(unsigned int uFaceID, unsigned int uVertex) const;
private:
    short GetMaterialForPolygonInSector(const Asura_Physics_Environment_Sector &xSector, const unsigned int uPolygon) const;
    unsigned short GetFlagsForPolygonInSector(const Asura_Physics_Environment_Sector &xSector,
                                              const unsigned int uPolygon) const;
    static void FindPoly_SectorCallback(const unsigned int uIndex);
    static void FindPoly_PolyCallback(const unsigned int uIndex);

    static unsigned int s_uCurrentAABBSector;
    static Asura_Physics_EnvironmentCache *s_pxCurrentCache;
    static Asura_Physics_Zone *s_pxCurrentZone;

    Asura_Physics_Environment_Sector *m_pxSectors;                        // 0x0
    unsigned int m_uNumberOfSectors;                                      // 0x4
    Asura_LBAABB_Tree m_xSectorsTree;                                     // 0x8
    unsigned int m_uTotalNumberOfFaces;                                   // 0x28
    Asura_Physics_Environment_Face *m_pxFaces;                            // 0x2C
    Asura_Physics_Environment_FaceFlags *m_pxFaceFlags;                   // 0x30
    unsigned int m_uTotalNumberOfVertices;                                // 0x34
    Asura_Physics_Environment_Vertex *m_pxVertices;                       // 0x38
    unsigned int m_uTotalNumberOfPolygonFlags;                            // 0x3C
    unsigned short *m_pusPolygonFlags;                                    // 0x40
    unsigned int m_uTotalNumberOfMaterialIDs;                             // 0x44
    short *m_psMaterialIDs;                                               // 0x48
    bool m_bTreesUseOneHugeNodeArray;                                     // 0x4C
    Asura_LBAABB_Tree_Double_Node *m_pxOneHugeNodeArray;                  // 0x50
    unsigned int m_uZoneIndex;                                            // 0x54
};
typedef char AsuraPhysicsZoneSize[sizeof(Asura_Physics_Zone) == 88 ? 1 : -1];

// Physics environment: static service wrapping the one collision zone.
class Asura_Physics_Environment {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static bool FindPolyInLOS(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData);
    static void FillCache(Asura_Physics_EnvironmentCache *pxCache);
    static bool DoesFaceIntersectAABB(const Asura_AVector3 &xVertex0, const Asura_AVector3 &xVertex1,
                                      const Asura_AVector3 &xVertex2, const Asura_Bounding_Box &xBox);
    static bool DoesEdgeIntersectAABB(const Asura_AVector3 &xEdge0, const Asura_AVector3 &xEdge1,
                                      const Asura_Bounding_Box &xTestBB);
    static unsigned short GetFaceFlags(unsigned int uFaceID);
    static inline bool DoesFaceIntersectOBB(const unsigned int uFaceID, const Asura_Collision_Object &xTestObject,
                                            const Asura_Vector_3 xObjectPosition, const Asura_Matrix_3x3 xObjectOrientation);
    static const Asura_AVector3 &GetFaceVertex(unsigned int uFaceID, unsigned int uVertex);
    static inline const Asura_AVector3 &GetVertex(unsigned int uVertexID);

    static Asura_Physics_Zone s_xZone;
};

// Forwards to the zone.
inline const Asura_AVector3 &Asura_Physics_Environment::GetVertex(unsigned int uVertexID)
{
    return s_xZone.GetVertex(uVertexID);
}

// One of a face's three vertices. A quad's second triangle (face ID bit 0) uses vertices 2, 3, 0.
inline const Asura_AVector3 &Asura_Physics_Zone::GetFaceVertex(unsigned int uFaceID, unsigned int uVertex) const
{
    const unsigned int uSector = uFaceID >> 16;
    const unsigned int uPolygon = (uFaceID & 0xffff) >> 1;
    const Asura_Physics_Environment_Face &xFace = m_pxFaces[uPolygon + m_pxSectors[uSector].m_uFaceIndexOffset];
    const bool bSecondTriangle = uFaceID & 1;
    if (bSecondTriangle)
        uVertex = (uVertex == 2) ? 0 : uVertex + 2;
    return m_pxVertices[xFace.m_usVertexID[uVertex] + m_pxSectors[uSector].m_uVertexIndexOffset].m_xPosition;
}

// Per-sector lookups. A sector either shares one entry for all its faces or indexes its own run of the zone arrays.
inline short Asura_Physics_Zone::GetMaterialForPolygonInSector(const Asura_Physics_Environment_Sector &xSector,
                                                               const unsigned int uPolygon) const
{
    if (xSector.m_bAllFacesUseSameMaterialID)
        return m_psMaterialIDs[xSector.m_uMaterialIDOffset];
    return m_psMaterialIDs[xSector.m_uMaterialIDOffset + uPolygon];
}

// Polygon flags = its own + three bits from its material.
inline unsigned short Asura_Physics_Zone::GetFlagsForPolygonInSector(const Asura_Physics_Environment_Sector &xSector,
                                                                     const unsigned int uPolygon) const
{
    unsigned short usFlags;
    if (xSector.m_bAllFacesUseSamePolygonFlag)
        usFlags = m_pusPolygonFlags[xSector.m_uPolygonFlagOffset];
    else
        usFlags = m_pusPolygonFlags[xSector.m_uPolygonFlagOffset + uPolygon];
    unsigned int uMaterialFlags = Asura_Material_System::GetMaterialFlags(GetMaterialForPolygonInSector(xSector, uPolygon));
    if (uMaterialFlags) {
        if (uMaterialFlags & 0x80000)
            usFlags |= 2;
        if (uMaterialFlags & 0x200000)
            usFlags |= 4;
        if (uMaterialFlags & 0x400000)
            usFlags |= 8;
    }
    return usFlags;
}

// Face ID: sector in the high half, polygon * 2 in the low half (a quad's second triangle sets bit 0).
inline unsigned short Asura_Physics_Zone::GetFaceFlags(unsigned int uFaceID) const
{
    const unsigned int uPolygon = (uFaceID & 0xffff) >> 1;
    const Asura_Physics_Environment_Sector &xSector = m_pxSectors[uFaceID >> 16];
    return GetFlagsForPolygonInSector(xSector, uPolygon);
}

// Face flags from the environment's zone.
inline unsigned short Asura_Physics_Environment::GetFaceFlags(unsigned int uFaceID)
{
    return s_xZone.GetFaceFlags(uFaceID);
}

// Forwards to the zone.
inline const Asura_AVector3 &Asura_Physics_Environment::GetFaceVertex(unsigned int uFaceID, unsigned int uVertex)
{
    return s_xZone.GetFaceVertex(uFaceID, uVertex);
}

#endif
