#ifndef ASURA_COLLISION_BOX_H
#define ASURA_COLLISION_BOX_H

// Collision object that is only its bounding box.
#include "Asura_Collision_Object.h"

// Box-shaped collision object, built from six extents or a bounding box.
class Asura_Collision_Box : public Asura_Collision_Object {
public:
    Asura_Collision_Box(float fMinX, float fMaxX, float fMinY, float fMaxY, float fMinZ, float fMaxZ);
    Asura_Collision_Box(const Asura_Bounding_Box &xBB);
    void ChangeBB(const Asura_Bounding_Box &xBB);
    virtual ~Asura_Collision_Box() {}
protected:
    // Bounding radius = distance from the box centre to its max corner.
    void CalculateRadius();
};
typedef char AsuraCollisionBoxSize[sizeof(Asura_Collision_Box) == 40 ? 1 : -1];

#endif
