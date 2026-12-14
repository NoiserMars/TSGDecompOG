// Perlin gradient noise over a 16-entry permutation, 1D and 3D, optional derivatives. The tables repeat their first
// 18 entries after the 16th, so index + 1 or the sum of two indices needs no wrapping.
#include "Asura_MemoryManagement_System.h"
#include "Asura_PerlinNoise_System.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Random.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_PerlinNoise_System::s_aiPermutation[34];
Asura_Vector_3 Asura_PerlinNoise_System::s_axGradients[34];
bool Asura_PerlinNoise_System::s_bNoiseInitialised;

// Permutation = shuffle of 0..15; gradients = random unit vectors (picked inside the unit ball, then normalised).
// No-op after the first call.
void Asura_PerlinNoise_System::Initialise()
{
    if (s_bNoiseInitialised)
        return;
    s_bNoiseInitialised = true;

    int i, j, k;
    for (i = 0; i < 16; ++i) {
        s_aiPermutation[i] = i;
        float fLengthSquared;
        do {
            s_axGradients[i].x = Asura_Random::GetFloat(-1.0f, 1.0f);
            s_axGradients[i].y = Asura_Random::GetFloat(-1.0f, 1.0f);
            s_axGradients[i].z = Asura_Random::GetFloat(-1.0f, 1.0f);
            fLengthSquared = s_axGradients[i].x * s_axGradients[i].x + s_axGradients[i].y * s_axGradients[i].y +
                             s_axGradients[i].z * s_axGradients[i].z;
        } while (fLengthSquared > 1.0f || fLengthSquared < 0.01f);
        float fScale = 1.0f / AsuraPlatformSqrt(fLengthSquared);
        s_axGradients[i].x *= fScale;
        s_axGradients[i].y *= fScale;
        s_axGradients[i].z *= fScale;
    }
    while (--i) {
        k = s_aiPermutation[i];
        s_aiPermutation[i] = s_aiPermutation[j = Asura_Random::GetInt(0, 15)];
        s_aiPermutation[j] = k;
    }
    for (i = 0; i < 18; ++i) {
        s_aiPermutation[16 + i] = s_aiPermutation[i];
        s_axGradients[16 + i] = s_axGradients[i];
    }
}

// One-dimensional noise at fValue. With pfGradient, also stores the noise's derivative there.
float Asura_PerlinNoise_System::GetNoise(float fValue, float *pfGradient)
{
    int iBX0;
    float fRX0, fRX1;
    float fU, fV;
    float afVec[1];
    afVec[0] = fValue;
    // Split the offset position into its lattice cell and the distances to the cell's two ends.
    {
        float fTemp = 4096.0f + afVec[0];
        int iTemp = (int)fTemp;
        iBX0 = iTemp & 15;
        fRX0 = fTemp - iTemp;
        fRX1 = fRX0 - 1.0f;
    }
    fU = fRX0 * s_axGradients[s_aiPermutation[iBX0]].x;
    fV = fRX1 * s_axGradients[s_aiPermutation[iBX0 + 1]].x;
    if (pfGradient) {
        *pfGradient = s_axGradients[s_aiPermutation[iBX0]].x * (1.0f - 9.0f * fRX0 * fRX0 + 8.0f * fRX0 * fRX0 * fRX0) -
                        s_axGradients[s_aiPermutation[iBX0 + 1]].x * (6.0f * fRX0 - 15.0f * fRX0 * fRX0 + 8.0f * fRX0 * fRX0 * fRX0);
    }
    return fU + (3.0f - 2.0f * fRX0) * (fRX0 * fRX0) * (fV - fU);
}

// Three-dimensional noise at xValue. With pxGradient, also stores the derivatives along x and y there.
float Asura_PerlinNoise_System::GetNoise(const Asura_Vector_3 &xValue, Asura_Vector_2 *pxGradient)
{
    int iBX0, iBY0, iBY1, iBZ0, iBZ1, iB00, iB10, iB01, iB11;
    float fRX0, fRX1, fRY0, fRY1, fRZ0, fRZ1, fSX, fSY, fSZ, fA, fB, fC, fD, fU, fV;
    int i, j;
    float *afVec = (float *)&xValue;
    float fAX = 0.0f;
    float fBX = 0.0f;
    float fCX = 0.0f;
    float fCY = 0.0f;
    float fDX, fDY;
    const Asura_Vector_3 *pxQ00, *pxQ01, *pxQ10, *pxQ11;

    // For each axis: the lattice cell and its neighbour, and the distances to both.
    {
        float fTemp = 4096.0f + afVec[0];
        i = (int)fTemp;
        iBX0 = i & 15;
        fRX0 = fTemp - i;
        fRX1 = fRX0 - 1.0f;
    }
    {
        float fTemp = 4096.0f + afVec[1];
        i = (int)fTemp;
        iBY0 = i & 15;
        iBY1 = iBY0 + 1;
        fRY0 = fTemp - i;
        fRY1 = fRY0 - 1.0f;
    }
    {
        float fTemp = 4096.0f + afVec[2];
        i = (int)fTemp;
        iBZ0 = i & 15;
        iBZ1 = iBZ0 + 1;
        fRZ0 = fTemp - i;
        fRZ1 = fRZ0 - 1.0f;
    }

    // Hash the cell's corners: x first, then x and y.
    i = s_aiPermutation[iBX0];
    j = s_aiPermutation[iBX0 + 1];

    iB00 = s_aiPermutation[i + iBY0];
    iB10 = s_aiPermutation[j + iBY0];
    iB01 = s_aiPermutation[i + iBY1];
    iB11 = s_aiPermutation[j + iBY1];

    // The blend weights along each axis.
    fSX = (3.0f - 2.0f * fRX0) * (fRX0 * fRX0);
    fSY = (3.0f - 2.0f * fRY0) * (fRY0 * fRY0);
    fSZ = (3.0f - 2.0f * fRZ0) * (fRZ0 * fRZ0);

    // Near z layer's four corners: each gradient dotted with the offset to its corner, blended along x then y.
    pxQ00 = &s_axGradients[iB00] + iBZ0;
    fU = fRX0 * pxQ00->x + fRY0 * pxQ00->y + fRZ0 * pxQ00->z;
    pxQ10 = &s_axGradients[iB10] + iBZ0;
    fV = fRX1 * pxQ10->x + fRY0 * pxQ10->y + fRZ0 * pxQ10->z;
    fA = fU + fSX * (fV - fU);
    if (pxGradient)
        fAX = (pxQ00->x + fSX * (pxQ10->x - pxQ00->x)) + 6.0f * fRX0 * fRX1 * (fU - fV);

    pxQ01 = &s_axGradients[iB01] + iBZ0;
    fU = fRX0 * pxQ01->x + fRY1 * pxQ01->y + fRZ0 * pxQ01->z;
    pxQ11 = &s_axGradients[iB11] + iBZ0;
    fV = fRX1 * pxQ11->x + fRY1 * pxQ11->y + fRZ0 * pxQ11->z;
    fB = fU + fSX * (fV - fU);
    if (pxGradient)
        fBX = (pxQ01->x + fSX * (pxQ11->x - pxQ01->x)) + 6.0f * fRX0 * fRX1 * (fU - fV);

    fC = fA + fSY * (fB - fA);
    if (pxGradient)
        fCX = fAX + fSY * (fBX - fAX);
    if (pxGradient)
        fCY = fSY * (pxQ01->y + fSX * (pxQ11->y - pxQ01->y)) +
              ((1.0f - fSY) * (pxQ00->y + fSX * (pxQ10->y - pxQ00->y)) + 6.0f * fRY0 * fRY1 * (fA - fB));

    // The far z layer.
    pxQ00 = &s_axGradients[iB00] + iBZ1;
    fU = fRX0 * pxQ00->x + fRY0 * pxQ00->y + fRZ1 * pxQ00->z;
    pxQ10 = &s_axGradients[iB10] + iBZ1;
    fV = fRX1 * pxQ10->x + fRY0 * pxQ10->y + fRZ1 * pxQ10->z;
    fA = fU + fSX * (fV - fU);
    if (pxGradient)
        fAX = (pxQ00->x + fSX * (pxQ10->x - pxQ00->x)) + 6.0f * fRX0 * fRX1 * (fU - fV);

    pxQ01 = &s_axGradients[iB01] + iBZ1;
    fU = fRX0 * pxQ01->x + fRY1 * pxQ01->y + fRZ1 * pxQ01->z;
    pxQ11 = &s_axGradients[iB11] + iBZ1;
    fV = fRX1 * pxQ11->x + fRY1 * pxQ11->y + fRZ1 * pxQ11->z;
    fB = fU + fSX * (fV - fU);
    if (pxGradient)
        fBX = (pxQ01->x + fSX * (pxQ11->x - pxQ01->x)) + 6.0f * fRX0 * fRX1 * (fU - fV);

    fD = fA + fSY * (fB - fA);
    if (pxGradient) {
        fDX = fAX + fSY * (fBX - fAX);
        fDY = fSY * (pxQ01->y + fSX * (pxQ11->y - pxQ01->y)) +
              ((1.0f - fSY) * (pxQ00->y + fSX * (pxQ10->y - pxQ00->y)) + 6.0f * fRY0 * fRY1 * (fA - fB));
        pxGradient->x = fCX + fSZ * (fDX - fCX);
        pxGradient->y = fCY + fSZ * (fDY - fCY);
    }
    return fC + fSZ * (fD - fC);
}
