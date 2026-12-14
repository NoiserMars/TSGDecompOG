#ifndef ASURA_WORLDSPACE_RECTANGLE_H
#define ASURA_WORLDSPACE_RECTANGLE_H

// Rectangle placed in the world: size, orientation, corner.
#include "Asura_Vector_2.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

// World-space rectangle: width / height, plane orientation, position of one corner.
class Asura_WorldSpace_Rectangle {
public:
    Asura_WorldSpace_Rectangle();
    Asura_Vector_3 CalculateCentre() const;
    void CalculateCorners(Asura_Vector_3 *pxCorners) const;

    Asura_Vector_2 Dimensions;                           // 0x00
    Asura_Matrix_3x3 Orientation;                        // 0x08
    Asura_Vector_3 CornerPosition;                       // 0x2C
};
typedef char AsuraWorldSpaceRectangleSize[sizeof(Asura_WorldSpace_Rectangle) == 0x38 ? 1 : -1];

#endif
