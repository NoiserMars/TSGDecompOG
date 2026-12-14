#ifndef ASURA_VECTOR_2_H
#define ASURA_VECTOR_2_H

// Two-component vector.

// Reciprocal square-root estimate, straight into a float.
// NOTE: one-instruction asm block. The game never rounds this estimate, but CodeWarrior's __frsqrte builtin returns
// a double and always rounds it.
inline float AsuraVector2RsqrtEstimate(register float fValue)
{
    float fResult;
    asm volatile ("frsqrte %0, %1" : "=f"(fResult) : "f"(fValue));
    return fResult;
}
// Reciprocal square root: hardware estimate + one Newton step.
// NOTE: own helper so the 0.5 and 3.0 constants come before Magnitude's 1.0, as in the original.
inline float AsuraVector2ReciprocalSqrt(float fValue)
{
    float fEstimate = AsuraVector2RsqrtEstimate(fValue);
    return 0.5f * fEstimate * (3.0f - fValue * (fEstimate * fEstimate));
}
// Two-component vector, also readable as an array of two.
class Asura_Vector_2 {
public:
    Asura_Vector_2() {}
    Asura_Vector_2(float fX, float fY)
    {
        x = fX;
        y = fY;
    }
    Asura_Vector_2(const Asura_Vector_2 &xOther)
    {
        x = xOther.x;
        y = xOther.y;
    }
    Asura_Vector_2 operator-(const Asura_Vector_2 &xOther) const { return Asura_Vector_2(x - xOther.x, y - xOther.y); }
    Asura_Vector_2 operator+(const Asura_Vector_2 &xOther) const { return Asura_Vector_2(x + xOther.x, y + xOther.y); }
    float operator*(const Asura_Vector_2 &xOther) const { return x * xOther.x + y * xOther.y; }
    Asura_Vector_2 operator*(float fScale) const { return Asura_Vector_2(x * fScale, y * fScale); }
    Asura_Vector_2 &operator*=(float fScale)
    {
        x *= fScale;
        y *= fScale;
        return *this;
    }
    Asura_Vector_2 &operator+=(const Asura_Vector_2 &xOther)
    {
        x += xOther.x;
        y += xOther.y;
        return *this;
    }
    float MagnitudeSquared() const { return x * x + y * y; }
    float Magnitude() const
    {
        float fLengthSquared = MagnitudeSquared();
        if (fLengthSquared) {
            return 1.0f / AsuraVector2ReciprocalSqrt(fLengthSquared);
        }
        return 0.0f;
    }
    float Normalise()
    {
        float fLength = Magnitude();
        if (fLength == 0.0f) return fLength;
        float fInverse = 1.0f / fLength;
        *this *= fInverse;
        return fLength;
    }
    void Zero() { x = y = 0.0f; }
    union {
        struct {
            float x;          // 0x00
            float y;          // 0x04
        };
        float Element[2];     // 0x00
    };
};
typedef char AsuraVector2Size[sizeof(Asura_Vector_2) == 8 ? 1 : -1];

#endif
