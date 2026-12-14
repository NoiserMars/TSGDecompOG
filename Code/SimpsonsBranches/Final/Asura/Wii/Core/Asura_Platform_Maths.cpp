// Wii platform maths: bounding-box distance helpers, rotated-box bounds, orientation from a direction, and the shared
// maths constants.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Bounding_Box.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// NOTE: declared here; the other shared constants are declared in Asura_Maths.h.
namespace Asura_Maths {
    extern Asura_Vector_2 ZeroVector2;
}

// The size of a box along each axis.
static inline Asura_Vector_3 CalculateExtents(const Asura_Bounding_Box &xBox)
{
    return Asura_Vector_3(xBox.MaxX - xBox.MinX, xBox.MaxY - xBox.MinY, xBox.MaxZ - xBox.MinZ);
}

// The shared maths constants.
Asura_Vector_2 Asura_Maths::ZeroVector2(0.0f, 0.0f);
Asura_Vector_3 Asura_Maths::ZeroVector3(0.0f, 0.0f, 0.0f);
Asura_Matrix_3x3 Asura_Maths::IdentityMatrix3x3(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
Asura_Quat Asura_Maths::IdentityQuat(0.0f, 0.0f, 0.0f, 1.0f);

// Squared distance between this box and another (0 when they overlap).
float Asura_Bounding_Box::GetSqdMinDistFromBB(const Asura_Bounding_Box &xBox) const
{
    float fSqdDistance = 0.0f;
    float fDelta;

    if (xBox.MaxX < MinX)
    {
        fDelta = xBox.MaxX - MinX;
        fSqdDistance += fDelta * fDelta;
    }
    else if (xBox.MinX > MaxX)
    {
        fDelta = xBox.MinX - MaxX;
        fSqdDistance += fDelta * fDelta;
    }

    if (xBox.MaxY < MinY)
    {
        fDelta = xBox.MaxY - MinY;
        fSqdDistance += fDelta * fDelta;
    }
    else if (xBox.MinY > MaxY)
    {
        fDelta = xBox.MinY - MaxY;
        fSqdDistance += fDelta * fDelta;
    }

    if (xBox.MaxZ < MinZ)
    {
        fDelta = xBox.MaxZ - MinZ;
        fSqdDistance += fDelta * fDelta;
    }
    else if (xBox.MinZ > MaxZ)
    {
        fDelta = xBox.MinZ - MaxZ;
        fSqdDistance += fDelta * fDelta;
    }

    return fSqdDistance;
}

// Squared distance from a point to this box (0 inside it).
float Asura_Bounding_Box::GetSqdMinDistFromPoint(const Asura_Vector_3 &xPoint) const
{
    float fSqdDistance = 0.0f;
    float fDelta;

    if (xPoint.x < MinX)
    {
        fDelta = xPoint.x - MinX;
        fSqdDistance += fDelta * fDelta;
    }
    else if (xPoint.x > MaxX)
    {
        fDelta = xPoint.x - MaxX;
        fSqdDistance += fDelta * fDelta;
    }

    if (xPoint.y < MinY)
    {
        fDelta = xPoint.y - MinY;
        fSqdDistance += fDelta * fDelta;
    }
    else if (xPoint.y > MaxY)
    {
        fDelta = xPoint.y - MaxY;
        fSqdDistance += fDelta * fDelta;
    }

    if (xPoint.z < MinZ)
    {
        fDelta = xPoint.z - MinZ;
        fSqdDistance += fDelta * fDelta;
    }
    else if (xPoint.z > MaxZ)
    {
        fDelta = xPoint.z - MaxZ;
        fSqdDistance += fDelta * fDelta;
    }

    return fSqdDistance;
}

// The shortest vector that moves a point into this box.
void Asura_Bounding_Box::CalcMinVectorIntoBox(const Asura_Vector_3 &xPoint, Asura_Vector_3 &xVector) const
{
    xVector.Zero();

    if (xPoint.x < MinX)
        xVector.x = MinX - xPoint.x;
    else if (xPoint.x > MaxX)
        xVector.x = MaxX - xPoint.x;

    if (xPoint.y < MinY)
        xVector.y = MinY - xPoint.y;
    else if (xPoint.y > MaxY)
        xVector.y = MaxY - xPoint.y;

    if (xPoint.z < MinZ)
        xVector.z = MinZ - xPoint.z;
    else if (xPoint.z > MaxZ)
        xVector.z = MaxZ - xPoint.z;
}

// Bounds a box turned by a matrix. Half extents = absolute projections of the box's extents; centred on the box's
// centre as is (bRotateAboutMidpoint set) or as the matrix turns it.
void Asura_Bounding_Box::FromOBB(const Asura_Bounding_Box &xOBB, const Asura_Matrix_3x3 &xOri, bool bRotateAboutMidpoint)
{
    Asura_Vector_3 xCentre = xOBB.CalculateCentre();
    Asura_Vector_3 xExtents = CalculateExtents(xOBB);

    float fHalfAABBExtentX = 0.5f * (Asura_Maths::Abs(xOri.e11 * xExtents.x) +
                                     Asura_Maths::Abs(xOri.e12 * xExtents.y) +
                                     Asura_Maths::Abs(xOri.e13 * xExtents.z));

    float fHalfAABBExtentY = 0.5f * (Asura_Maths::Abs(xOri.e21 * xExtents.x) +
                                     Asura_Maths::Abs(xOri.e22 * xExtents.y) +
                                     Asura_Maths::Abs(xOri.e23 * xExtents.z));

    float fHalfAABBExtentZ = 0.5f * (Asura_Maths::Abs(xOri.e31 * xExtents.x) +
                                     Asura_Maths::Abs(xOri.e32 * xExtents.y) +
                                     Asura_Maths::Abs(xOri.e33 * xExtents.z));

    MinX = -fHalfAABBExtentX;
    MaxX = fHalfAABBExtentX;
    MinY = -fHalfAABBExtentY;
    MaxY = fHalfAABBExtentY;
    MinZ = -fHalfAABBExtentZ;
    MaxZ = fHalfAABBExtentZ;

    if (bRotateAboutMidpoint)
        Displace(xCentre);
    else
        Displace(xCentre * xOri);
}

// Orthonormal basis with the direction as its third column. For a vertical direction the first column comes from the
// direction's y.
void Asura_Maths::OrientationFromDirection(Asura_Matrix_3x3 &Orientation, const Asura_Vector_3 &xDirection)
{
    Asura_Vector_3 XVector;
    Asura_Vector_3 YVector;
    Asura_Vector_3 ZVector = xDirection;

    ZVector.Normalise();

    if (ZVector.z == 0.0f && ZVector.x == 0.0f)
    {
        XVector.x = -ZVector.y;
        XVector.y = ZVector.x;
        XVector.z = 0.0f;
        XVector.Normalise();
        YVector = -XVector ^ ZVector;
    }
    else
    {
        XVector.x = ZVector.z;
        XVector.y = 0.0f;
        XVector.z = -ZVector.x;
        XVector.Normalise();
        YVector = -XVector ^ ZVector;
    }

    Orientation.e11 = XVector.x;
    Orientation.e21 = XVector.y;
    Orientation.e31 = XVector.z;
    Orientation.e12 = YVector.x;
    Orientation.e22 = YVector.y;
    Orientation.e32 = YVector.z;
    Orientation.e13 = ZVector.x;
    Orientation.e23 = ZVector.y;
    Orientation.e33 = ZVector.z;
}
