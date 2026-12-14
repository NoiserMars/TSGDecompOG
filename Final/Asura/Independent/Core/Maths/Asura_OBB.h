#ifndef ASURA_OBB_H
#define ASURA_OBB_H

#include "Asura_AMatrix3x3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Maths_Scalar.h"

// Oriented bounding box: half extents, centre, orientation. Built from an axis-aligned box; tested against another
// OBB.
class Asura_OBB {
public:
    inline Asura_OBB(const Asura_Bounding_Box &xBB, const Asura_AVector3 &xCentre);
    inline Asura_OBB(const Asura_Bounding_Box &xBB, const Asura_AVector3 &xCentre, const Asura_AMatrix3x3 &xOrientation);
    inline Asura_OBB(const Asura_Bounding_Box &xBB, const Asura_AMatrix3x3 &xOrientation);
    inline Asura_OBB(const Asura_Bounding_Box &xBB);
    // Cube of the given half size at the origin, unrotated.
    Asura_OBB(float fHalfExtent)
    {
        m_xHalfExtents = Asura_AVector3(fHalfExtent, fHalfExtent, fHalfExtent);
        m_xCentre.Zero();
        m_xOrientation.Identity();
    }
    Asura_OBB(const Asura_AVector3 &xHalfExtents, const Asura_AVector3 &xCentre, const Asura_AMatrix3x3 &xOrientation)
        : m_xHalfExtents(xHalfExtents), m_xCentre(xCentre), m_xOrientation(xOrientation)
    {
    }
    inline bool Intersects(const Asura_OBB &xOBB) const;
    inline void SetHalfExtents(const Asura_Bounding_Box &xBB);
    void SetHalfExtents(const Asura_AVector3 &xHalfExtents) { m_xHalfExtents = xHalfExtents; }
    void SetOrientation(const Asura_AMatrix3x3 &xOrientation) { m_xOrientation = xOrientation; }
    void SetCentre(const Asura_AVector3 &xCentre) { m_xCentre = xCentre; }
    const Asura_AVector3 &GetHalfExtents() const { return m_xHalfExtents; }
    float GetHalfExtentY() const { return m_xHalfExtents.GetY(); }
    const Asura_AVector3 &GetCentre() const { return m_xCentre; }
    const Asura_AMatrix3x3 &GetOrientation() const { return m_xOrientation; }
    inline void GetCentreAndHalfExtentAlongAxis(const Asura_AVector3 &xAxis, float &fCentre, float &fHalfExtent) const;
    inline void GetExtentsAlongAxis(const Asura_AVector3 &xAxis, float &fMin, float &fMax) const;
    inline void CalculateEnclosingAABB(Asura_Bounding_Box &xAABB) const;
    inline float GetMaximumHalfExtent() const;
    inline void GetPrimaryAxisAndItsRadius(Asura_AVector3 &xAxis, float &fRadius) const;
private:
    Asura_AVector3 m_xHalfExtents;                         // 0x0
    Asura_AVector3 m_xCentre;                              // 0xC
    Asura_AMatrix3x3 m_xOrientation;                       // 0x18
};
typedef char AsuraOBBSize[sizeof(Asura_OBB) == 60 ? 1 : -1];

// Longest axis, scaled by its half extent and turned by the box's orientation; plus the larger of the other two half
// extents.
inline void Asura_OBB::GetPrimaryAxisAndItsRadius(Asura_AVector3 &xAxis, float &fRadius) const
{
    if (m_xHalfExtents.GetX() > m_xHalfExtents.GetY()) {
        if (m_xHalfExtents.GetX() > m_xHalfExtents.GetZ()) {
            xAxis = Asura_AVector3(m_xHalfExtents.GetX(), 0.0f, 0.0f);
            fRadius = m_xHalfExtents.GetY() > m_xHalfExtents.GetZ() ? m_xHalfExtents.GetY() : m_xHalfExtents.GetZ();
        } else {
            xAxis = Asura_AVector3(0.0f, 0.0f, m_xHalfExtents.GetZ());
            fRadius = m_xHalfExtents.GetX() > m_xHalfExtents.GetY() ? m_xHalfExtents.GetX() : m_xHalfExtents.GetY();
        }
    } else if (m_xHalfExtents.GetY() > m_xHalfExtents.GetZ()) {
        xAxis = Asura_AVector3(0.0f, m_xHalfExtents.GetY(), 0.0f);
        fRadius = m_xHalfExtents.GetX() > m_xHalfExtents.GetZ() ? m_xHalfExtents.GetX() : m_xHalfExtents.GetZ();
    } else {
        xAxis = Asura_AVector3(0.0f, 0.0f, m_xHalfExtents.GetZ());
        fRadius = m_xHalfExtents.GetX() > m_xHalfExtents.GetY() ? m_xHalfExtents.GetX() : m_xHalfExtents.GetY();
    }
    xAxis = xAxis * m_xOrientation;
}

// Half the box's size on each axis.
inline void Asura_OBB::SetHalfExtents(const Asura_Bounding_Box &xBB)
{
    m_xHalfExtents = Asura_AVector3(xBB.MaxX - xBB.MinX, xBB.MaxY - xBB.MinY, xBB.MaxZ - xBB.MinZ);
    m_xHalfExtents *= 0.5f;
}

// Axis-aligned box placed at a position: its half extents, centre moved by the position, no rotation.
inline Asura_OBB::Asura_OBB(const Asura_Bounding_Box &xBB, const Asura_AVector3 &xCentre)
{
    SetHalfExtents(xBB);
    m_xCentre = Asura_AVector3(xBB.CalculateCentre());
    m_xCentre += xCentre;
    m_xOrientation.Identity();
}

// Axis-aligned box where it is: half extents and centre, no rotation.
inline Asura_OBB::Asura_OBB(const Asura_Bounding_Box &xBB)
{
    SetHalfExtents(xBB);
    m_xCentre = Asura_AVector3(xBB.CalculateCentre());
    m_xOrientation.Identity();
}

// Box turned by an orientation and placed at a position; centre rotated before the position is added.
inline Asura_OBB::Asura_OBB(const Asura_Bounding_Box &xBB, const Asura_AVector3 &xCentre,
                            const Asura_AMatrix3x3 &xOrientation)
{
    SetHalfExtents(xBB);
    m_xCentre = Asura_AVector3(xBB.CalculateCentre()) * xOrientation;
    m_xCentre += xCentre;
    m_xOrientation = xOrientation;
}

// Box centre and half extent projected onto an axis.
inline Asura_OBB::Asura_OBB(const Asura_Bounding_Box &xBB, const Asura_AMatrix3x3 &xOrientation)
{
    SetHalfExtents(xBB);
    m_xCentre = Asura_AVector3(xBB.CalculateCentre()) * xOrientation;
    m_xOrientation = xOrientation;
}

inline void Asura_OBB::GetCentreAndHalfExtentAlongAxis(const Asura_AVector3 &xAxis, float &fCentre,
                                                       float &fHalfExtent) const
{
    fHalfExtent = Asura_Maths::Abs(xAxis * GetOrientation().GetColumn1()) * m_xHalfExtents.GetX() +
                  Asura_Maths::Abs(xAxis * GetOrientation().GetColumn2()) * m_xHalfExtents.GetY() +
                  Asura_Maths::Abs(xAxis * GetOrientation().GetColumn3()) * m_xHalfExtents.GetZ();
    fCentre = GetCentre() * xAxis;
}

// Interval the box covers along an axis.
inline void Asura_OBB::GetExtentsAlongAxis(const Asura_AVector3 &xAxis, float &fMin, float &fMax) const
{
    float fCentre;
    float fHalfExtent;
    GetCentreAndHalfExtentAlongAxis(xAxis, fCentre, fHalfExtent);
    fMin = fCentre - fHalfExtent;
    fMax = fCentre + fHalfExtent;
}

// Separating-axis test against another box: each box's three axes and their nine cross products.
inline bool Asura_OBB::Intersects(const Asura_OBB &xOtherOBB) const
{
    const Asura_AMatrix3x3 &xA = GetOrientation();
    const Asura_AMatrix3x3 &xB = xOtherOBB.GetOrientation();
    Asura_AVector3 axAxes[15] = {
        xA.GetColumn1(),
        xA.GetColumn2(),
        xA.GetColumn3(),
        xB.GetColumn1(),
        xB.GetColumn2(),
        xB.GetColumn3(),
        xA.GetColumn1() ^ xB.GetColumn1(),
        xA.GetColumn1() ^ xB.GetColumn2(),
        xA.GetColumn1() ^ xB.GetColumn3(),
        xA.GetColumn2() ^ xB.GetColumn1(),
        xA.GetColumn2() ^ xB.GetColumn2(),
        xA.GetColumn2() ^ xB.GetColumn3(),
        xA.GetColumn3() ^ xB.GetColumn1(),
        xA.GetColumn3() ^ xB.GetColumn2(),
        xA.GetColumn3() ^ xB.GetColumn3()
    };

    for (unsigned int u = 0; u < 15; u++) {
        float fMinA;
        float fMaxA;
        float fMinB;
        float fMaxB;

        // A degenerate axis (parallel box axes) separates nothing.
        if (axAxes[u].MagnitudeSquared() < 0.01f)
            continue;

        GetExtentsAlongAxis(axAxes[u], fMinA, fMaxA);
        xOtherOBB.GetExtentsAlongAxis(axAxes[u], fMinB, fMaxB);

        if (fMaxA < fMinB || fMinA > fMaxB)
            return false;
    }

    return true;
}

// Axis-aligned box enclosing this one.
inline void Asura_OBB::CalculateEnclosingAABB(Asura_Bounding_Box &xAABB) const
{
    const float fExtentX = Asura_Maths::Abs(m_xHalfExtents.GetX() * m_xOrientation.GetColumn1().GetX()) +
                           Asura_Maths::Abs(m_xHalfExtents.GetY() * m_xOrientation.GetColumn2().GetX()) +
                           Asura_Maths::Abs(m_xHalfExtents.GetZ() * m_xOrientation.GetColumn3().GetX());
    const float fExtentY = Asura_Maths::Abs(m_xHalfExtents.GetX() * m_xOrientation.GetColumn1().GetY()) +
                           Asura_Maths::Abs(m_xHalfExtents.GetY() * m_xOrientation.GetColumn2().GetY()) +
                           Asura_Maths::Abs(m_xHalfExtents.GetZ() * m_xOrientation.GetColumn3().GetY());
    const float fExtentZ = Asura_Maths::Abs(m_xHalfExtents.GetX() * m_xOrientation.GetColumn1().GetZ()) +
                           Asura_Maths::Abs(m_xHalfExtents.GetY() * m_xOrientation.GetColumn2().GetZ()) +
                           Asura_Maths::Abs(m_xHalfExtents.GetZ() * m_xOrientation.GetColumn3().GetZ());
    xAABB.MinX = m_xCentre.GetX() - fExtentX;
    xAABB.MaxX = fExtentX + m_xCentre.GetX();
    xAABB.MinY = m_xCentre.GetY() - fExtentY;
    xAABB.MaxY = fExtentY + m_xCentre.GetY();
    xAABB.MinZ = m_xCentre.GetZ() - fExtentZ;
    xAABB.MaxZ = fExtentZ + m_xCentre.GetZ();
}

#endif
