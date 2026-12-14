// Client half of the Matt Groening boss.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_Groening.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_ClientActor_Groening::Simp_ClientActor_Groening()
{
    Classification = SIMP_ENTITYCLASS_GROENING;
    m_uCurrentAnimTablePage = 0;
    m_bClientControlsShapeSkinAndAnim = true;
}

Simp_ClientActor_Groening::~Simp_ClientActor_Groening()
{
}

bool Simp_ClientActor_Groening::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientActor_NPC::HandleMessage(pxMsg);
}

void Simp_ClientActor_Groening::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientActor_Groening)
        ->InitialiseFromUpdateMsg(pxMsg);
}
