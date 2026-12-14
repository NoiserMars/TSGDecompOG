// Conveyor force field. Every rigid body whose box overlaps the oriented volume is carried along the velocity, one
// physics step at a time, and woken.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_System.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_ForceField_Conveyor.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Physics_ForceField_Conveyor::Asura_Physics_ForceField_Conveyor(const Asura_AVector3 &xVelocity,
                                                                     const Asura_OBB &xVolume)
    : m_xOBB(xVolume), m_xVelocity(xVelocity)
{
}

// Moves the bodies inside the volume by velocity x physics step length.
void Asura_Physics_ForceField_Conveyor::Update()
{
    Asura_Physics_Broadphase_Query xQuery;

    // Ask the broadphase for everything near the volume: actors and dynamic bodies only.
    Asura_Bounding_Box xAABB;
    m_xOBB.CalculateEnclosingAABB(xAABB);

    xQuery.MakeQuery(xAABB, false, false, true, true);

    const Asura_AVector3 xDisp = m_xVelocity * Asura_Physics_System::GetTimeSlice();

    for (const Asura_Physics_Broadphase_Entry *pxEntry = xQuery.GetFirstEntry(); pxEntry;
         pxEntry = pxEntry->GetNextEntry())
    {
        Asura_Physics_RigidBodyInstance *pxInstance = pxEntry->GetInstance();

        // The broadphase works on axis-aligned boxes, so test the body's own box against the volume.
        Asura_OBB xBodyOBB(pxInstance->GetHalfExtents(), pxInstance->GetCentreOfMass(), pxInstance->GetOrientation());

        if (xBodyOBB.Intersects(m_xOBB))
        {
            pxInstance->SetPosition(pxInstance->GetRenderingPosition() + xDisp);
            pxInstance->WakeUp();
        }
    }
}

// The release build draws nothing.
void Asura_Physics_ForceField_Conveyor::DebugRender()
{
}
