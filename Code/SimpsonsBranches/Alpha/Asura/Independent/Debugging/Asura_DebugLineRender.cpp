// Debug line renderer: a linked list of line sets. The one-shot set (1024 lines) is drawn once per frame and
// emptied; finished sets are deleted on update and reset.
#include "Asura_DebugLineRender.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Bounding_Box.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_RoundToInt.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// First line set in the list, and the one-shot set.
Asura_DebugLineRender_LineSet *Asura_DebugLineRender::s_pxFirstLineSet;
Asura_DebugLineRender_LineSet *Asura_DebugLineRender::s_pxOneShotLineSet;

// Allocates room for uMaxLines lines.
Asura_DebugLineRender_LineSet::Asura_DebugLineRender_LineSet(const unsigned int uMaxLines)
    : m_uNumLines(0), m_uMaxLines(uMaxLines), m_pxNextLineSet(0)
{
    m_pxSingleLines = new Asura_DebugLineRender_SingleLine[uMaxLines];
}

Asura_DebugLineRender_LineSet::~Asura_DebugLineRender_LineSet()
{
    delete[] m_pxSingleLines;
}

// Adds a line if there's room; returns lines added (0 or 1).
unsigned int Asura_DebugLineRender_LineSet::AddLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd,
                                                    const unsigned int uARGB)
{
    if (m_uNumLines < m_uMaxLines) {
        Asura_DebugLineRender_SingleLine xLine;
        xLine.m_xStart = xStart;
        xLine.m_xEnd = xEnd;
        xLine.m_uARGB = uARGB;
        m_pxSingleLines[m_uNumLines++] = xLine;
        return 1;
    }
    return 0;
}

// Adds an oriented box's twelve edges; returns lines added.
unsigned int Asura_DebugLineRender_LineSet::AddBoundingBox(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition,
                                                           const Asura_Matrix_3x3 &xOrientation,
                                                           const unsigned int uARGB)
{
    const unsigned short ausIndices[24] = {
        0, 2, 2, 3, 3, 1, 1, 0,
        0, 4, 2, 6, 3, 7, 1, 5,
        4, 6, 6, 7, 7, 5, 5, 4,
    };
    unsigned int uNumLines = 0;
    Asura_Vector_3 axVertices[8];
    for (unsigned int u = 0; u < 8; u++) {
        axVertices[u].x = (u & 1) == 0 ? xBB.MinX : xBB.MaxX;
        axVertices[u].y = (u & 2) == 0 ? xBB.MinY : xBB.MaxY;
        axVertices[u].z = (u & 4) == 0 ? xBB.MinZ : xBB.MaxZ;
        axVertices[u] = axVertices[u] * xOrientation + xPosition;
    }
    for (unsigned int u = 0; u < 24; u += 2) {
        const Asura_Vector_3 *xStart = &axVertices[ausIndices[u]];
        const Asura_Vector_3 *xEnd = &axVertices[ausIndices[u + 1]];
        uNumLines += AddLine(*xStart, *xEnd, uARGB);
    }
    return uNumLines;
}

void Asura_DebugLineRender_OneShotLineSet::Update(const float fTimeStep)
{
}

// Colour with its alpha byte scaled.
static inline unsigned int ScaleAlpha(const unsigned int uARGB, const float fScale)
{
    const unsigned int uRGB = uARGB & 0x00FFFFFF;
    const float fAlpha = (float)(uARGB >> 24) * fScale;
    return uRGB + (RoundToInt(fAlpha) << 24);
}

// Draws every line, then empties the set.
void Asura_DebugLineRender_OneShotLineSet::Render()
{
    for (unsigned int u = 0; u < m_uNumLines; u++) {
        Asura_Render::RenderLine(m_pxSingleLines[u].m_xStart, m_pxSingleLines[u].m_xEnd,
                                 ScaleAlpha(m_pxSingleLines[u].m_uARGB, 1.0f));
    }
    Reset();
}

// Creates the one-shot set at the list head, or resets the sets if it exists.
void Asura_DebugLineRender::Initialise()
{
    if (!s_pxOneShotLineSet) {
        Asura_DebugLineRender_OneShotLineSet *pxOneShotLineSet = new Asura_DebugLineRender_OneShotLineSet(1024);
        if (pxOneShotLineSet) {
            pxOneShotLineSet->m_pxNextLineSet = s_pxFirstLineSet;
            s_pxFirstLineSet = pxOneShotLineSet;
        }
        s_pxOneShotLineSet = pxOneShotLineSet;
    } else {
        Reset();
    }
}

// Deletes every line set.
void Asura_DebugLineRender::Shutdown()
{
    Asura_DebugLineRender_LineSet *pxLineSet = s_pxFirstLineSet;
    while (pxLineSet) {
        Asura_DebugLineRender_LineSet *pxNextLineSet = pxLineSet->m_pxNextLineSet;
        delete pxLineSet;
        pxLineSet = pxNextLineSet;
    }
}

// Resets every line set, deletes the finished ones.
// NOTE: next pointer declared before the other locals in Reset and Update; the build needs it.
void Asura_DebugLineRender::Reset()
{
    Asura_DebugLineRender_LineSet *pxNextLineSet;
    Asura_DebugLineRender_LineSet *pxPreviousLineSet = 0;
    Asura_DebugLineRender_LineSet *pxLineSet = s_pxFirstLineSet;
    while (pxLineSet) {
        pxNextLineSet = pxLineSet->m_pxNextLineSet;
        pxLineSet->Reset();
        if (pxLineSet->IsFinished()) {
            delete pxLineSet;
            if (!pxPreviousLineSet)
                s_pxFirstLineSet = pxNextLineSet;
            else
                pxPreviousLineSet->m_pxNextLineSet = pxNextLineSet;
        } else {
            pxPreviousLineSet = pxLineSet;
        }
        pxLineSet = pxNextLineSet;
    }
}

// Updates every line set by game time, deletes the finished ones.
void Asura_DebugLineRender::Update()
{
    float fTimeStep = Asura_Timers::s_fGameTime;
    Asura_DebugLineRender_LineSet *pxNextLineSet;
    Asura_DebugLineRender_LineSet *pxPreviousLineSet = 0;
    Asura_DebugLineRender_LineSet *pxLineSet = s_pxFirstLineSet;
    while (pxLineSet) {
        pxNextLineSet = pxLineSet->m_pxNextLineSet;
        pxLineSet->Update(fTimeStep);
        if (pxLineSet->IsFinished()) {
            delete pxLineSet;
            if (!pxPreviousLineSet)
                s_pxFirstLineSet = pxNextLineSet;
            else
                pxPreviousLineSet->m_pxNextLineSet = pxNextLineSet;
        } else {
            pxPreviousLineSet = pxLineSet;
        }
        pxLineSet = pxNextLineSet;
    }
}

// Draws every line set.
void Asura_DebugLineRender::Render()
{
    Asura_DebugLineRender_LineSet *pxLineSet = s_pxFirstLineSet;
    while (pxLineSet) {
        Asura_DebugLineRender_LineSet *pxNextLineSet = pxLineSet->m_pxNextLineSet;
        pxLineSet->Render();
        pxLineSet = pxNextLineSet;
    }
}
