// Teleport system. Player teleport: fade out (if the message gives a fade colour) -> teleport -> fade in.
// BeginPlayerTeleport records the fade, each flagged player's destination and the next state. Message 137 starts one.
// TeleportEntity moves an entity to a teleport destination; the project callback may do it, else a physical object
// is teleported with the destination's orientation as a matrix.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Teleport_System.h"
#include "Asura_ServerEntity_TeleportDestination.h"
#include "Asura_Message.h"
#include "Asura_Attractor_EntityViews.h"   // Asura_ServerEntity_PhysicalObject
#include "Asura_Teleport_Messages.h"   // the begin-teleport message
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Teleport_System::State Asura_Teleport_System::s_eCurrentState;
Asura_Teleport_System::State Asura_Teleport_System::s_eNewState;
unsigned int Asura_Teleport_System::s_uCurrentFadeColour;
float Asura_Teleport_System::s_fTimeInState;
float Asura_Teleport_System::s_fFadeInDuration;
float Asura_Teleport_System::s_fFadeOutDuration;
unsigned int Asura_Teleport_System::s_uTargetFadeColour;
Asura_TeleportedPlayerData Asura_Teleport_System::s_axTeleportedPlayerData[1];
bool (*Asura_Teleport_System::s_pfnProjectTeleportServerEntity)(unsigned int, const Asura_Vector_3 &, const Asura_Quat &);

// Server entity teleport. Project hook first; otherwise a physical object is teleported with the orientation as a
// matrix. Inlined by TeleportEntity.
void Asura_Teleport_System::TeleportServerEntity(const unsigned int uGuidToTeleport, const Asura_Vector_3 &xPosition,
                                                 const Asura_Quat &xOrientation)
{
    if (s_pfnProjectTeleportServerEntity &&
        s_pfnProjectTeleportServerEntity(uGuidToTeleport, xPosition, xOrientation))
        return;
    Asura_ServerEntity_PhysicalObject *pxObject = Asura_ServerEntity_PhysicalObject::FindEntity(uGuidToTeleport);
    if (pxObject) {
        Asura_Matrix_3x3 xOrientationMatrix;
        xOrientation.ToMatrix(xOrientationMatrix);
        pxObject->TeleportTo(xPosition, xOrientationMatrix, true);
    }
}

void Asura_Teleport_System::BeginPlayerTeleport(const Asura_Message_BeginPlayerTeleport *pxData)
{
    if (s_eCurrentState != UNUSED)
        return;
    s_uTargetFadeColour = pxData->m_uFadeColour;
    if (!s_uTargetFadeColour) {
        s_fFadeInDuration = 0.0f;
        s_fFadeOutDuration = 0.0f;
    } else {
        // Both durations are read before either is stored.
        float fFadeIn = pxData->m_fFadeInDuration;
        float fFadeOut = pxData->m_fFadeOutDuration;
        s_fFadeInDuration = fFadeIn;
        s_fFadeOutDuration = fFadeOut;
    }
    for (unsigned int u = 0; u < 1; u++) {
        if (pxData->m_uPlayerMask & (1 << u)) {
            s_axTeleportedPlayerData[u].m_xPosition.x = pxData->m_xPosition.x;
            s_axTeleportedPlayerData[u].m_xPosition.y = pxData->m_xPosition.y;
            s_axTeleportedPlayerData[u].m_xPosition.z = pxData->m_xPosition.z;
            s_axTeleportedPlayerData[u].m_xOrientation.x = pxData->m_xOrientation.x;
            s_axTeleportedPlayerData[u].m_xOrientation.y = pxData->m_xOrientation.y;
            s_axTeleportedPlayerData[u].m_xOrientation.z = pxData->m_xOrientation.z;
            s_axTeleportedPlayerData[u].m_xOrientation.w = pxData->m_xOrientation.w;
        }
    }
    if (s_fFadeInDuration == 0.0f) {
        if (s_eCurrentState != TELEPORTING)
            s_eNewState = TELEPORTING;
    } else {
        if (s_eCurrentState != FADE_OUT)
            s_eNewState = FADE_OUT;
    }
}

void Asura_Teleport_System::Initialise()
{
    s_eCurrentState = UNUSED;
    s_eNewState = MAX_STATES;
    s_uCurrentFadeColour = 0xff000000;
    s_fTimeInState = 0.0f;
    s_axTeleportedPlayerData[0].m_uPlayerGuid = ASURA_GUID_UNREGISTERED;
}

void Asura_Teleport_System::Reset()
{
    s_eCurrentState = UNUSED;
    s_eNewState = MAX_STATES;
    s_uCurrentFadeColour = 0xff000000;
    s_fTimeInState = 0.0f;
    s_axTeleportedPlayerData[0].m_uPlayerGuid = ASURA_GUID_UNREGISTERED;
}

void Asura_Teleport_System::Shutdown()
{
}

void Asura_Teleport_System::TeleportEntity(const unsigned int uGuidToTeleport, const unsigned int uDestinationGuid)
{
    Asura_ServerEntity_TeleportDestination *pxDestination =
        Asura_ServerEntity_TeleportDestination::FindEntity(uDestinationGuid);
    if (pxDestination) {
        const Asura_Vector_3 &xPosition = pxDestination->m_xPosition;
        Asura_Quat xOrientation = pxDestination->m_xOrientation;
        TeleportServerEntity(uGuidToTeleport, xPosition, xOrientation);
    }
}

bool Asura_Teleport_System::HandleClientMessages(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSGID_BEGIN_PLAYER_TELEPORT:
        if (pxMessage->m_pData)
            BeginPlayerTeleport((const Asura_Message_BeginPlayerTeleport *)pxMessage->m_pData);
        return true;
    }
    return false;
}
