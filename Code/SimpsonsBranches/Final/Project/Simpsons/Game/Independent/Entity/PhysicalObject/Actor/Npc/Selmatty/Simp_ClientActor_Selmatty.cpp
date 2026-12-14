// Client half of the Selmatty Dragon boss.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_Selmatty.h"
#include "Simp_NPC_Moves.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Selmatty's damage moves register themselves with the movement system on construction. The heavy hover damage is
// followed by its recovery.
Simp_ClientActor_Selmatty::Simp_ClientActor_Selmatty()
{
    Classification = SIMP_ENTITYCLASS_SELMATTY;
    m_uCurrentAnimTablePage = 0;
    m_bClientControlsShapeSkinAndAnim = true;

    Simp_NPC_Move_HoverDamageHeavy *pxHoverDamageHeavy = new Simp_NPC_Move_HoverDamageHeavy(m_pxMovementSystem);
    Simp_NPC_Move_HoverDamageRecover *pxHoverDamageRecover = new Simp_NPC_Move_HoverDamageRecover(m_pxMovementSystem);
    new Simp_NPC_Move_FlyDamageMedium(m_pxMovementSystem);
    new Simp_NPC_Move_HoverDamageMedium(m_pxMovementSystem);

    pxHoverDamageHeavy->SetNextMoves(1, pxHoverDamageRecover);
}

Simp_ClientActor_Selmatty::~Simp_ClientActor_Selmatty()
{
}

bool Simp_ClientActor_Selmatty::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientActor_NPC::HandleMessage(pxMsg);
}

void Simp_ClientActor_Selmatty::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientActor_Selmatty)
        ->InitialiseFromUpdateMsg(pxMsg);
}
