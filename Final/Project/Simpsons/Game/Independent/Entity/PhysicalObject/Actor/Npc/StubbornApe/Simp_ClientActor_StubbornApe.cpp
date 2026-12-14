// Client half of the Stubborn Ape boss.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_StubbornApe.h"
#include "Simp_Entity_Classification.h"

// Engine file static. Constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

Simp_ClientActor_StubbornApe::Simp_ClientActor_StubbornApe()
{
    Classification = SIMP_ENTITYCLASS_STUBBORNAPE;
    m_uCurrentAnimTablePage = 0;
    m_bClientControlsShapeSkinAndAnim = true;
}

Simp_ClientActor_StubbornApe::~Simp_ClientActor_StubbornApe()
{
}

bool Simp_ClientActor_StubbornApe::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientActor_NPC::HandleMessage(pxMsg);
}

void Simp_ClientActor_StubbornApe::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientActor_StubbornApe)
        ->InitialiseFromUpdateMsg(pxMsg);
}
