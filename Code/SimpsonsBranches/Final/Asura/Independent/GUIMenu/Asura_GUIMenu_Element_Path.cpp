// GUI path element. Children sit at a point along a path (graph of positions over [0, 1]) picked by the element's path
// value. The slider widget moves the value and finds the value nearest a screen position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Element_Path.h"
#include "Asura_Graph.h"
#include "Asura_Maths.h"

// A scale written on the left, for the path graph's blends.
inline Asura_Vector_3 operator*(float fScale, const Asura_Vector_3 &xVector)
{
    Asura_Vector_3 xRetVal;
    PSVECScale((const Vec *)&xVector, (Vec *)&xRetVal, fScale);
    return xRetVal;
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Element_Path::Asura_GUIMenu_Element_Path()
    : m_pxPath(0), m_fPosition(0.0f)
{
    m_uType = 1003;
}

Asura_GUIMenu_Element_Path::~Asura_GUIMenu_Element_Path()
{
    if (m_pxPath) {
        delete m_pxPath;
        m_pxPath = 0;
    }
}

void Asura_GUIMenu_Element_Path::Update(float fElapsedTime)
{
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        m_ppxContainerParts[u]->Update(fElapsedTime);
    }
}

void Asura_GUIMenu_Element_Path::Render(unsigned int uState)
{
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        m_ppxContainerParts[u]->Render(uState);
    }
}

void Asura_GUIMenu_Element_Path::Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1)
{
}

void Asura_GUIMenu_Element_Path::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Element_Base::Copy(pxSource);
    const Asura_GUIMenu_Element_Path *pxSourcePath = static_cast<const Asura_GUIMenu_Element_Path *>(pxSource);
    delete m_pxPath;
    m_pxPath = new Asura_Graph<Asura_Vector_3>(*pxSourcePath->m_pxPath);
    m_fPosition = pxSourcePath->m_fPosition;
}

// A copy of a path position, built without inlining.
#pragma dont_inline on
Asura_Vector_3 Asura_GUIMenu_Element_Path_CopyPosition(const Asura_Vector_3 &xPos)
{
    return xPos;
}
#pragma dont_inline reset

// Path value whose point is nearest the position (relative to the element). One or two samples = a straight line, so
// the position is projected onto it; otherwise 101 evenly spaced values are tried.
float Asura_GUIMenu_Element_Path::GetPathValueNearestPosition(const Asura_Vector_2 &xPos) const
{
    if (!m_pxPath) {
        return 0.0f;
    }
    Asura_Vector_3 xLocalPos(xPos.x, xPos.y, 0.0f);
    xLocalPos -= GetNonAnimatedWorldPos();
    if (m_pxPath->m_uNumberOfDiscreteSamples - 1 <= 1) {
        Asura_Vector_3 xStart = m_pxPath->GetValueAtTime(0.0f);
        Asura_Vector_3 xEnd = m_pxPath->GetValueAtTime(1.0f);
        Asura_Vector_3 xDirection = xEnd - xStart;
        float fLengthSquared = xDirection.MagnitudeSquared();
        float fValue = 0.0f;
        if (fLengthSquared > fValue) {
            fValue = Asura_Maths::ClampToRange(((xLocalPos - xStart) * xDirection) / fLengthSquared, 0.0f, 1.0f);
        }
        return fValue;
    }
    float fBestValue = 0.0f;
    float fBestDistanceSquared = 1.0e30f;
    for (int i = 0; i <= 100; i++) {
        float fValue = (float)i / 100.0f;
        Asura_Vector_3 xPathPos = m_pxPath->GetValueAtTime(fValue);
        float fDistanceSquared = (xPathPos - xLocalPos).MagnitudeSquared();
        if (fDistanceSquared < fBestDistanceSquared) {
            fBestValue = fValue;
            fBestDistanceSquared = fDistanceSquared;
        }
    }
    return fBestValue;
}

bool Asura_GUIMenu_Element_Path::ContainsPos(const Asura_Vector_2 &xPos) const
{
    Asura_Vector_3 xWorldPos = GetNonAnimatedWorldPos();
    float fLeft = xWorldPos.x;
    float fTop = xWorldPos.y;
    Asura_GUIMenu_Dims xDims = GetDims();
    float fRight = fLeft + xDims.width;
    float fBottom = fTop + xDims.height;
    if (fLeft > xPos.x) {
        return false;
    }
    if (fRight < xPos.x) {
        return false;
    }
    if (fTop > xPos.y) {
        return false;
    }
    return !(fBottom < xPos.y);
}

void Asura_GUIMenu_Element_Path::SetCurrentPathValue(float fPosition)
{
    m_fPosition = fPosition;
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        m_ppxContainerParts[u]->CalculateWorldPos();
    }
}

// The point on the path at a path value (the origin without a path).
inline Asura_Vector_3 Asura_GUIMenu_Element_Path::GetCurrentPathPosition(float fPosition) const
{
    Asura_Vector_3 xPathPos;
    if (m_pxPath) {
        xPathPos = m_pxPath->GetValueAtTime(fPosition);
    } else {
        xPathPos.x = xPathPos.y = xPathPos.z = 0.0f;
    }
    return xPathPos;
}

Asura_Vector_3 Asura_GUIMenu_Element_Path::GetLocalPos() const
{
    Asura_Vector_3 xLocalPos = Asura_GUIMenu_Root::GetLocalPos();
    Asura_Vector_3 xPathPos = GetCurrentPathPosition(m_fPosition);
    xLocalPos += xPathPos;
    return xLocalPos;
}

void Asura_GUIMenu_Element_Path::SetLocalPos(float fX, float fY, float fZ)
{
    Asura_GUIMenu_Root::SetLocalPos(fX, fY, fZ);
}

void Asura_GUIMenu_Element_Path::SetLocalPos(Asura_Vector_3 &xPos)
{
    Asura_GUIMenu_Root::SetLocalPos(xPos);
}

void Asura_GUIMenu_Element_Path::SetLocalPos(Asura_Vector_3 *pxPos)
{
    Asura_GUIMenu_Root::SetLocalPos(pxPos);
}

void Asura_GUIMenu_Element_Path::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                     unsigned int uVersion)
{
    Asura_GUIMenu_Element_Base::ReadFromChunkStream(xStream, pxParent, 0xFFFFFFFF);
    delete m_pxPath;
    m_pxPath = new Asura_Graph<Asura_Vector_3>(xStream);
    ReadAllChildObjects(xStream, this);
}
