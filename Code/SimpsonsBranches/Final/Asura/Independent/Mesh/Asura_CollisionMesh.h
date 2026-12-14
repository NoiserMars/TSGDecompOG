#ifndef ASURA_COLLISIONMESH_H
#define ASURA_COLLISIONMESH_H

// Collision object made of triangles and quads. The environment has one per module.
#include "Asura_Collision_Object.h"
#include "Asura_Vector_3.h"
#include "Asura_LOS.h"
#include "Asura_Material.h"

class Asura_Chunk_Stream;

// One collision polygon: four vertex IDs, 0xffff in the fourth for a triangle.
class Asura_CollisionMesh_Poly {
public:
    bool IsQuad() const { return m_usVertexID[3] != 0xffff; }

    unsigned short m_usVertexID[4]; // 0x00
};
typedef char AsuraCollisionMeshPolySize[sizeof(Asura_CollisionMesh_Poly) == 8 ? 1 : -1];

// Polygon collision object. Vertex and polygon tables, per-polygon flags, material IDs and material responses; falls
// back to the object's overall flags and material when a table is missing.
class Asura_CollisionMesh : public Asura_Collision_Object {
public:
    Asura_CollisionMesh(const char *&pcChunkBuffer);
    virtual ~Asura_CollisionMesh();
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    bool LOSTestPolygons(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                         const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const;
    // Line-of-sight test against the bounding sphere, rotated bounding box or polygons, depending on the input.
    virtual bool LOSTest(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                         const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const
    {
        if (pxInput->m_bBoundingSphereOnly)
        {
            return LOSTestSphere(xPosition, pxInput, pxOutput);
        }
        else
        {
            return pxInput->m_bBoundingBoxOnly ? LOSTestRotatedBB(xPosition, xOrient, pxInput, pxOutput) : LOSTestPolygons(xPosition, xOrient, pxInput, pxOutput);
        }
    }
    virtual Asura_CollisionMesh *GetMesh() const { return const_cast<Asura_CollisionMesh *>(this); }
    int GetNumVerticesInPoly(unsigned int uPoly) const { return IsQuad(uPoly) ? 4 : 3; }
    bool IsQuad(unsigned int uPoly) const { return m_pxPolys[uPoly].IsQuad(); }
    void GetVertices(Asura_Vector_3 *pxVertices, unsigned int uPoly) const
    {
        const Asura_CollisionMesh_Poly &xPoly = m_pxPolys[uPoly];
        pxVertices[0] = m_pxVertices[xPoly.m_usVertexID[0]];
        pxVertices[1] = m_pxVertices[xPoly.m_usVertexID[1]];
        pxVertices[2] = m_pxVertices[xPoly.m_usVertexID[2]];
        if (xPoly.IsQuad())
            pxVertices[3] = m_pxVertices[xPoly.m_usVertexID[3]];
    }
    // The polygon's unit normal, (v1 - v0) ^ (v2 - v0) normalised.
    void GetNormal(unsigned int uPolyIndex, Asura_Vector_3 &xOutput) const
    {
        const Asura_Vector_3 &xV0 = m_pxVertices[m_pxPolys[uPolyIndex].m_usVertexID[0]];
        const Asura_Vector_3 &xV1 = m_pxVertices[m_pxPolys[uPolyIndex].m_usVertexID[1]];
        const Asura_Vector_3 &xV2 = m_pxVertices[m_pxPolys[uPolyIndex].m_usVertexID[2]];
        xOutput = (xV1 - xV0) ^ (xV2 - xV0);
        xOutput.Normalise();
    }
    // Polygon flags (or the overall flags) plus three bits from its material's flags.
    short GetFlags(unsigned int uPolyIndex) const
    {
        unsigned short usFlags = m_pusPolygonFlags ? m_pusPolygonFlags[uPolyIndex] : m_usOverallFlags;
        unsigned int uMaterialFlags = Asura_Material_System::GetMaterialFlags(GetMaterialID(uPolyIndex));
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
    short GetMaterialID(unsigned int uPoly) const
    {
        return m_psMaterialIDs ? m_psMaterialIDs[uPoly] : m_sOverallMaterial;
    }
    virtual int FillPolyArray(int iMaxNumber, Asura_Collision_Poly *&pxPolyPtr, const Asura_Vector_3 &xPosition,
                              const Asura_Matrix_3x3 *pxOrient) const;

private:
    unsigned int m_uNumberOfVertices;             // 0x28
public:
    Asura_Vector_3 *m_pxVertices;                 // 0x2C
    unsigned int m_uNumberOfPolys;                // 0x30
    Asura_CollisionMesh_Poly *m_pxPolys;          // 0x34
    unsigned short *m_pusPolygonFlags;            // 0x38
private:
    unsigned int *m_puMaterialResponseHashIDs;    // 0x3C
public:
    short *m_psMaterialIDs;                       // 0x40
};
typedef char AsuraCollisionMeshSize[sizeof(Asura_CollisionMesh) == 68 ? 1 : -1];

#endif
