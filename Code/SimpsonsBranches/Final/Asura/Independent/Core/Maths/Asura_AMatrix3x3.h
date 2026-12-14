#ifndef ASURA_AMATRIX3X3_H
#define ASURA_AMATRIX3X3_H

// Aligned 3x3 matrix, three Asura_AVector3 columns. Only the members its users need are declared.
#include "Asura_AVector3.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Matrix_3x3.h"

// 3x3 rotation matrix stored as three column vectors.
class Asura_AMatrix3x3 {
public:
    Asura_AMatrix3x3() {}
    explicit Asura_AMatrix3x3(const Asura_Matrix_3x3 &xMatrix);
    Asura_AMatrix3x3(const Asura_AVector3 &xCol1, const Asura_AVector3 &xCol2, const Asura_AVector3 &xCol3)
        : m_xCol1(xCol1), m_xCol2(xCol2), m_xCol3(xCol3)
    {
    }
    // Builds the matrix from nine floats, one column at a time.
    Asura_AMatrix3x3(float f11, float f12, float f13, float f21, float f22, float f23, float f31, float f32, float f33)
    {
        m_xCol1 = Asura_AVector3(f11, f12, f13);
        m_xCol2 = Asura_AVector3(f21, f22, f23);
        m_xCol3 = Asura_AVector3(f31, f32, f33);
    }
    // Converts from and to the plain Asura_Matrix_3x3.
    inline void FromMat3(const Asura_Matrix_3x3 &xMat3);
    inline void ToMat3(Asura_Matrix_3x3 &xMat3) const;
    // Sets the matrix to the identity.
    void Identity()
    {
        m_xCol1 = Asura_AVector3(1.0f, 0.0f, 0.0f);
        m_xCol2 = Asura_AVector3(0.0f, 1.0f, 0.0f);
        m_xCol3 = Asura_AVector3(0.0f, 0.0f, 1.0f);
    }
    Asura_AVector3 GetColumn1() const { return m_xCol1; }
    Asura_AVector3 GetColumn2() const { return m_xCol2; }
    Asura_AVector3 GetColumn3() const { return m_xCol3; }
    // The column by index: 0, 1 or 2.
    Asura_AVector3 GetColumn(const unsigned int uColumn) const
    {
        switch (uColumn) {
        case 0: return m_xCol1;
        case 1: return m_xCol2;
        default: return m_xCol3;
        }
    }
    float GetElement(const unsigned int uRow, const unsigned int uColumn) const { return GetColumn(uColumn).GetElement(uRow); }
    // Transforms a vector by the matrix.
    void Apply(const Asura_AVector3 &xVector, Asura_AVector3 &xResult) const
    {
        xResult.SetX(GetElement(0, 0) * xVector.GetX() + GetElement(0, 1) * xVector.GetY() + GetElement(0, 2) * xVector.GetZ());
        xResult.SetY(GetElement(1, 0) * xVector.GetX() + GetElement(1, 1) * xVector.GetY() + GetElement(1, 2) * xVector.GetZ());
        xResult.SetZ(GetElement(2, 0) * xVector.GetX() + GetElement(2, 1) * xVector.GetY() + GetElement(2, 2) * xVector.GetZ());
    }
    // Transforms each column of a matrix by this one.
    void Apply(const Asura_AMatrix3x3 &xMatrix, Asura_AMatrix3x3 &xResult) const;
    // Swaps the matrix with its transpose in place.
    void Transpose()
    {
        float f = m_xCol1.GetY();
        m_xCol1.SetY(m_xCol2.GetX());
        m_xCol2.SetX(f);

        f = m_xCol1.GetZ();
        m_xCol1.SetZ(m_xCol3.GetX());
        m_xCol3.SetX(f);

        f = m_xCol2.GetZ();
        m_xCol2.SetZ(m_xCol3.GetY());
        m_xCol3.SetY(f);
    }
    void Zero()
    {
        m_xCol1.Zero();
        m_xCol2.Zero();
        m_xCol3.Zero();
    }
    void SetColumn1(const Asura_AVector3 &xColumn) { m_xCol1 = xColumn; }
    void SetColumn2(const Asura_AVector3 &xColumn) { m_xCol2 = xColumn; }
    void SetColumn3(const Asura_AVector3 &xColumn) { m_xCol3 = xColumn; }
    // The cross-product matrix of a vector.
    void Tilde(const Asura_AVector3 &xVector)
    {
        m_xCol1 = Asura_AVector3(0.0f, xVector.GetZ(), -xVector.GetY());
        m_xCol2 = Asura_AVector3(-xVector.GetZ(), 0.0f, xVector.GetX());
        m_xCol3 = Asura_AVector3(xVector.GetY(), -xVector.GetX(), 0.0f);
    }
    // Adds another matrix, column by column.
    void Add(const Asura_AMatrix3x3 &xM)
    {
        m_xCol1 += xM.m_xCol1;
        m_xCol2 += xM.m_xCol2;
        m_xCol3 += xM.m_xCol3;
    }
    // Makes the columns orthonormal again, keeping the second column's direction.
    void Orthogonalise()
    {
        m_xCol2.Normalise();
        m_xCol3 -= m_xCol2 * (m_xCol3 * m_xCol2);
        m_xCol3.Normalise();
        m_xCol1 = m_xCol2 ^ m_xCol3;
    }
    // The vector transformed by the matrix's transpose (the inverse of a rotation).
    inline Asura_AVector3 ApplyTranspose(const Asura_AVector3 &xVector) const;
    Asura_AVector3 m_xCol1;     // 0x00
    Asura_AVector3 m_xCol2;     // 0x0C
    Asura_AVector3 m_xCol3;     // 0x18
};
typedef char AsuraAMatrix3x3Size[sizeof(Asura_AMatrix3x3) == 36 ? 1 : -1];

// Each column takes one column of the plain matrix (its e1n, e2n, e3n).
inline void Asura_AMatrix3x3::FromMat3(const Asura_Matrix_3x3 &xMat3)
{
    m_xCol1 = Asura_AVector3(xMat3.e11, xMat3.e21, xMat3.e31);
    m_xCol2 = Asura_AVector3(xMat3.e12, xMat3.e22, xMat3.e32);
    m_xCol3 = Asura_AVector3(xMat3.e13, xMat3.e23, xMat3.e33);
}

// Each row of the plain matrix takes one element of every column.
inline void Asura_AMatrix3x3::ToMat3(Asura_Matrix_3x3 &xMat3) const
{
    xMat3.e11 = GetElement(0, 0);
    xMat3.e12 = GetElement(0, 1);
    xMat3.e13 = GetElement(0, 2);
    xMat3.e21 = GetElement(1, 0);
    xMat3.e22 = GetElement(1, 1);
    xMat3.e23 = GetElement(1, 2);
    xMat3.e31 = GetElement(2, 0);
    xMat3.e32 = GetElement(2, 1);
    xMat3.e33 = GetElement(2, 2);
}

// The vector transformed by the matrix.
inline Asura_AVector3 operator*(const Asura_AVector3 &xVector, const Asura_AMatrix3x3 &xMatrix)
{
    Asura_AVector3 xResult;
    xMatrix.Apply(xVector, xResult);
    return xResult;
}

inline Asura_AVector3 Asura_AMatrix3x3::ApplyTranspose(const Asura_AVector3 &xVec) const
{
    Asura_AMatrix3x3 xTranspose(*this);
    xTranspose.Transpose();
    return xVec * xTranspose;
}

inline void Asura_AMatrix3x3::Apply(const Asura_AMatrix3x3 &xMatrix, Asura_AMatrix3x3 &xResult) const
{
    xResult = Asura_AMatrix3x3(xMatrix.m_xCol1 * *this, xMatrix.m_xCol2 * *this, xMatrix.m_xCol3 * *this);
}

// The matrix product: each column of the first matrix transformed by the second.
inline Asura_AMatrix3x3 operator*(const Asura_AMatrix3x3 &xMatrix, const Asura_AMatrix3x3 &xOther)
{
    Asura_AMatrix3x3 xResult;
    xOther.Apply(xMatrix, xResult);
    return xResult;
}

// Builds the rotation matrix of the (unit) quaternion, one column at a time.
inline void Asura_Quat::ToMatrix(Asura_AMatrix3x3 &xMatrix) const
{
    float s = 2.0f;
    float xs = x * s;
    float ys = y * s;
    float zs = z * s;
    float wx = w * xs;
    float wy = w * ys;
    float wz = w * zs;
    float xx = x * xs;
    float xy = x * ys;
    float xz = x * zs;
    float yy = y * ys;
    float yz = y * zs;
    float zz = z * zs;
    xMatrix.m_xCol1 = Asura_AVector3(1.0f - (yy + zz), xy + wz, xz - wy);
    xMatrix.m_xCol2 = Asura_AVector3(xy - wz, 1.0f - (xx + zz), yz + wx);
    xMatrix.m_xCol3 = Asura_AVector3(xz + wy, yz - wx, 1.0f - (xx + yy));
}

#endif
