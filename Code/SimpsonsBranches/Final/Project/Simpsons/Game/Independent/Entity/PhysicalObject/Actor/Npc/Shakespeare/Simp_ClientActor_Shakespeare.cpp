// Client half of the Shakespeare boss.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_Shakespeare.h"
#include "Simp_Player_Jump_Moves.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Shakespeare starts in a small fall that either lands or keeps falling. A fall always lands.
Simp_ClientActor_Shakespeare::Simp_ClientActor_Shakespeare()
{
    Classification = SIMP_ENTITYCLASS_SHAKESPEARE;
    m_uCurrentAnimTablePage = 0;
    m_bClientControlsShapeSkinAndAnim = true;

    Simp_Move_Land *pxLand = new Simp_Move_Land(m_pxMovementSystem);
    Simp_Move_SmallFall *pxSmallFall = new Simp_Move_SmallFall(m_pxMovementSystem);
    Simp_Move_Falling *pxFalling = new Simp_Move_Falling(m_pxMovementSystem);

    m_pxMovementSystem->AddInitialMove(pxSmallFall);
    pxSmallFall->SetNextMoves(2, pxLand, pxFalling);
    pxFalling->SetNextMoves(1, pxLand);
}

Simp_ClientActor_Shakespeare::~Simp_ClientActor_Shakespeare()
{
}

bool Simp_ClientActor_Shakespeare::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientActor_NPC::HandleMessage(pxMsg);
}

void Simp_ClientActor_Shakespeare::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientActor_Shakespeare)
        ->InitialiseFromUpdateMsg(pxMsg);
}
