#ifndef ASURA_COLLISION_POLY_H
#define ASURA_COLLISION_POLY_H

// Collision polygon filled in by FillPolyArray: three vertices and a normal.
#include "Asura_Vector_3.h"

// One collision triangle in world space, vertices plus normal.
class Asura_Collision_Poly {
public:
    Asura_Collision_Poly() {}
    Asura_Vector_3 Vertex[3];                   // 0x00
    Asura_Vector_3 Normal;                      // 0x24
};
typedef char AsuraCollisionPolySize[sizeof(Asura_Collision_Poly) == 48 ? 1 : -1];

#endif
