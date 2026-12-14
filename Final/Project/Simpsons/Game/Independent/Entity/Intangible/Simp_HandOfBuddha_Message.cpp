// Lisa's Hand of Buddha messages.
// Server -> client: which hand to show, current animation, whether the hand is deactivating, camera rotation,
// movement scale, and the drop/pickup notifications (each cleared on the server once sent).
// Client -> server: hand direction and heading, its state, the camera target, and the drop/pickup/exit requests.
#include "Asura_MemoryManagement_System.h"
#include "Simp_HandOfBuddha_Message.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ClientEntity_HandOfBuddha.h"
#include "Asura_Euler_3_FromMatrix.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Takes a non-const hand because the drop and pickup notifications get cleared once copied.
void Simp_HandOfBuddha_ServerToClient_Message::FillIn_Buddha(Simp_ServerEntity_HandOfBuddha *pxHoB)
{
    m_uDisplayHandGuid = pxHoB->GetDisplayHandGuid();
    m_uCurrentAnim = pxHoB->m_uCurrentAnimHash;
    m_bDeactivating = pxHoB->m_bDeactivating;
    m_bCameraRotationEnabled = !pxHoB->m_bFixedCameraRotation;
    m_fHandMovementScale = pxHoB->m_fHandMovementScale;
    m_bDropObject = pxHoB->m_bDropObject;
    if (m_bDropObject)
        pxHoB->m_bDropObject = false;
    m_uObjectToPickupGuid = pxHoB->GetObjectPickupGuid();
    m_bPickupObject = pxHoB->m_bPickupObject;
    if (m_bPickupObject)
        pxHoB->m_bPickupObject = false;
}

// A deactivating hand only exits.
void Simp_HandOfBuddha_ServerToClient_Message::Extract_Buddha(Simp_ClientEntity_HandOfBuddha *pxHoB, float) const
{
    if (m_bDeactivating)
    {
        pxHoB->ExitHandOfBuddha();
        return;
    }

    pxHoB->m_uLOSIgnoreGuid = m_uDisplayHandGuid;
    pxHoB->m_uNextAnimToPlayHash = m_uCurrentAnim;
    pxHoB->SetObjectToPickupGuid(m_uObjectToPickupGuid);
    pxHoB->m_bCameraRotationEnabled = m_bCameraRotationEnabled;
    pxHoB->m_fHandMovementScale = m_fHandMovementScale;
    if (m_bDropObject)
        pxHoB->DropObject();
    if (m_bPickupObject)
        pxHoB->PickupObject();
}

// Only the heading of the hand's orientation is sent.
void Simp_HandOfBuddha_ClientToServer_Message::FillIn_Buddha(const Simp_ClientEntity_HandOfBuddha *pxHoB)
{
    m_xHandDirection = pxHoB->m_xHandDirection;

    Asura_Euler_3 xEuler;
    xEuler.FromMatrix(*pxHoB->GetCurrentOrientation());
    m_fYRotation = xEuler.y;
    m_bActive = pxHoB->m_bActive;
    m_uLastAnimToFinish = pxHoB->m_uLastAnimToPlayHash;
    m_xCamTargetPosition = *pxHoB->GetCurrentPosition();
    m_bCheckObjectDrop = pxHoB->m_bRequestObjectDrop;
    m_bCheckObjectPickup = pxHoB->m_bRequestObjectPickup;
    m_bRequestExit = pxHoB->m_bRequestExit;
}

// Applies the client's direction, heading and position, and acts on its requests.
void Simp_HandOfBuddha_ClientToServer_Message::Extract_Buddha(Simp_ServerEntity_HandOfBuddha *pxHoB, float) const
{
    pxHoB->SetHandDirection(m_xHandDirection);
    pxHoB->SetYRotation(m_fYRotation);
    pxHoB->m_bHoBActive = m_bActive;
    pxHoB->m_uLastClientAnimPlayed = m_uLastAnimToFinish;
    pxHoB->SetPosition(m_xCamTargetPosition);
    if (m_bCheckObjectDrop)
        pxHoB->CheckIfObjectCanBeDropped();
    if (m_bCheckObjectPickup)
        pxHoB->CheckIfObjectCanBePickedUp();
    if (m_bRequestExit)
        pxHoB->RequestExitHandOfBuddha();
}
