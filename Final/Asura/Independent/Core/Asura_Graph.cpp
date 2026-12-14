// Graph value helpers for float and vector graphs. Clamping keeps the value or replaces it with the bound, and always
// stores the result.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Graph.h"
#include "Asura_Vector_3.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> float Asura_Graph<float>::GetZeroElement() const
{
    return 0.0f;
}

template <> void Asura_Graph<float>::ClampToMinimum(float &fValue, float fMinimum) const
{
    fValue = (fValue > fMinimum) ? fValue : fMinimum;
}

template <> void Asura_Graph<float>::ClampToMaximum(float &fValue, float fMaximum) const
{
    fValue = (fValue < fMaximum) ? fValue : fMaximum;
}

template <> void Asura_Graph<Asura_Vector_3>::ClampToMinimum(Asura_Vector_3 &xValue, float fMinimum) const
{
    xValue.x = (xValue.x > fMinimum) ? xValue.x : fMinimum;
    xValue.y = (xValue.y > fMinimum) ? xValue.y : fMinimum;
    xValue.z = (xValue.z > fMinimum) ? xValue.z : fMinimum;
}

template <> void Asura_Graph<Asura_Vector_3>::ClampToMaximum(Asura_Vector_3 &xValue, float fMaximum) const
{
    xValue.x = (xValue.x < fMaximum) ? xValue.x : fMaximum;
    xValue.y = (xValue.y < fMaximum) ? xValue.y : fMaximum;
    xValue.z = (xValue.z < fMaximum) ? xValue.z : fMaximum;
}
