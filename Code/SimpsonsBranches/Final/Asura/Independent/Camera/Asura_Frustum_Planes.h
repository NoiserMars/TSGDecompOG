#ifndef ASURA_FRUSTUM_PLANES_H
#define ASURA_FRUSTUM_PLANES_H

// View frustum planes.
class Asura_AVector3;

// Set of planes, each a normal and a position along it. m_bInvalid = out of date.
class Asura_Frustum_Planes {
public:
    Asura_Frustum_Planes(const int iCount);
    virtual ~Asura_Frustum_Planes();

    bool m_bInvalid;            // 0x04
    int m_iCount;               // 0x08
    float *m_afPosition;        // 0x0C
    Asura_AVector3 *m_axNormal; // 0x10
};
typedef char AsuraFrustumPlanesSize[sizeof(Asura_Frustum_Planes) == 20 ? 1 : -1];

#endif
