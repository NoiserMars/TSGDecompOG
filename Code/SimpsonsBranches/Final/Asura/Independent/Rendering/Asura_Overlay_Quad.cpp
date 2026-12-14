// Overlay quad. Corners run clockwise from the top-left. SetRotatedRectXY lays the rect out about its centre with
// SetRectXY (inlined), then rotates each corner.
// NOTE: the corner counter is unsigned, so all X stores come before all Y stores as in the original.
#include "Asura_MemoryManagement_System.h"
#include "MSL_math.h"
#include "Asura_Overlay_Quad.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Overlay_Quad::SetRectUV(float fU, float fV, float fWidth, float fHeight)
{
    U[0] = fU;
    V[0] = fV;
    U[1] = fU + fWidth;
    V[1] = fV;
    U[2] = fU + fWidth;
    V[2] = fV + fHeight;
    U[3] = fU;
    V[3] = fV + fHeight;
}

void Asura_Overlay_Quad::SetRectXY(float fX, float fY, float fWidth, float fHeight)
{
    X[0] = fX;
    Y[0] = fY;
    X[1] = fX + fWidth;
    Y[1] = fY;
    X[2] = fX + fWidth;
    Y[2] = fY + fHeight;
    X[3] = fX;
    Y[3] = fY + fHeight;
    m_bNonRotated = true;
}

void Asura_Overlay_Quad::SetRotatedRectXY(float fX, float fY, float fWidth, float fHeight, float fTheta)
{
    float fHalfWidth = 0.5f * fWidth;
    float fHalfHeight = 0.5f * fHeight;
    float fSineTheta = sin(fTheta);
    float fCosTheta = cos(fTheta);
    SetRectXY(-fHalfWidth, -fHalfHeight, fWidth, fHeight);
    m_bNonRotated = false;
    for (unsigned int i = 0; i < 4; i++) {
        float fNewX = fX + fCosTheta * X[i] - fSineTheta * Y[i];
        float fNewY = fY + fCosTheta * Y[i] + fSineTheta * X[i];
        X[i] = fNewX;
        Y[i] = fNewY;
    }
}

void Asura_Overlay_Quad::Render(bool bResetGouraudAndRotated)
{
    Platform_Render();
    if (bResetGouraudAndRotated) {
        m_bGouraudShaded = false;
        m_bNonRotated = false;
        m_eTextureOp = ASURA_TEXTUREOP_SINGLE_PASS;
    }
}
