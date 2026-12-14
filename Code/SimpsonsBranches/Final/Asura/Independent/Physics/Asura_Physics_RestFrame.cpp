// Physics rest frames. A rest frame follows a rigid body: each update keeps the body's previous position and transposed
// previous orientation next to the new ones, so a point or orientation at rest on the body last frame can be carried to
// where the body is now. Reference counted, all in one list; a frame whose body has gone is deleted once nothing links
// to it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_RestFrame.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Physics_RestFrame *Asura_Physics_RestFrame::s_pxHeadOfList;

void Asura_Physics_RestFrame::Initialise()
{
    s_pxHeadOfList = 0;
}

// Deletes every rest frame.
void Asura_Physics_RestFrame::Reset()
{
    Asura_Physics_RestFrame *pxRestFrame = s_pxHeadOfList;
    while (pxRestFrame)
    {
        Asura_Physics_RestFrame *pxNextRestFrame = pxRestFrame->m_pxNext;

        delete pxRestFrame;

        pxRestFrame = pxNextRestFrame;
    }

    s_pxHeadOfList = 0;
}

void Asura_Physics_RestFrame::Shutdown()
{
    Reset();
}

// Refreshes every frame that still has a body; unlinks and deletes unused ones whose body has gone.
void Asura_Physics_RestFrame::UpdateAll()
{
    Asura_Physics_RestFrame **ppxNextRestFrame = &s_pxHeadOfList;
    Asura_Physics_RestFrame *pxRestFrame;
    while ((pxRestFrame = *ppxNextRestFrame) != 0)
    {
        if (pxRestFrame->IsValid())
        {
            pxRestFrame->Update();
            ppxNextRestFrame = &pxRestFrame->m_pxNext;
        }
        else if (!pxRestFrame->IsUsed())
        {
            *ppxNextRestFrame = pxRestFrame->m_pxNext;
            delete pxRestFrame;
        }
        else
        {
            ppxNextRestFrame = &pxRestFrame->m_pxNext;
        }
    }
}

// Makes a rest frame for a rigid body, starting from the body's current position and orientation.
Asura_Physics_RestFrame *Asura_Physics_RestFrame::Create(const Asura_Physics_RigidBodyInstance *pxParent)
{
    Asura_Physics_RestFrame *pxRestFrame = new Asura_Physics_RestFrame;

    if (!pxRestFrame)
    {
        return 0;
    }

    pxRestFrame->m_pxNext = s_pxHeadOfList;
    s_pxHeadOfList = pxRestFrame;

    pxRestFrame->m_uReferenceCount = 0;

    pxRestFrame->m_pxParentObject = pxParent;

    pxRestFrame->m_xLastPosition = pxParent->GetCentreOfMass();
    pxRestFrame->m_xLastOrientationTransposed = pxParent->GetOrientation();
    pxRestFrame->m_xLastOrientationTransposed.Transpose();

    return pxRestFrame;
}

// Detaches the frame from its body; UpdateAll deletes it once it is unused.
void Asura_Physics_RestFrame::Destroy(Asura_Physics_RestFrame *pxRestFrame)
{
    if (pxRestFrame)
    {
        pxRestFrame->m_pxParentObject = 0;
    }
}

void Asura_Physics_RestFrame::Link()
{
    ++m_uReferenceCount;
}

void Asura_Physics_RestFrame::Unlink()
{
    if (m_uReferenceCount)
    {
        --m_uReferenceCount;
    }
}

// Carries a position from where the body was last frame to where it is now.
void Asura_Physics_RestFrame::TransformPosition(Asura_AVector3 &xPosition) const
{
    xPosition -= m_xLastPosition;

    xPosition = xPosition * m_xLastOrientationTransposed;

    xPosition = xPosition * m_xOrientation;
    xPosition += m_xPosition;
}

// Carries an orientation from the body's last frame to its current one.
void Asura_Physics_RestFrame::TransformOrientation(Asura_AMatrix3x3 &xOrientation) const
{
    xOrientation = xOrientation * m_xLastOrientationTransposed * m_xOrientation;
}
