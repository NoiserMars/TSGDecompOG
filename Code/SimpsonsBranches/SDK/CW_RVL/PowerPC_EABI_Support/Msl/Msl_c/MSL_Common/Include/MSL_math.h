#ifndef MSL_MATH_H
#define MSL_MATH_H
#pragma implements_std_header("math.h")
#pragma errno_name ...

// MSL <math.h> functions the game calls: the C double forms, plus the float inlines that convert and call them.
// NOTE: declared here because the project builds with -nodefaults and cannot include the MSL header directly.
extern "C" {
double atan2(double y, double x);
double cos(double x);
double sin(double x);
double fmod(double x, double y);
double tan(double x);
double floor(double x);
double acos(double x);
double asin(double x);
double log10(double x);
inline float atan2f(float y, float x) { return (float)(atan2)((double)(y), (double)(x)); }
inline float cosf(float x) { return (float)(cos)((double)(x)); }
inline float sinf(float x) { return (float)(sin)((double)(x)); }
inline float tanf(float x) { return (float)(tan)((double)(x)); }
inline float acosf(float x) { return (float)(acos)((double)(x)); }
inline float asinf(float x) { return (float)(asin)((double)(x)); }
inline float fmodf(float x, float y) { return (float)(fmod)((double)(x), (double)(y)); }
inline float log10f(float x) { return (float)(log10)((double)(x)); }
#if defined(__GNUC__)   // the GCC source check has no CodeWarrior __fabs intrinsic
inline double fabs(double x) { return __builtin_fabs(x); }
#else
inline double fabs(double x) { return __fabs(x); }
#endif
inline float fabsf(float x) { return (float)(fabs)((double)(x)); }
}

#endif
