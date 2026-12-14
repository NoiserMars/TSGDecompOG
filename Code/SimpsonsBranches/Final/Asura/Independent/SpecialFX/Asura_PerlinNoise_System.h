#ifndef ASURA_PERLINNOISE_SYSTEM_H
#define ASURA_PERLINNOISE_SYSTEM_H

#include "Asura_Vector_3.h"
#include "Asura_Vector_2.h"

// Perlin noise (static service). 1D and 3D noise with its gradient, from a permutation table and gradients set up by
// Initialise.
class Asura_PerlinNoise_System {
public:
    static void Initialise();
    static float GetNoise(float fValue, float *pfGradient);
    static float GetNoise(const Asura_Vector_3 &xValue, Asura_Vector_2 *pxGradient);

private:
    static int s_aiPermutation[34];
    static Asura_Vector_3 s_axGradients[34];
    static bool s_bNoiseInitialised;
};

#endif
