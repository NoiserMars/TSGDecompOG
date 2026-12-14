// TSG dynamic extents (collision boxes for actors and objects). Extents handler order: shape's own dynamics
// collision, box by index, collision object of the physical object's skin, default box. Bounding-box-type funcs
// map an actor's bounding-box type to a box index; the reticle variant uses the fat-adult box for the dolphin and
// the two types after it.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Dynamic_Extents.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Collision_Box.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Shape.h"
#include "Asura_Shape_System.h"
#include "Asura_Animation_System.h"
#include "Asura_Hierarchy_Skin.h"
#include "Axon_PickupViews.h"   // Simp_ServerEntity_PhysicalObject (s_xList, FindEntity)

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The default box. Box arguments are minimum / maximum per axis (x, y, z).
Asura_Collision_Box Simp_Dynamic_Extents::s_xDefaultCollisionObject(-0.3f, 0.3f, -2.0f, 0.0f, -0.3f, 0.3f);

// The boxes chosen by index (see GetCollisionBoxFromBBType for which actor uses which).
Asura_Collision_Box Simp_Dynamic_Extents::s_axCollisionBoxes[15] = {
    Asura_Collision_Box(-0.3f, 0.3f, -1.8f, 0.0f, -0.3f, 0.3f),
    Asura_Collision_Box(-0.4f, 0.4f, -0.4f, 0.4f, -0.4f, 0.4f),
    Asura_Collision_Box(-0.05f, 0.05f, -0.05f, 0.05f, -0.05f, 0.05f),
    Asura_Collision_Box(-0.4f, 0.4f, -2.0f, 0.0f, -0.4f, 0.4f),
    Asura_Collision_Box(-0.3f, 0.3f, -2.0f, 0.0f, -0.3f, 0.3f),
    Asura_Collision_Box(-0.3f, 0.3f, -1.2f, 0.0f, -0.3f, 0.3f),
    Asura_Collision_Box(-0.3f, 0.3f, -0.35f, 0.08f, -0.2f, 0.5f),
    Asura_Collision_Box(-2.6f, 2.8f, -12.0f, 0.0f, -2.0f, 2.0f),
    Asura_Collision_Box(-1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f),
    Asura_Collision_Box(-1.2f, 1.2f, -3.6f, -0.4f, -1.6f, 1.5f),
    Asura_Collision_Box(-0.9f, 0.9f, -2.5f, 0.0f, -0.9f, 0.9f),
    Asura_Collision_Box(-0.6f, 0.6f, -2.6f, 0.0f, -0.6f, 0.6f),
    Asura_Collision_Box(-0.75f, 0.75f, -2.0f, 0.0f, -0.75f, 0.75f),
    Asura_Collision_Box(-0.7f, 0.7f, -2.0f, 0.0f, -0.7f, 0.7f),
    Asura_Collision_Box(-1.9f, 2.1f, -2.0f, 0.0f, -1.3f, 1.3f)
};

// Picks the collision object for an entity: the shape's own dynamics collision, the indexed box, the skin's
// collision object, else the default box.
const Asura_Collision_Object *Simp_Dynamic_Extents::GetCollisionObject_ExtentsHandler(int iBBIndex, unsigned int uShapeHash,
                                                                                      unsigned int uGuid)
{
    if (uShapeHash)
    {
        Asura_Shape *pxShape = Asura_Shape_System::s_xHandler.m_xShapeTree.GetDataByHash(uShapeHash, true);
        if (pxShape)
        {
            const Asura_Collision_Object *pxShapeCollObj = pxShape->GetDynamicsCollisionData();
            if (pxShapeCollObj)
                return pxShapeCollObj;
        }
    }

    if (iBBIndex >= 0 && iBBIndex < 15)
        return &s_axCollisionBoxes[iBBIndex];

    Simp_ServerEntity_PhysicalObject *pxPhysObj = Simp_ServerEntity_PhysicalObject::FindEntity(uGuid);
    if (pxPhysObj)
    {
        unsigned int uSkinID = pxPhysObj->m_uSkinID;
        if (uSkinID)
        {
            Asura_Hierarchy_Skin *pxSkin = Asura_Animation_System::s_xHandler.GetSkinByHash(uSkinID);
            if (pxSkin)
            {
                const Asura_Collision_Object *pxCollObj = pxSkin->GetCollisionObject();
                if (pxCollObj)
                    return pxCollObj;
            }
        }
    }

    return &s_xDefaultCollisionObject;
}

// Maps an actor's bounding-box type to its box index.
int Simp_Dynamic_Extents::GetCollisionBoxFromBBType(SIMP_BB_TYPE eBBType)
{
    switch (eBBType)
    {
        case SIMP_BB_TYPE_FAT_ADULT:
            return 3;
        case SIMP_BB_TYPE_SLIM_ADULT:
            return 4;
        case SIMP_BB_TYPE_KID:
            return 5;
        case SIMP_BB_TYPE_HOMERBALL:
            return 1;
        case SIMP_BB_TYPE_MAGGIE:
            return 6;
        case SIMP_BB_TYPE_LARD_LAD:
            return 14;
        case SIMP_BB_TYPE_HELIUM_HOMER:
            return 8;
        case SIMP_BB_TYPE_SELMATTY:
            return 9;
        case SIMP_BB_TYPE_GUMMI_HOMER:
            return 10;
        case SIMP_BB_TYPE_DOLPHIN:
            return 11;
        case 10:
            return 12;
        case 11:
            return 13;
    }
    return 0;
}

// GetCollisionBoxFromBBType for the targeting reticle. The dolphin and types 10 and 11 use the fat-adult box.
int Simp_Dynamic_Extents::GetReticleCollisionBoxFromBBType(SIMP_BB_TYPE eBBType)
{
    switch (eBBType)
    {
        case SIMP_BB_TYPE_FAT_ADULT:
        case SIMP_BB_TYPE_DOLPHIN:
        case 10:
        case 11:
            return 3;
        case SIMP_BB_TYPE_SLIM_ADULT:
            return 4;
        case SIMP_BB_TYPE_KID:
            return 5;
        case SIMP_BB_TYPE_HOMERBALL:
            return 1;
        case SIMP_BB_TYPE_MAGGIE:
            return 6;
        case SIMP_BB_TYPE_LARD_LAD:
            return 14;
        case SIMP_BB_TYPE_HELIUM_HOMER:
            return 8;
        case SIMP_BB_TYPE_SELMATTY:
            return 9;
        case SIMP_BB_TYPE_GUMMI_HOMER:
            return 10;
    }
    return 0;
}
