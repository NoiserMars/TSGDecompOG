// Dynamic extents. Taken from the project handler, else the shape's dynamics collision (mesh, or box if the shape's
// flag says so, or the LOS mesh), else the collision object of the physical object's skin, else a default
// 0.6 x 1.8 x 0.6 box.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Collision_Box.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Shape.h"
#include "Asura_Shape_System.h"
#include "Asura_Animation_System.h"
#include "Asura_Hierarchy_Skin.h"
#include "Asura_Attractor_EntityViews.h"   // Asura_ServerEntity_PhysicalObject::FindEntity

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_Collision_Box g_xDefaultBox(-0.3f, 0.3f, -1.8f, 0.0f, -0.3f, 0.3f);

const Asura_Collision_Object *(*Asura_Dynamic_Extents::s_pfnProjectHandler)(int, unsigned int, unsigned int);

const Asura_Collision_Object *Asura_Dynamic_Extents::GetCollisionObject(int iIndex, unsigned int uShapeHash, unsigned int uGuid)
{
    const Asura_Collision_Object *pxCollisionObject =
        !s_pfnProjectHandler ? 0 : s_pfnProjectHandler(iIndex, uShapeHash, uGuid);
    if (!pxCollisionObject)
        pxCollisionObject = GetCollisionObjectForShape(uShapeHash);
    if (!pxCollisionObject)
        pxCollisionObject = GetCollisionObjectForEntity(uGuid);
    if (!pxCollisionObject)
        pxCollisionObject = &g_xDefaultBox;
    return pxCollisionObject;
}

void Asura_Dynamic_Extents::SetExtentsHandler(const Asura_Collision_Object *(*pfnHandler)(int, unsigned int, unsigned int))
{
    s_pfnProjectHandler = pfnHandler;
}

inline const Asura_Collision_Object *Asura_Dynamic_Extents::GetCollisionObjectForShape(const unsigned int uShapeHash)
{
    if (!uShapeHash)
        return 0;
    Asura_Shape *pxShape = Asura_Shape_System::s_xHandler.m_xShapeTree.GetDataByHash(uShapeHash, true);
    if (!pxShape)
        return 0;
    if (pxShape->m_pxDynamicsCollisionMesh)
        return pxShape->m_pxDynamicsCollisionMesh;
    if (pxShape->m_uFlags & 1)
        return pxShape->m_pxDynamicsCollisionData;
    return pxShape->m_pxLOSCollisionData;
}

inline const Asura_Collision_Object *Asura_Dynamic_Extents::GetCollisionObjectForEntity(const unsigned int uGuid)
{
    Asura_ServerEntity_PhysicalObject *pxEntity = Asura_ServerEntity_PhysicalObject::FindEntity(uGuid);
    if (!pxEntity)
        return 0;
    if (!pxEntity->m_uSkinID)
        return 0;
    Asura_Hierarchy_Skin *pxSkin = Asura_Animation_System::s_xHandler.GetSkinByHash(pxEntity->m_uSkinID);
    return !pxSkin ? 0 : pxSkin->GetCollisionObject();
}
