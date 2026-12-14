#ifndef ASURA_PHYSICS_RIGIDBODYDEFINITION_H
#define ASURA_PHYSICS_RIGIDBODYDEFINITION_H

#include "Asura_AVector3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Maths.h"

class Asura_Collision_Object;
class Asura_CollisionMesh;

// Object mesh edge: normal plus two vertex indices.
class Asura_Physics_RigidBody_ObjectEdge {
public:
    // The object mesh fills the edges.
    friend class Asura_Physics_RigidBody_ObjectMesh;
    const Asura_AVector3 &GetNormal() const { return m_xNormal; }
    unsigned int GetFirstVertexIndex() const { return m_FirstVertexIndex; }
    unsigned int GetSecondVertexIndex() const { return m_SecondVertexIndex; }
private:
    Asura_AVector3 m_xNormal;                                             // 0x0
    unsigned short m_FirstVertexIndex;                                    // 0xC
    unsigned short m_SecondVertexIndex;                                   // 0xE
};
typedef char AsuraPhysicsRigidBodyObjectEdgeSize[sizeof(Asura_Physics_RigidBody_ObjectEdge) == 16 ? 1 : -1];

// Rigid body object mesh. Vertex positions + normals, edges, face normals, face vertex indices. Built as a cuboid
// from a box (or as a hexahedron).
class Asura_Physics_RigidBody_ObjectMesh {
    Asura_Physics_RigidBody_ObjectMesh() {}
public:
    static Asura_Physics_RigidBody_ObjectMesh *CreateCuboid(const Asura_Bounding_Box &xBB);
    // NOTE: unused by the game; the linker strips it.
    static Asura_Physics_RigidBody_ObjectMesh *CreateHexahedron(float fHalfWidth, float fHalfHeight);
    // Frees the mesh's arrays and the mesh.
    static void Destroy(Asura_Physics_RigidBody_ObjectMesh *pxMesh)
    {
        delete[] pxMesh->m_pxVertexPositions;
        delete[] pxMesh->m_pxVertexNormals;
        delete[] pxMesh->m_pxEdges;
        delete[] pxMesh->m_pxFaceNormals;
        delete[] pxMesh->m_pusFaceVertexIndices;
        delete pxMesh;
    }
    unsigned int GetNumberOfVertices() const { return m_uNumberOfVertices; }
    const Asura_AVector3 &GetVertexPosition(unsigned int uVertex) const { return m_pxVertexPositions[uVertex]; }
    const Asura_AVector3 &GetVertexNormal(unsigned int uVertex) const { return m_pxVertexNormals[uVertex]; }
    unsigned int GetNumberOfEdges() const { return m_uNumberOfEdges; }
    const Asura_Physics_RigidBody_ObjectEdge &GetEdge(unsigned int uEdge) const { return m_pxEdges[uEdge]; }
    unsigned int GetNumberOfFaces() const { return m_uNumberOfFaces; }
    const unsigned int GetVertexIndexOnFace(unsigned int uFace, unsigned int uVertex) const
    {
        return m_pusFaceVertexIndices[3 * uFace + uVertex];
    }
    const Asura_AVector3 &GetFaceNormal(unsigned int uFace) const { return m_pxFaceNormals[uFace]; }

    unsigned int m_uNumberOfVertices;                                     // 0x0
    Asura_AVector3 *m_pxVertexPositions;                                  // 0x4
    Asura_AVector3 *m_pxVertexNormals;                                    // 0x8
    unsigned int m_uNumberOfEdges;                                        // 0xC
    Asura_Physics_RigidBody_ObjectEdge *m_pxEdges;                        // 0x10
    unsigned int m_uNumberOfFaces;                                        // 0x14
    Asura_AVector3 *m_pxFaceNormals;                                      // 0x18
    unsigned short *m_pusFaceVertexIndices;                               // 0x1C
};
typedef char AsuraPhysicsRigidBodyObjectMeshSize[sizeof(Asura_Physics_RigidBody_ObjectMesh) == 32 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Rigid body shape, made from a collision object. Object mesh, oriented box half extents and centre
// offset, collision mesh.
//-----------------------------------------------------------------------------
class Asura_Physics_RigidBodyDefinition {
public:
    Asura_Physics_RigidBodyDefinition(const Asura_Collision_Object *pxCollisionObject);
    ~Asura_Physics_RigidBodyDefinition() { Asura_Physics_RigidBody_ObjectMesh::Destroy(m_pxObjectMesh); }
    Asura_CollisionMesh *GetCollisionMesh() const { return m_pxCollisionMesh; }
    float GetOBBHalfExtentsX() const { return m_fOBBHalfExtentsX; }
    float GetOBBHalfExtentsY() const { return m_fOBBHalfExtentsY; }
    float GetOBBHalfExtentsZ() const { return m_fOBBHalfExtentsZ; }
    const Asura_AVector3 &GetOBBCentreOffset() const { return m_xOBBCentreOffset; }
    // Longest box axis scaled by its half extent, plus the larger of the other two half extents.
    void GetSphereStackInfo(Asura_AVector3 &xAxis, float &fRadius) const
    {
        if (GetOBBHalfExtentsX() > GetOBBHalfExtentsY()) {
            if (GetOBBHalfExtentsX() > GetOBBHalfExtentsZ()) {
                xAxis = Asura_AVector3(GetOBBHalfExtentsX(), 0.0f, 0.0f);
                fRadius = GetOBBHalfExtentsY() > GetOBBHalfExtentsZ() ? GetOBBHalfExtentsY() : GetOBBHalfExtentsZ();
            } else {
                xAxis = Asura_AVector3(0.0f, 0.0f, GetOBBHalfExtentsZ());
                fRadius = GetOBBHalfExtentsX() > GetOBBHalfExtentsY() ? GetOBBHalfExtentsX() : GetOBBHalfExtentsY();
            }
        } else if (GetOBBHalfExtentsY() > GetOBBHalfExtentsZ()) {
            xAxis = Asura_AVector3(0.0f, GetOBBHalfExtentsY(), 0.0f);
            fRadius = GetOBBHalfExtentsX() > GetOBBHalfExtentsZ() ? GetOBBHalfExtentsX() : GetOBBHalfExtentsZ();
        } else {
            xAxis = Asura_AVector3(0.0f, 0.0f, GetOBBHalfExtentsZ());
            fRadius = GetOBBHalfExtentsX() > GetOBBHalfExtentsY() ? GetOBBHalfExtentsX() : GetOBBHalfExtentsY();
        }
    }
    // The largest of the box half extents.
    float GetMaximumRadius() const
    {
        float fX = m_fOBBHalfExtentsX;
        float fY = m_fOBBHalfExtentsY;
        float fRadius = fX > fY ? fX : fY;
        return fRadius > m_fOBBHalfExtentsZ ? fRadius : m_fOBBHalfExtentsZ;
    }
    // The smallest of the box half extents.
    float GetMinimumRadius() const
    {
        float fX = m_fOBBHalfExtentsX;
        float fY = m_fOBBHalfExtentsY;
        float fRadius = Asura_Maths::Min(fX, fY);
        return Asura_Maths::Min(fRadius, m_fOBBHalfExtentsZ);
    }

    Asura_Physics_RigidBody_ObjectMesh *m_pxObjectMesh;                   // 0x0
private:
    float m_fOBBHalfExtentsX;                                             // 0x4
    float m_fOBBHalfExtentsY;                                             // 0x8
    float m_fOBBHalfExtentsZ;                                             // 0xC
    Asura_AVector3 m_xOBBCentreOffset;                                    // 0x10
    Asura_CollisionMesh *m_pxCollisionMesh;                               // 0x1C
};
typedef char AsuraPhysicsRigidBodyDefinitionSize[sizeof(Asura_Physics_RigidBodyDefinition) == 32 ? 1 : -1];

#endif
