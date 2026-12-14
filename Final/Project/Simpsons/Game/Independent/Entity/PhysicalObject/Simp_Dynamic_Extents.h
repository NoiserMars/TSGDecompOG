#ifndef SIMP_DYNAMIC_EXTENTS_H
#define SIMP_DYNAMIC_EXTENTS_H

#include "Simp_ActorEnums.h"      // SIMP_BB_TYPE
#include "Asura_Collision_Box.h"

class Asura_Collision_Object;

// Dynamic-extents handler; the engine calls it for an entity's collision box. Holds the bounding-box table it
// serves: each bounding-box type -> a collision box and a targeting-reticle box.
class Simp_Dynamic_Extents {
public:
    static const Asura_Collision_Object *GetCollisionObject_ExtentsHandler(int iBBIndex, unsigned int uShapeHash,
                                                                           unsigned int uGuid);
    static int GetCollisionBoxFromBBType(SIMP_BB_TYPE eBBType);
    static int GetReticleCollisionBoxFromBBType(SIMP_BB_TYPE eBBType);

    static Asura_Collision_Box s_xDefaultCollisionObject;
    static Asura_Collision_Box s_axCollisionBoxes[15];
};

#endif
