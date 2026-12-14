// Physics collision-mesh iterator: walks a collision mesh's polygons. A quad (fourth vertex ID not 0xffff) yields two
// triangles, 0,1,2 then 2,3,0. Triangle flags = the polygon's own (or the mesh's overall flags) plus three bits
// derived from its material's flags.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Physics_CollisionMesh.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Vector_3.h"
#include "Asura_Material.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Physics_CollisionMesh_Iterator::Asura_Physics_CollisionMesh_Iterator(const Asura_CollisionMesh *pxCollisionMesh)
    : m_pxCollisionMesh(pxCollisionMesh)
{
}

void Asura_Physics_CollisionMesh_Iterator::AccessFirstTri()
{
    m_uCurrentPoly = 0;
    m_bCurrentTriIsSecondInQuad = false;
}

void Asura_Physics_CollisionMesh_Iterator::AccessNextTri()
{
    if (m_uCurrentPoly < m_pxCollisionMesh->m_uNumberOfPolys) {
        if (m_pxCollisionMesh->m_pxPolys[m_uCurrentPoly].m_usVertexID[3] != 0xffff && !m_bCurrentTriIsSecondInQuad) {
            m_bCurrentTriIsSecondInQuad = true;
        } else {
            m_bCurrentTriIsSecondInQuad = false;
            m_uCurrentPoly++;
        }
    }
}

bool Asura_Physics_CollisionMesh_Iterator::GetCurrentTri(Asura_Physics_Tri &xTri) const
{
    if (m_uCurrentPoly >= m_pxCollisionMesh->m_uNumberOfPolys)
        return false;
    const Asura_CollisionMesh_Poly &xPoly = m_pxCollisionMesh->m_pxPolys[m_uCurrentPoly];
    if (!m_bCurrentTriIsSecondInQuad) {
        xTri.m_xV[0] = m_pxCollisionMesh->m_pxVertices[xPoly.m_usVertexID[0]];
        xTri.m_xV[1] = m_pxCollisionMesh->m_pxVertices[xPoly.m_usVertexID[1]];
        xTri.m_xV[2] = m_pxCollisionMesh->m_pxVertices[xPoly.m_usVertexID[2]];
    } else {
        xTri.m_xV[0] = m_pxCollisionMesh->m_pxVertices[xPoly.m_usVertexID[2]];
        xTri.m_xV[1] = m_pxCollisionMesh->m_pxVertices[xPoly.m_usVertexID[3]];
        xTri.m_xV[2] = m_pxCollisionMesh->m_pxVertices[xPoly.m_usVertexID[0]];
    }
    return true;
}

unsigned short Asura_Physics_CollisionMesh_Iterator::GetFlagsOfCurrentTri() const
{
    if (m_uCurrentPoly >= m_pxCollisionMesh->m_uNumberOfPolys)
        return 0;
    unsigned short usFlags = m_pxCollisionMesh->m_pusPolygonFlags ? m_pxCollisionMesh->m_pusPolygonFlags[m_uCurrentPoly]
                                                                   : m_pxCollisionMesh->m_usOverallFlags;
    unsigned int uMaterialFlags = Asura_Material_System::GetMaterialFlags(
        m_pxCollisionMesh->m_psMaterialIDs ? m_pxCollisionMesh->m_psMaterialIDs[m_uCurrentPoly]
                                           : m_pxCollisionMesh->m_sOverallMaterial);
    if (uMaterialFlags) {
        if (uMaterialFlags & 0x80000)
            usFlags |= 2;
        if (uMaterialFlags & 0x200000)
            usFlags |= 4;
        if (uMaterialFlags & 0x400000)
            usFlags |= 8;
    }
    return (unsigned short)usFlags;
}
