// Client half of the debug waypoint trigger. Draws the server's shape (or the default) at the trigger's position
// while the console variable is set and the server trigger is active.
#include "Asura_DebugWaypointTrigger.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_CommandConsole.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static bool cnsl_bRenderDebugWaypointTriggerShapes = true;

bool Asura_ClientEntity_DebugWaypointTrigger::s_bConsoleVarsInitialised;

Asura_ClientEntity_DebugWaypointTrigger::Asura_ClientEntity_DebugWaypointTrigger(
    Asura_ServerEntity_DebugWaypointTrigger *pxServerEntity, const Asura_Vector_3 &xPosition,
    const Asura_Matrix_3x3 &xOrientation)
{
    Classification = 70;   // the debug waypoint trigger class
    m_xPosition = xPosition;
    m_xOrientation = xOrientation;
    m_bSetShape = false;
    m_bHidden = false;
    m_pxServerEntity = pxServerEntity;
    if (!s_bConsoleVarsInitialised) {
        Asura_CommandConsole::AddVar(L"Asura.DebugWaypointTriggers.RenderShapes", &cnsl_bRenderDebugWaypointTriggerShapes,
                                     Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
        s_bConsoleVarsInitialised = true;
    }
}

Asura_ClientEntity_DebugWaypointTrigger::~Asura_ClientEntity_DebugWaypointTrigger()
{
    if (m_pxServerEntity)
        m_pxServerEntity->ClientDestroyed(this);
}

void Asura_ClientEntity_DebugWaypointTrigger::Render()
{
    if (cnsl_bRenderDebugWaypointTriggerShapes) {
        if (!m_bSetShape) {
            if (m_pxServerEntity) {
                unsigned int uShapeHash;
                uShapeHash = m_pxServerEntity->m_uShape ? m_pxServerEntity->m_uShape
                                                        : Asura_ServerEntity_DebugWaypointTrigger::GetDefaultShapeID();
                m_xShapeInstance.SetShape(uShapeHash);
                m_xShapeInstance.m_uFlags |= 2;
                m_xShapeInstance.SetNewPosAndOri(m_xPosition, m_xOrientation);
            }
            m_bSetShape = true;
        }
        if (!m_bHidden && m_pxServerEntity && m_pxServerEntity->IsActive())
            m_xShapeInstance.Render(0);
    }
}

void Asura_ClientEntity_DebugWaypointTrigger::SetPositionAndOrientation(const Asura_Vector_3 &xPosition,
                                                                        const Asura_Matrix_3x3 &xOrientation)
{
    m_xPosition = xPosition;
    m_xOrientation = xOrientation;
    m_xShapeInstance.SetNewPosAndOri(xPosition, xOrientation);
}
