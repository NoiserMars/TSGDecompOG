#ifndef ASURA_BOUNDING_RECTANGLE_H
#define ASURA_BOUNDING_RECTANGLE_H

// 2D bounding rectangle, axis-aligned, given by min and max corners. Only the members its users need are declared.
class Asura_Bounding_Rectangle {
public:
    float MinX; // 0x00
    float MinY; // 0x04
    float MaxX; // 0x08
    float MaxY; // 0x0C

    Asura_Bounding_Rectangle() {}
    Asura_Bounding_Rectangle(const float fMinX, const float fMinY, const float fMaxX, const float fMaxY)
        : MinX(fMinX), MinY(fMinY), MaxX(fMaxX), MaxY(fMaxY) {}
};

typedef char AsuraBoundingRectangleSize[sizeof(Asura_Bounding_Rectangle) == 16 ? 1 : -1];

#endif
