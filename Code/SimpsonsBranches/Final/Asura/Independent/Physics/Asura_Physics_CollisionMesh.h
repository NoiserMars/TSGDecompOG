#ifndef ASURA_PHYSICS_COLLISIONMESH_H
#define ASURA_PHYSICS_COLLISIONMESH_H

#include "Asura_AVector3.h"

class Asura_CollisionMesh;
class Asura_AMatrix3x3;

// Collision mesh triangle as the physics sees it.
class Asura_Physics_Tri {
public:
    Asura_Physics_Tri() {}
    Asura_Physics_Tri(const unsigned int uFaceID);
    void Transform(const Asura_AMatrix3x3 &xOri, const Asura_AVector3 &xPos);
    // Face normal, unnormalised: cross product of the edges from vertex 0.
    void GetUnnormalisedNormal(Asura_AVector3 &xNormal) const { xNormal = (m_xV[1] - m_xV[0]) ^ (m_xV[2] - m_xV[0]); }
    // Unit face normal.
    void GetNormal(Asura_AVector3 &xNormal) const
    {
        xNormal = (m_xV[1] - m_xV[0]) ^ (m_xV[2] - m_xV[0]);
        xNormal.Normalise();
    }
    unsigned int GetSupportFeature(Asura_AVector3 *pxSupportPoints, const Asura_AVector3 &xAxis) const;
    // Edges, each from one vertex to the next.
    void GetEdge0(Asura_AVector3 &xEdge) const { xEdge = m_xV[1] - m_xV[0]; }
    void GetEdge1(Asura_AVector3 &xEdge) const { xEdge = m_xV[2] - m_xV[1]; }
    void GetEdge2(Asura_AVector3 &xEdge) const { xEdge = m_xV[0] - m_xV[2]; }
    // Average of the vertices.
    Asura_AVector3 GetCentre() const
    {
        Asura_AVector3 xCentre;
        xCentre = (m_xV[0] + m_xV[1] + m_xV[2]) * (1.0f / 3.0f);
        return xCentre;
    }
    // Middle of the interval the triangle covers along an axis, and half its length.
    void GetCentreAndHalfExtentAlongAxis(const Asura_AVector3 &xAxis, float &fCentre, float &fHalfExtent) const
    {
        float fDot0 = m_xV[0] * xAxis;
        float fDot1 = m_xV[1] * xAxis;
        float fDot2 = m_xV[2] * xAxis;
        float fMin;
        float fMax;
        if (fDot0 > fDot1) {
            fMin = fDot1;
            fMax = fDot0;
        } else {
            fMin = fDot0;
            fMax = fDot1;
        }
        fMin = (fMin < fDot2) ? fMin : fDot2;
        fMax = (fMax > fDot2) ? fMax : fDot2;
        fCentre = 0.5f * (fMax + fMin);
        fHalfExtent = fMax - fCentre;
    }

    Asura_AVector3 m_xV[3];
};
typedef char AsuraPhysicsTriSize[sizeof(Asura_Physics_Tri) == 36 ? 1 : -1];

// Walks a collision mesh's triangles; a quad polygon gives two.
class Asura_Physics_CollisionMesh_Iterator {
public:
    Asura_Physics_CollisionMesh_Iterator(const Asura_CollisionMesh *pxCollisionMesh);
    ~Asura_Physics_CollisionMesh_Iterator() {}
    void AccessFirstTri();
    void AccessNextTri();
    bool GetCurrentTri(Asura_Physics_Tri &xTri) const;
    unsigned short GetFlagsOfCurrentTri() const;

private:
    unsigned int m_uCurrentPoly;
    bool m_bCurrentTriIsSecondInQuad;
    const Asura_CollisionMesh *m_pxCollisionMesh;
};
typedef char AsuraPhysicsCollisionMeshIteratorSize[sizeof(Asura_Physics_CollisionMesh_Iterator) == 12 ? 1 : -1];

#endif
