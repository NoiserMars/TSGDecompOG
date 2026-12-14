#ifndef ASURA_DEBUGLINERENDER_H
#define ASURA_DEBUGLINERENDER_H

// Debug line renderer: sets of debug lines drawn each frame.
#include "Asura_Vector_3.h"

class Asura_Bounding_Box;
class Asura_Matrix_3x3;

// Debug line: two end points and a colour.
class Asura_DebugLineRender_SingleLine {
public:
    Asura_DebugLineRender_SingleLine() {}
    Asura_Vector_3 m_xStart;                        // 0x00 start point
    Asura_Vector_3 m_xEnd;                          // 0x0C end point
    unsigned int m_uARGB;                           // 0x18 colour
};

// Fixed-size set of debug lines, linked into the renderer's list. Derived sets decide how they update, draw and
// finish.
class Asura_DebugLineRender_LineSet {
public:
    Asura_DebugLineRender_LineSet(const unsigned int uMaxLines);
    virtual ~Asura_DebugLineRender_LineSet();
    virtual void Reset() { m_uNumLines = 0; }
    virtual void Update(const float fTimeStep) = 0;
    virtual void Render() = 0;
    virtual bool IsFinished() const = 0;

    unsigned int AddLine(const Asura_Vector_3 &xStart, const Asura_Vector_3 &xEnd, const unsigned int uARGB);
    unsigned int AddBoundingBox(const Asura_Bounding_Box &xBB, const Asura_Vector_3 &xPosition,
                                const Asura_Matrix_3x3 &xOrientation, const unsigned int uARGB);

    unsigned int m_uNumLines;                       // 0x04 lines in use
    unsigned int m_uMaxLines;                       // 0x08 room for this many lines
    Asura_DebugLineRender_SingleLine *m_pxSingleLines;   // 0x0C the lines
    Asura_DebugLineRender_LineSet *m_pxNextLineSet; // 0x10 next set in the list
};

// Line set drawn once and emptied every frame; never finishes.
class Asura_DebugLineRender_OneShotLineSet : public Asura_DebugLineRender_LineSet {
public:
    Asura_DebugLineRender_OneShotLineSet(const unsigned int uMaxLines) : Asura_DebugLineRender_LineSet(uMaxLines) {}
    virtual void Update(const float fTimeStep);
    virtual void Render();
    virtual bool IsFinished() const { return false; }
};

//-----------------------------------------------------------------------------
// Purpose: The list of line sets, updated, drawn and cleaned up as a whole.
//-----------------------------------------------------------------------------
class Asura_DebugLineRender {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static void Render();

    static Asura_DebugLineRender_LineSet *s_pxFirstLineSet;
    static Asura_DebugLineRender_LineSet *s_pxOneShotLineSet;
};

#endif
