#ifndef ASURA_STREAM_VALUE_VIEWS_H
#define ASURA_STREAM_VALUE_VIEWS_H

// Common value types (quaternions, Euler angles, compressed quaternions) plus the vector, matrix, bounding-box and
// colour headers they go with.
#include "Asura_RGBA.h"
class Asura_Matrix_3x3;
class Asura_Vector_3;
class Asura_AVector3;
class Asura_AMatrix3x3;
class Asura_Euler_3;
// Rotation quaternion. FromMatrix, Slerp and FromRotation are defined in their own headers, included only by
// their users.
// NOTE: FromMatrix's helper table would be emitted into every file that saw its definition, so it lives in
// Asura_Quat_FromMatrix.h.
class Asura_Quat {
public:
    Asura_Quat() {}
    Asura_Quat(const Asura_Quat &xOther) : x(xOther.x), y(xOther.y), z(xOther.z), w(xOther.w) {}
    explicit Asura_Quat(const Asura_Matrix_3x3 &xMatrix);
    // Defined in Asura_Quat_Rotation.h; only its users include it.
    explicit Asura_Quat(const Asura_Euler_3 &xEuler);
    void FromEuler(const Asura_Euler_3 &e);
    float x, y, z, w;   // 0x00, 0x04, 0x08, 0x0C
    void FromMatrix(const Asura_Matrix_3x3 &xMatrix);
    void ToMatrix(Asura_Matrix_3x3 &xMatrix) const;
    void ToMatrix(Asura_AMatrix3x3 &xMatrix) const;
    void RotateVector(const Asura_Vector_3 &p, Asura_Vector_3 &result) const;
    Asura_Quat(float fX, float fY, float fZ, float fW) : x(fX), y(fY), z(fZ), w(fW) {}
    Asura_Quat operator*(float fScale) const;
    Asura_Quat operator+(const Asura_Quat &xOther) const;
    void Normalise();
    float Dot(const Asura_Quat &xOther) const;
    // Defined in Asura_Quat_ToEuler.h; only its users include it.
    void ToEuler(Asura_Euler_3 &xEuler) const;
    void Slerp(const Asura_Quat &input1, const Asura_Quat &input2, float l);
    void NLerp(const Asura_Quat &input1, const Asura_Quat &input2, float l);
    void Identity() { x = 0.0f; y = 0.0f; z = 0.0f; w = 1.0f; }
    // Inverse of a unit quaternion = vector part negated.
    void Invert() { x = -x; y = -y; z = -z; }
    // Rotates towards xInput2 from this one by fDist.
    void Slerp(const Asura_Quat &xInput2, float fDist);
    Asura_Quat ScaleRotation(float fScale) const;
    float ToRotation(Asura_Vector_3 &xAxis) const;
    float ToRotation(Asura_AVector3 &xAxis) const;
    void RotationFromAToB(const Asura_Vector_3 &xA, const Asura_Vector_3 &xB);
    void RotationFromAToB(const Asura_AVector3 &xA, const Asura_AVector3 &xB);
    void FromRotation(float angle, const Asura_Vector_3 &axis);
    Asura_Quat operator*(const Asura_Quat &q) const;
    // Exact component equality.
    bool operator==(const Asura_Quat &q) const
    {
        return x == q.x && y == q.y && z == q.z && w == q.w;
    }
    // Same rotation to within fEpsilon of the dot product; q and -q count as equal.
    bool ApproximatelyEquals(const Asura_Quat &q, float epsilon) const;
};
// Euler angles (pitch x, heading y, roll z), also readable as an array of three.
class Asura_Euler_3 {
public:
    Asura_Euler_3() {}
    Asura_Euler_3(float fX, float fY, float fZ) : x(fX), y(fY), z(fZ) {}
    Asura_Euler_3(const Asura_Euler_3 &xOther) : x(xOther.x), y(xOther.y), z(xOther.z) {}
    union {
        struct {
            float x, y, z;      // 0x00, 0x04, 0x08
        };
        float Element[3];       // 0x00
    };
    void ToMatrix(Asura_Matrix_3x3 &m) const;
    // Defined in Asura_Euler_3_FromMatrix.h; only its users include it.
    void FromMatrix(const Asura_Matrix_3x3 &m);
    Asura_Euler_3 &operator+=(const Asura_Euler_3 &xOther)
    {
        x += xOther.x;
        y += xOther.y;
        z += xOther.z;
        return *this;
    }
    Asura_Euler_3 &operator*=(float fScale)
    {
        x *= fScale;
        y *= fScale;
        z *= fScale;
        return *this;
    }
    void Zero() { x = y = z = 0.0f; }
    Asura_Euler_3 operator*(float fScale) const { return Asura_Euler_3(x * fScale, y * fScale, z * fScale); }
    Asura_Euler_3 operator-(const Asura_Euler_3 &xOther) const { return Asura_Euler_3(x - xOther.x, y - xOther.y, z - xOther.z); }
};
#include "Asura_Vector_2.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Bounding_Box.h"

// Rotates p by the quaternion (v = vector part): (v ^ p) * 2w + v * 2(v . p) + p * (w^2 - |v|^2).
inline void Asura_Quat::RotateVector(const Asura_Vector_3 &p, Asura_Vector_3 &result) const
{
    Asura_Vector_3 v(x, y, z);
    Asura_Vector_3 section1, section2, section3;
    float vMag = PSVECMag((const Vec *)&v);
    section1 = v ^ p;
    section1 *= 2.0f * w;
    section2 = v;
    section2 *= 2.0f * PSVECDotProduct((const Vec *)&v, (const Vec *)&p);
    section3 = p;
    section3 *= w * w - vMag * vMag;
    result = section1 + section2 + section3;
}

inline void Asura_Quat::ToMatrix(Asura_Matrix_3x3 &xMatrix) const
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
    xMatrix.e11 = 1.0f - (yy + zz);
    xMatrix.e21 = xy + wz;
    xMatrix.e31 = xz - wy;
    xMatrix.e12 = xy - wz;
    xMatrix.e22 = 1.0f - (xx + zz);
    xMatrix.e32 = yz + wx;
    xMatrix.e13 = xz + wy;
    xMatrix.e23 = yz - wx;
    xMatrix.e33 = 1.0f - (xx + yy);
}
// Pitch x, heading y, roll z.
inline void Asura_Euler_3::ToMatrix(Asura_Matrix_3x3 &m) const
{
    float cx = cosf(x), sx = sinf(x);
    float cy = cosf(y), sy = sinf(y);
    float cz = cosf(z), sz = sinf(z);
    m.e11 = cy * cz + sx * sy * sz;
    m.e12 = -cy * sz + sx * sy * cz;
    m.e13 = cx * sy;
    m.e21 = cx * sz;
    m.e22 = cx * cz;
    m.e23 = -sx;
    m.e31 = -sy * cz + sx * cy * sz;
    m.e32 = sy * sz + sx * cy * cz;
    m.e33 = cx * cy;
}
// Quaternion packed into one word; the format older compressed animations store.
class Asura_Comp_Quat {
public:
    void ToQuat(Asura_Quat &xQuat) const;
    unsigned int uBits;   // 0x00
};
// Quaternion packed into one word, fast format.
class Asura_Comp_Quat_Fast {
public:
    Asura_Comp_Quat_Fast() {}
    Asura_Comp_Quat_Fast(const Asura_Quat &xQuat);
    void ToQuat(Asura_Quat &xQuat) const;
    void FromQuat(const Asura_Quat &xQuat);
    unsigned int uBits;   // 0x00
};

// Layout checks
typedef char StreamRGBASize[sizeof(Asura_RGBA) == 16 ? 1 : -1];
typedef char StreamQuatSize[sizeof(Asura_Quat) == 16 ? 1 : -1];
typedef char StreamEulerSize[sizeof(Asura_Euler_3) == 12 ? 1 : -1];
typedef char StreamVector2Size[sizeof(Asura_Vector_2) == 8 ? 1 : -1];
typedef char StreamVector3Size[sizeof(Asura_Vector_3) == 12 ? 1 : -1];
typedef char StreamMatrixSize[sizeof(Asura_Matrix_3x3) == 36 ? 1 : -1];
typedef char StreamBoundsSize[sizeof(Asura_Bounding_Box) == 24 ? 1 : -1];
typedef char StreamCompQuatSize[sizeof(Asura_Comp_Quat_Fast) == 4 ? 1 : -1];
#endif
