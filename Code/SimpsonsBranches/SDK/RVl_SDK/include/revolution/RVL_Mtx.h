#ifndef RVL_MTX_H
#define RVL_MTX_H

// Revolution SDK vector types plus the paired-single vector routines the game calls.
extern "C" {
typedef struct Vec { float x, y, z; } Vec;
typedef struct Vec2 { float x, y; } Vec2;
void PSVECAdd(const Vec *a, const Vec *b, Vec *ab);
void PSVECSubtract(const Vec *a, const Vec *b, Vec *a_b);
void PSVECScale(const Vec *src, Vec *dst, float scale);
float PSVECMag(const Vec *v);
float PSVECSquareMag(const Vec *v);
float PSVECDotProduct(const Vec *a, const Vec *b);
float PSVECSquareDistance(const Vec *a, const Vec *b);
void PSVECCrossProduct(const Vec *a, const Vec *b, Vec *axb);
void PSMTXMultVec(const float (*m)[4], const Vec *src, Vec *dst);
void PSMTXMultVecSR(const float (*m)[4], const Vec *src, Vec *dst);
// 4x4 projection matrix; orthographic projection and look-at view matrix.
typedef float Mtx44[4][4];
void C_MTXOrtho(Mtx44 m, float t, float b, float l, float r, float n, float f);
void C_MTXLookAt(float (*m)[4], const Vec *camPos, const Vec *camUp, const Vec *target);
}

extern "C" void C_MTXPerspective(Mtx44 m, float fFovY, float fAspect, float n, float f);

#endif
