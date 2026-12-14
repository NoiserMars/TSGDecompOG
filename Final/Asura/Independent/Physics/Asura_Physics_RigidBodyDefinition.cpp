// Rigid-body definition. The object mesh is the collision object's bounding box as a cuboid: eight corners with
// diagonal vertex normals (scaled by 1/sqrt(3)), twelve triangles with face normals, twelve edges whose normals bisect
// the two faces sharing them. Normals built at startup.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_RigidBodyDefinition.h"
#include "Asura_Collision_Object.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static const unsigned short g_ausCubeFaceVertices[36] = {
    0, 1, 2, 1, 3, 2,
    1, 5, 3, 5, 7, 3,
    4, 6, 7, 7, 5, 4,
    0, 2, 6, 6, 4, 0,
    2, 3, 7, 7, 6, 2,
    0, 5, 1, 0, 4, 5,
};

static Asura_AVector3 g_axCubeFaceNormals[12] = {
    Asura_AVector3(-1.0f, 0.0f, 0.0f), Asura_AVector3(-1.0f, 0.0f, 0.0f),
    Asura_AVector3(0.0f, 0.0f, 1.0f), Asura_AVector3(0.0f, 0.0f, 1.0f),
    Asura_AVector3(1.0f, 0.0f, 0.0f), Asura_AVector3(1.0f, 0.0f, 0.0f),
    Asura_AVector3(0.0f, 0.0f, -1.0f), Asura_AVector3(0.0f, 0.0f, -1.0f),
    Asura_AVector3(0.0f, 1.0f, 0.0f), Asura_AVector3(0.0f, 1.0f, 0.0f),
    Asura_AVector3(0.0f, -1.0f, 0.0f), Asura_AVector3(0.0f, -1.0f, 0.0f),
};

static unsigned char g_aucEdgeVertices[24] = {
    0, 1, 1, 3, 2, 3, 0, 2, 0, 4, 4, 6, 2, 6, 6, 7, 4, 5, 5, 7, 1, 5, 3, 7,
};

static unsigned char g_aucEdgeFaces[24] = {
    0, 10, 1, 2, 1, 8, 0, 6, 7, 11, 4, 7, 6, 9, 4, 9, 5, 11, 3, 5, 2, 10, 3, 8,
};

// Builds a hexahedron from eight corners signed -1 / 1 in CreateCuboid's vertex numbering and the twelve edges of
// g_aucEdgeVertices. The game never calls it.
Asura_Physics_RigidBody_ObjectMesh *Asura_Physics_RigidBody_ObjectMesh::CreateHexahedron(float fHalfWidth, float fHalfHeight)
{
    Asura_Physics_RigidBody_ObjectMesh *pxMesh = new Asura_Physics_RigidBody_ObjectMesh;

    pxMesh->m_uNumberOfVertices = 8;
    pxMesh->m_pxVertexPositions = new Asura_AVector3[pxMesh->m_uNumberOfVertices];
    for (unsigned int u = 0; u < pxMesh->m_uNumberOfVertices; u++) {
        float fSignX = -1.0f;
        if (u & 4)
            fSignX = 1.0f;
        float fSignY = -1.0f;
        if (u & 2)
            fSignY = 1.0f;
        float fSignZ = -1.0f;
        if (u & 1)
            fSignZ = 1.0f;
        pxMesh->m_pxVertexPositions[u].SetX(fSignX * fHalfWidth);
        pxMesh->m_pxVertexPositions[u].SetY(fSignY * fHalfHeight);
        pxMesh->m_pxVertexPositions[u].SetZ(fSignZ * fHalfWidth);
    }

    pxMesh->m_uNumberOfEdges = 12;
    pxMesh->m_pxEdges = new Asura_Physics_RigidBody_ObjectEdge[pxMesh->m_uNumberOfEdges];
    for (unsigned int u = 0; u < pxMesh->m_uNumberOfEdges; u++) {
        pxMesh->m_pxEdges[u].m_FirstVertexIndex = g_aucEdgeVertices[u * 2];
        pxMesh->m_pxEdges[u].m_SecondVertexIndex = g_aucEdgeVertices[u * 2 + 1];
    }
    return pxMesh;
}

Asura_Physics_RigidBody_ObjectMesh *Asura_Physics_RigidBody_ObjectMesh::CreateCuboid(const Asura_Bounding_Box &xBB)
{
    Asura_Physics_RigidBody_ObjectMesh *pxMesh = new Asura_Physics_RigidBody_ObjectMesh;

    pxMesh->m_uNumberOfVertices = 8;
    pxMesh->m_pxVertexPositions = new Asura_AVector3[pxMesh->m_uNumberOfVertices];
    pxMesh->m_pxVertexNormals = new Asura_AVector3[pxMesh->m_uNumberOfVertices];

    {
        unsigned int uVertex = 0;
        for (float fX = -1.0f; fX <= 1.0f; fX += 2.0f) {
            for (float fY = -1.0f; fY <= 1.0f; fY += 2.0f) {
                for (float fZ = -1.0f; fZ <= 1.0f; fZ += 2.0f) {
                    pxMesh->m_pxVertexNormals[uVertex].m_fX = 0.57735056f * fX;
                    pxMesh->m_pxVertexNormals[uVertex].m_fY = 0.57735056f * fY;
                    pxMesh->m_pxVertexNormals[uVertex].m_fZ = 0.57735056f * fZ;
                    uVertex++;
                }
            }
        }
    }

    pxMesh->m_pxVertexPositions[0].SetX(xBB.MinX);
    pxMesh->m_pxVertexPositions[0].SetY(xBB.MinY);
    pxMesh->m_pxVertexPositions[0].SetZ(xBB.MinZ);
    pxMesh->m_pxVertexPositions[1].SetX(xBB.MinX);
    pxMesh->m_pxVertexPositions[1].SetY(xBB.MinY);
    pxMesh->m_pxVertexPositions[1].SetZ(xBB.MaxZ);
    pxMesh->m_pxVertexPositions[2].SetX(xBB.MinX);
    pxMesh->m_pxVertexPositions[2].SetY(xBB.MaxY);
    pxMesh->m_pxVertexPositions[2].SetZ(xBB.MinZ);
    pxMesh->m_pxVertexPositions[3].SetX(xBB.MinX);
    pxMesh->m_pxVertexPositions[3].SetY(xBB.MaxY);
    pxMesh->m_pxVertexPositions[3].SetZ(xBB.MaxZ);
    pxMesh->m_pxVertexPositions[4].SetX(xBB.MaxX);
    pxMesh->m_pxVertexPositions[4].SetY(xBB.MinY);
    pxMesh->m_pxVertexPositions[4].SetZ(xBB.MinZ);
    pxMesh->m_pxVertexPositions[5].SetX(xBB.MaxX);
    pxMesh->m_pxVertexPositions[5].SetY(xBB.MinY);
    pxMesh->m_pxVertexPositions[5].SetZ(xBB.MaxZ);
    pxMesh->m_pxVertexPositions[6].SetX(xBB.MaxX);
    pxMesh->m_pxVertexPositions[6].SetY(xBB.MaxY);
    pxMesh->m_pxVertexPositions[6].SetZ(xBB.MinZ);
    pxMesh->m_pxVertexPositions[7].SetX(xBB.MaxX);
    pxMesh->m_pxVertexPositions[7].SetY(xBB.MaxY);
    pxMesh->m_pxVertexPositions[7].SetZ(xBB.MaxZ);

    pxMesh->m_uNumberOfFaces = 12;
    pxMesh->m_pxFaceNormals = new Asura_AVector3[pxMesh->m_uNumberOfFaces];
    pxMesh->m_pusFaceVertexIndices = new unsigned short[pxMesh->m_uNumberOfFaces * 3];
    Asura_Mem::Platform_Copy(pxMesh->m_pxFaceNormals, g_axCubeFaceNormals, pxMesh->m_uNumberOfFaces * sizeof(Asura_AVector3));
    Asura_Mem::Platform_Copy(pxMesh->m_pusFaceVertexIndices, g_ausCubeFaceVertices,
                             pxMesh->m_uNumberOfFaces * 3 * sizeof(unsigned short));

    pxMesh->m_uNumberOfEdges = 12;
    pxMesh->m_pxEdges = new Asura_Physics_RigidBody_ObjectEdge[12];
    for (unsigned int u = 0; u < pxMesh->m_uNumberOfEdges; u++) {
        pxMesh->m_pxEdges[u].m_FirstVertexIndex = g_aucEdgeVertices[u * 2];
        pxMesh->m_pxEdges[u].m_SecondVertexIndex = g_aucEdgeVertices[u * 2 + 1];
        pxMesh->m_pxEdges[u].m_xNormal =
            pxMesh->m_pxFaceNormals[g_aucEdgeFaces[u * 2]] + pxMesh->m_pxFaceNormals[g_aucEdgeFaces[u * 2 + 1]];
        pxMesh->m_pxEdges[u].m_xNormal.Normalise();
    }

    return pxMesh;
}

Asura_Physics_RigidBodyDefinition::Asura_Physics_RigidBodyDefinition(const Asura_Collision_Object *pxCollisionObject)
{
    const Asura_Bounding_Box &xBB = pxCollisionObject->GetBoundingBox();
    m_pxObjectMesh = Asura_Physics_RigidBody_ObjectMesh::CreateCuboid(xBB);
    m_fOBBHalfExtentsX = 0.5f * (xBB.MaxX - xBB.MinX);
    m_fOBBHalfExtentsY = 0.5f * (xBB.MaxY - xBB.MinY);
    m_fOBBHalfExtentsZ = 0.5f * (xBB.MaxZ - xBB.MinZ);
    m_xOBBCentreOffset = xBB.CalculateCentre();
    m_pxCollisionMesh = pxCollisionObject->GetMesh();
}
