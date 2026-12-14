#ifndef ASURA_BOUNDING_BOX_H
#define ASURA_BOUNDING_BOX_H

// Axis-aligned bounding box + inline helpers.

class Asura_Vector_3;
class Asura_Matrix_3x3;

// Axis-aligned box, min and max per axis (also readable as six floats).
class Asura_Bounding_Box {
public:
    // Empties the box (minimum +1e30, maximum -1e30) so the first Set takes the point.
    inline void Reset();
    // Grows the box to include a point.
    inline void Set(const Asura_Vector_3 &xPoint);
    // Collapses the box onto one point.
    inline void SetToPoint(const Asura_Vector_3 &xPoint);
    // Moves every face outwards by an amount.
    inline void Grow(const float fAmount);
    inline bool Contains(const Asura_Vector_3 &xPoint) const;
    inline bool Contains(const Asura_Bounding_Box &xBox) const;
    inline bool Intersects(const Asura_Bounding_Box &xOther) const;
    inline bool IntersectsSphere(const Asura_Vector_3 &xCentre, const float fRadius) const;
    void Zero() { MinX = MaxX = MinY = MaxY = MinZ = MaxZ = 0.0f; }
    inline float CalculateRadius() const;
    inline bool operator==(const Asura_Bounding_Box &xOther) const;
    float GetSqdMinDistFromBB(const Asura_Bounding_Box &xBox) const;
    float GetSqdMinDistFromPoint(const Asura_Vector_3 &xPoint) const;
    void CalcMinVectorIntoBox(const Asura_Vector_3 &xPoint, Asura_Vector_3 &xVector) const;
    void FromOBB(const Asura_Bounding_Box &xOBB, const Asura_Matrix_3x3 &xOri, bool bRotateAboutMidpoint);
    inline void Displace(const Asura_Vector_3 &xOffset);
    inline Asura_Vector_3 GetMin() const;
    inline Asura_Vector_3 GetMax() const;
    inline Asura_Vector_3 CalculateCentre() const;
    // Grows the box to include another box.
    inline void Set(const Asura_Bounding_Box &xBox);
    // The product of the box's sizes on the three axes.
    inline float GetVolume() const;
    union {
        struct {
            float MinX, MaxX; // 0x00, 0x04
            float MinY, MaxY; // 0x08, 0x0C
            float MinZ, MaxZ; // 0x10, 0x14
        };
        float m_fElement[6]; // 0x00
    };
};
typedef char AsuraBoundingBoxSize[sizeof(Asura_Bounding_Box) == 24 ? 1 : -1];

#include "Asura_Vector_3.h"

inline Asura_Vector_3 Asura_Bounding_Box::GetMin() const
{
    return Asura_Vector_3(MinX, MinY, MinZ);
}

inline Asura_Vector_3 Asura_Bounding_Box::GetMax() const
{
    return Asura_Vector_3(MaxX, MaxY, MaxZ);
}

// The midpoint of each axis.
inline Asura_Vector_3 Asura_Bounding_Box::CalculateCentre() const
{
    Asura_Vector_3 xCentre;
    xCentre.x = (MinX + MaxX) / 2.0f;
    xCentre.y = (MinY + MaxY) / 2.0f;
    xCentre.z = (MinZ + MaxZ) / 2.0f;
    return xCentre;
}

inline void Asura_Bounding_Box::Grow(const float fAmount)
{
    MinX -= fAmount;
    MinY -= fAmount;
    MinZ -= fAmount;
    MaxX += fAmount;
    MaxY += fAmount;
    MaxZ += fAmount;
}

// Whether the point lies within the box on every axis.
inline bool Asura_Bounding_Box::Contains(const Asura_Vector_3 &xPoint) const
{
    if (xPoint.x >= MinX && xPoint.x <= MaxX && xPoint.y >= MinY && xPoint.y <= MaxY && xPoint.z >= MinZ &&
        xPoint.z <= MaxZ)
        return true;
    return false;
}

// Whether the other box lies within this one on every axis.
inline bool Asura_Bounding_Box::Contains(const Asura_Bounding_Box &xBox) const
{
    if (xBox.MinX >= MinX && xBox.MaxX <= MaxX && xBox.MinY >= MinY && xBox.MaxY <= MaxY && xBox.MinZ >= MinZ &&
        xBox.MaxZ <= MaxZ)
        return true;
    else
        return false;
}

// Whether the boxes overlap on every axis.
inline bool Asura_Bounding_Box::Intersects(const Asura_Bounding_Box &xOther) const
{
    if (MaxX >= xOther.MinX && MinX <= xOther.MaxX && MaxY >= xOther.MinY && MinY <= xOther.MaxY &&
        MaxZ >= xOther.MinZ && MinZ <= xOther.MaxZ)
        return true;
    return false;
}

// Whether the box overlaps the sphere's bounding box.
inline bool Asura_Bounding_Box::IntersectsSphere(const Asura_Vector_3 &centre, const float radius) const
{
    if (MaxX >= centre.x - radius && MinX <= centre.x + radius && MaxY >= centre.y - radius &&
        MinY <= centre.y + radius && MaxZ >= centre.z - radius && MinZ <= centre.z + radius)
        return true;
    return false;
}

// Half the length of the box's diagonal.
inline float Asura_Bounding_Box::CalculateRadius() const
{
    return 0.5f * Asura_Vector_3(MaxX - MinX, MaxY - MinY, MaxZ - MinZ).Magnitude();
}

// Whether both boxes have the same minima and maxima.
inline bool Asura_Bounding_Box::operator==(const Asura_Bounding_Box &xOther) const
{
    return MinX == xOther.MinX && MinY == xOther.MinY && MinZ == xOther.MinZ && MaxX == xOther.MaxX &&
           MaxY == xOther.MaxY && MaxZ == xOther.MaxZ;
}

// Moves the box by an offset.
inline void Asura_Bounding_Box::Displace(const Asura_Vector_3 &displacement)
{
    MaxX += displacement.x;
    MinX += displacement.x;
    MaxY += displacement.y;
    MinY += displacement.y;
    MaxZ += displacement.z;
    MinZ += displacement.z;
}

inline void Asura_Bounding_Box::Reset()
{
    MinX = 1.0e30f;
    MinY = 1.0e30f;
    MinZ = 1.0e30f;
    MaxX = -1.0e30f;
    MaxY = -1.0e30f;
    MaxZ = -1.0e30f;
}

inline void Asura_Bounding_Box::Set(const Asura_Vector_3 &xPoint)
{
    if (xPoint.x > MaxX)
        MaxX = xPoint.x;
    if (xPoint.y > MaxY)
        MaxY = xPoint.y;
    if (xPoint.z > MaxZ)
        MaxZ = xPoint.z;
    if (xPoint.x < MinX)
        MinX = xPoint.x;
    if (xPoint.y < MinY)
        MinY = xPoint.y;
    if (xPoint.z < MinZ)
        MinZ = xPoint.z;
}

inline void Asura_Bounding_Box::Set(const Asura_Bounding_Box &xBox)
{
    if (xBox.MaxX > MaxX)
        MaxX = xBox.MaxX;
    if (xBox.MaxY > MaxY)
        MaxY = xBox.MaxY;
    if (xBox.MaxZ > MaxZ)
        MaxZ = xBox.MaxZ;
    if (xBox.MinX < MinX)
        MinX = xBox.MinX;
    if (xBox.MinY < MinY)
        MinY = xBox.MinY;
    if (xBox.MinZ < MinZ)
        MinZ = xBox.MinZ;
}

inline float Asura_Bounding_Box::GetVolume() const
{
    float fX = MaxX - MinX;
    float fY = MaxY - MinY;
    float fZ = MaxZ - MinZ;
    return fX * fY * fZ;
}

inline void Asura_Bounding_Box::SetToPoint(const Asura_Vector_3 &xPoint)
{
    MinX = MaxX = xPoint.x;
    MinY = MaxY = xPoint.y;
    MinZ = MaxZ = xPoint.z;
}

#endif
