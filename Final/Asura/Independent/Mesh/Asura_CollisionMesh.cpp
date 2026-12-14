// Collision mesh: collision object with a vertex table and a polygon table (triangles, or quads whose fourth vertex ID
// isn't 0xffff), plus optional per-polygon flags, material IDs and material-response hashes. LOS: bounding sphere,
// then the box in mesh space, then every polygon (quads as triangles 0,1,2 and 2,3,0) for the nearest hit.
// FillPolyArray emits world-space triangles with normals. Older polygon flags are converted on load (before version
// 4: 0x400, 0x200, 0x20, 0x40 -> 1, 2, 4, 8; version 4: 0xf0 copied up to 0xf00).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Collision_Poly.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Material.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "RVL_Mtx.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates an array of uCount elements, or none for a zero count (as in Asura_Chunk_PhysicsEnvironment.cpp).
template <class T> static inline void NewArray(T *&rpxArray, const unsigned int &uCount)
{
    if (uCount == 0)
        rpxArray = 0;
    else
        rpxArray = new T[uCount];
}

Asura_CollisionMesh::~Asura_CollisionMesh()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_COLLISION_MESH);

    if (m_pxVertices) { delete[] m_pxVertices; m_pxVertices = 0; }
    if (m_pxPolys) { delete[] m_pxPolys; m_pxPolys = 0; }
    if (m_pusPolygonFlags) { delete[] m_pusPolygonFlags; m_pusPolygonFlags = 0; }

    if (m_psMaterialIDs) { delete[] m_psMaterialIDs; m_psMaterialIDs = 0; }
    if (m_puMaterialResponseHashIDs) { delete[] m_puMaterialResponseHashIDs; m_puMaterialResponseHashIDs = 0; }

    Asura_ResourceAllocator::PopResource();
}

Asura_CollisionMesh::Asura_CollisionMesh(const char *&pcChunkBuffer)
    : m_uNumberOfVertices(0), m_pxVertices(0), m_uNumberOfPolys(0), m_pxPolys(0), m_pusPolygonFlags(0),
      m_puMaterialResponseHashIDs(0), m_psMaterialIDs(0)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    ReadFromChunkStream(xStream);
}

void Asura_CollisionMesh::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_COLLISION_MESH);

    {
        int iVersion;
        xStream >> iVersion;

        if (iVersion >= 3) {
            unsigned int uHasFlagsArray = 0;
            unsigned int uHasMaterialArray = 0;
            unsigned int uHasMaterialResponseArray = 0;

            xStream >> m_uNumberOfVertices;
            xStream >> m_uNumberOfPolys;
            xStream >> uHasFlagsArray;
            xStream >> uHasMaterialArray;

            if (iVersion >= 9)
                xStream >> uHasMaterialResponseArray;

            xStream >> m_usOverallFlags;
            xStream >> m_sOverallMaterial;
            if (m_sOverallMaterial != -1 && m_sOverallMaterial < 1000)
                m_sOverallMaterial = Asura_Material_System::ConvertIndex(m_sOverallMaterial);

            if (iVersion >= 9)
                xStream >> m_uOverallMaterialResponse;

            xStream >> m_xBoundingBox;
            xStream >> m_fBoundingRadius;

            ResetBB();

            if (m_uNumberOfVertices) {
                NewArray(m_pxVertices, m_uNumberOfVertices);
                xStream.Read(m_uNumberOfVertices * sizeof(Asura_Vector_3), m_pxVertices);
            }

            if (m_uNumberOfPolys) {
                NewArray(m_pxPolys, m_uNumberOfPolys);
                xStream.Read(m_uNumberOfPolys * sizeof(Asura_CollisionMesh_Poly), m_pxPolys);

                if (uHasFlagsArray) {
                    NewArray(m_pusPolygonFlags, m_uNumberOfPolys);
                    xStream.Read(m_uNumberOfPolys * sizeof(unsigned short), m_pusPolygonFlags);
                }

                if (uHasMaterialArray) {
                    NewArray(m_psMaterialIDs, m_uNumberOfPolys);
                    for (unsigned int u = 0; u < m_uNumberOfPolys; u++) {
                        xStream >> m_psMaterialIDs[u];
                        if (m_psMaterialIDs[u] != -1 && m_psMaterialIDs[u] < 1000)
                            m_psMaterialIDs[u] = Asura_Material_System::ConvertIndex(m_psMaterialIDs[u]);
                    }
                }

                if (uHasMaterialResponseArray) {
                    NewArray(m_puMaterialResponseHashIDs, m_uNumberOfPolys);
                    xStream.Read(m_uNumberOfPolys * sizeof(unsigned int), m_puMaterialResponseHashIDs);
                }
            }
        }

        if (iVersion < 4) {
            if (m_pusPolygonFlags) {
                unsigned short *pusFlags = m_pusPolygonFlags;
                for (unsigned int u = 0; u < m_uNumberOfPolys; u++, pusFlags++) {
                    unsigned short usFlags = 0;
                    if (*pusFlags & 0x400) usFlags |= 1;
                    if (*pusFlags & 0x200) usFlags |= 2;
                    if (*pusFlags & 0x20) usFlags |= 4;
                    if (*pusFlags & 0x40) usFlags |= 8;
                    *pusFlags = usFlags;
                }
            }

            unsigned short usOverallFlags = 0;
            if (m_usOverallFlags & 0x400) usOverallFlags |= 1;
            if (m_usOverallFlags & 0x200) usOverallFlags |= 2;
            if (m_usOverallFlags & 0x20) usOverallFlags |= 4;
            if (m_usOverallFlags & 0x40) usOverallFlags |= 8;
            m_usOverallFlags = usOverallFlags;
        } else if (iVersion == 4) {
            if (m_pusPolygonFlags) {
                for (unsigned int u = 0; u < m_uNumberOfPolys; u++)
                    m_pusPolygonFlags[u] |= (m_pusPolygonFlags[u] & 0xf0) << 4;
            }
        }

        if (iVersion >= 8) {
            xStream.Skip(4);

            unsigned int uHasToolsFlags;
            xStream >> uHasToolsFlags;

            if (uHasToolsFlags)
                xStream.Skip(m_uNumberOfPolys * sizeof(unsigned int));
        }
    }

    Asura_ResourceAllocator::PopResource();
}

bool Asura_CollisionMesh::LOSTestPolygons(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                                          const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const
{
    unsigned int uFlagsToIgnore = pxInput->m_uPolyFlagsToIgnore;
    if (m_usOverallFlags & uFlagsToIgnore)
    {
        return false;
    }

    float fDistance;
    Asura_Vector_3 xCentre = xPosition + m_xBoundingBox.CalculateCentre() * xOrient;
    if (Asura_Maths::RayIntersectsSphere(pxInput->m_xOrigin, pxInput->m_xDirection, xCentre, m_fBoundingRadius,
                                         &fDistance, false) &&
        fDistance < pxOutput->m_fDistanceToIntersection)
    {
        Asura_Vector_3 xAlpha = pxInput->m_xOrigin;
        Asura_Vector_3 xBeta = pxInput->m_xDirection;
        xAlpha -= xPosition;

        Asura_Matrix_3x3 xMat = xOrient;
        xMat.Transpose();

        xAlpha = xAlpha * xMat;
        xBeta = xBeta * xMat;
        if (Asura_Maths::RayIntersectsBoundingBox(xAlpha, xBeta, m_xBoundingBox, &fDistance, 0, 0, 0))
        {
            if (fDistance < pxOutput->m_fDistanceToIntersection)
            {
                float fLowest = 1.0e30f;
                unsigned int uClosestPoly = 0xffffffff;

                for (unsigned int uPoly = 0; uPoly < m_uNumberOfPolys; uPoly++)
                {
                    if (uFlagsToIgnore & GetFlags(uPoly))
                        continue;

                    unsigned short v0 = m_pxPolys[uPoly].m_usVertexID[0];
                    unsigned short v1 = m_pxPolys[uPoly].m_usVertexID[1];
                    unsigned short v2 = m_pxPolys[uPoly].m_usVertexID[2];
                    unsigned short v3 = m_pxPolys[uPoly].m_usVertexID[3];

                    bool bFacingToward;
                    float fDist = Asura_Maths::RayIntersectsTri(xAlpha, xBeta, m_pxVertices[v0], m_pxVertices[v1],
                                                                m_pxVertices[v2], bFacingToward);
                    if (fDist >= 0.0f && fDist < fLowest)
                    {
                        fLowest = fDist;
                        uClosestPoly = uPoly;
                    }
                    else if (IsQuad(uPoly))
                    {
                        fDist = Asura_Maths::RayIntersectsTri(xAlpha, xBeta, m_pxVertices[v2], m_pxVertices[v3],
                                                              m_pxVertices[v0], bFacingToward);
                        if (fDist >= 0.0f && fDist < fLowest)
                        {
                            fLowest = fDist;
                            uClosestPoly = uPoly;
                        }
                    }
                }

                if (uClosestPoly != 0xffffffff && fLowest < pxOutput->m_fDistanceToIntersection)
                {
                    pxOutput->m_fDistanceToIntersection = fLowest;
                    pxOutput->m_iHitBoneID = -1;
                    pxOutput->m_iHitAttachmentID = -1;

                    pxOutput->m_usPolyFlags = GetFlags(uClosestPoly);
                    pxOutput->m_sMaterialID = GetMaterialID(uClosestPoly);

                    Asura_Vector_3 xTemp;
                    GetNormal(uClosestPoly, xTemp);
                    pxOutput->m_xNormal = xTemp * xOrient;

                    return true;
                }
            }
        }
    }

    return false;
}

int Asura_CollisionMesh::FillPolyArray(int iMaxNumber, Asura_Collision_Poly *&pxPolyPtr, const Asura_Vector_3 &xPosition,
                                       const Asura_Matrix_3x3 *pxOrient) const
{
    if (iMaxNumber <= 0)
        return 0;
    if (!pxPolyPtr)
        return 0;

    int iNumberAdded = 0;

    for (unsigned int uPoly = 0; uPoly < m_uNumberOfPolys; uPoly++)
    {
        if (iMaxNumber == iNumberAdded)
            break;

        if (GetFlags(uPoly) & 4)
            continue;

        Asura_Vector_3 axVertex[4];
        GetVertices(axVertex, uPoly);

        int iNumberOfVertices = GetNumVerticesInPoly(uPoly);
        for (int i = 0; i < iNumberOfVertices; i++)
        {
            if (pxOrient)
                axVertex[i] = axVertex[i] * *pxOrient;

            axVertex[i] += xPosition;
        }

        pxPolyPtr->Vertex[0] = axVertex[0]; pxPolyPtr->Vertex[1] = axVertex[1]; pxPolyPtr->Vertex[2] = axVertex[2];

        pxPolyPtr->Normal = (axVertex[1] - axVertex[0]) ^ (axVertex[2] - axVertex[0]);
        pxPolyPtr->Normal.Normalise();

        Asura_Vector_3 &xFirstNormal = pxPolyPtr->Normal;

        pxPolyPtr++;
        iNumberAdded++;

        if (IsQuad(uPoly))
        {
            if (iMaxNumber == iNumberAdded)
                break;

            pxPolyPtr->Vertex[0] = axVertex[2];
            pxPolyPtr->Vertex[1] = axVertex[3];
            pxPolyPtr->Vertex[2] = axVertex[0];

            pxPolyPtr->Normal = xFirstNormal;
            pxPolyPtr++;
            iNumberAdded++;
        }
    }

    return iNumberAdded;
}
