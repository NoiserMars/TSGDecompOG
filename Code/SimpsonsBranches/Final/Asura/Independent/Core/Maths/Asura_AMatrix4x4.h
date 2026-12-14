#ifndef ASURA_AMATRIX4X4_H
#define ASURA_AMATRIX4X4_H

// Aligned 4x4 matrix (four Asura_AVector4 columns); only the ctors its users need are declared.
#include "Asura_AVector4.h"

// 4x4 matrix as four column vectors.
class Asura_AMatrix4x4 {
public:
    Asura_AMatrix4x4() {}
    Asura_AMatrix4x4(const Asura_AVector4 &xCol1, const Asura_AVector4 &xCol2, const Asura_AVector4 &xCol3,
                     const Asura_AVector4 &xCol4)
    {
        m_xCol[0] = xCol1;
        m_xCol[1] = xCol2;
        m_xCol[2] = xCol3;
        m_xCol[3] = xCol4;
    }
    // Builds the matrix from sixteen floats, element by element.
    Asura_AMatrix4x4(float f11, float f12, float f13, float f14, float f21, float f22, float f23, float f24, float f31, float f32, float f33, float f34, float f41, float f42, float f43, float f44)
    {
        m_xCol[0].m_fX = f11;
        m_xCol[0].m_fY = f12;
        m_xCol[0].m_fZ = f13;
        m_xCol[0].m_fW = f14;
        m_xCol[1].m_fX = f21;
        m_xCol[1].m_fY = f22;
        m_xCol[1].m_fZ = f23;
        m_xCol[1].m_fW = f24;
        m_xCol[2].m_fX = f31;
        m_xCol[2].m_fY = f32;
        m_xCol[2].m_fZ = f33;
        m_xCol[2].m_fW = f34;
        m_xCol[3].m_fX = f41;
        m_xCol[3].m_fY = f42;
        m_xCol[3].m_fZ = f43;
        m_xCol[3].m_fW = f44;
    }
    Asura_AVector4 m_xCol[4];   // 0x00
};
typedef char AsuraAMatrix4x4Size[sizeof(Asura_AMatrix4x4) == 64 ? 1 : -1];

#endif
