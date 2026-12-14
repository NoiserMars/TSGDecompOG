#ifndef ASURA_MATRIX_3X3_H
#define ASURA_MATRIX_3X3_H

#include "Asura_Vector_3.h"
#include "MSL_math.h"

// 3x3 matrix (an orientation); named elements e11..e33 or an array.
class Asura_Matrix_3x3 {
public:
    union {
        struct {
            float e11, e12, e13;
            float e21, e22, e23;
            float e31, e32, e33;
        };
        float Element[3][3];
    };
    // Heading about the vertical axis; zero if the forward column has no horizontal part.
    float Heading() const
    {
        if (e13 == 0.0f && e33 == 0.0f) return 0.0f;
        return atan2f(e13, e33);
    }
    Asura_Vector_3 ApplyTranspose(const Asura_Vector_3 &v) const {
        return Asura_Vector_3(e11 * v.x + e21 * v.y + e31 * v.z,
                              e12 * v.x + e22 * v.y + e32 * v.z,
                              e13 * v.x + e23 * v.y + e33 * v.z);
    }
    void Transpose()
    {
        float t;
        t = e12; e12 = e21; e21 = t;
        t = e13; e13 = e31; e31 = t;
        t = e23; e23 = e32; e32 = t;
    }
    void Identity()
    {
        e11 = e22 = e33 = 1.0f;
        e12 = e13 = e21 = e23 = e31 = e32 = 0.0f;
    }
    // Defined in Asura_Maths.cpp.
    bool ApproximatelyEquals(const Asura_Matrix_3x3 &xMat, float fEpsilon) const;
    Asura_Matrix_3x3() {}
    Asura_Matrix_3x3(const Asura_Matrix_3x3 &xOtherMat)
    {
        Element[0][0] = xOtherMat.Element[0][0]; Element[0][1] = xOtherMat.Element[0][1];
        Element[0][2] = xOtherMat.Element[0][2];
        Element[1][0] = xOtherMat.Element[1][0]; Element[1][1] = xOtherMat.Element[1][1];
        Element[1][2] = xOtherMat.Element[1][2];
        Element[2][0] = xOtherMat.Element[2][0]; Element[2][1] = xOtherMat.Element[2][1];
        Element[2][2] = xOtherMat.Element[2][2];
    }
    Asura_Matrix_3x3 &operator=(const Asura_Matrix_3x3 &other)
    {
        Element[0][0] = other.Element[0][0]; Element[0][1] = other.Element[0][1]; Element[0][2] = other.Element[0][2];
        Element[1][0] = other.Element[1][0]; Element[1][1] = other.Element[1][1]; Element[1][2] = other.Element[1][2];
        Element[2][0] = other.Element[2][0]; Element[2][1] = other.Element[2][1]; Element[2][2] = other.Element[2][2];
        return *this;
    }
    Asura_Matrix_3x3(float xx, float xy, float xz, float yx, float yy, float yz, float zx, float zy, float zz)
    {
        Element[0][0] = xx; Element[0][1] = xy; Element[0][2] = xz;
        Element[1][0] = yx; Element[1][1] = yy; Element[1][2] = yz;
        Element[2][0] = zx; Element[2][1] = zy; Element[2][2] = zz;
    }
    Asura_Matrix_3x3 operator*(const Asura_Matrix_3x3 &xOther) const;
};
typedef char AsuraMatrix3x3Size[sizeof(Asura_Matrix_3x3) == 36 ? 1 : -1];
// Matrix product, computed column by column.
inline Asura_Matrix_3x3 Asura_Matrix_3x3::operator*(const Asura_Matrix_3x3 &xOther) const
{
    Asura_Matrix_3x3 xRetVal;

    xRetVal.e11 = e11 * xOther.e11 + e12 * xOther.e21 + e13 * xOther.e31;
    xRetVal.e21 = e21 * xOther.e11 + e22 * xOther.e21 + e23 * xOther.e31;
    xRetVal.e31 = e31 * xOther.e11 + e32 * xOther.e21 + e33 * xOther.e31;

    xRetVal.e12 = e11 * xOther.e12 + e12 * xOther.e22 + e13 * xOther.e32;
    xRetVal.e22 = e21 * xOther.e12 + e22 * xOther.e22 + e23 * xOther.e32;
    xRetVal.e32 = e31 * xOther.e12 + e32 * xOther.e22 + e33 * xOther.e32;

    xRetVal.e13 = e11 * xOther.e13 + e12 * xOther.e23 + e13 * xOther.e33;
    xRetVal.e23 = e21 * xOther.e13 + e22 * xOther.e23 + e23 * xOther.e33;
    xRetVal.e33 = e31 * xOther.e13 + e32 * xOther.e23 + e33 * xOther.e33;

    return xRetVal;
}
// Vector times matrix: each component is the dot product with one row.
inline Asura_Vector_3 Asura_Vector_3::operator*(const Asura_Matrix_3x3 &matrix) const
{
    Asura_Vector_3 result;
    result.x = matrix.Element[0][0] * x + matrix.Element[0][1] * y + matrix.Element[0][2] * z;
    result.y = matrix.Element[1][0] * x + matrix.Element[1][1] * y + matrix.Element[1][2] * z;
    result.z = matrix.Element[2][0] * x + matrix.Element[2][1] * y + matrix.Element[2][2] * z;
    return result;
}

#endif
