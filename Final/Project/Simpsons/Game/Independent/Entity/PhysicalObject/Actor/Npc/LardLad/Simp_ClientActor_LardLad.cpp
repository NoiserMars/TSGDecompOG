// Client half of the Lard Lad boss.
#include "Asura_MemoryManagement_System.h"
#include "Simp_ClientActor_LardLad.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_ClientActor_LardLad::Simp_ClientActor_LardLad()
{
    Classification = SIMP_ENTITYCLASS_LARDLAD;
    m_uCurrentAnimTablePage = 0;
    m_bClientControlsShapeSkinAndAnim = true;
}

Simp_ClientActor_LardLad::~Simp_ClientActor_LardLad()
{
}

bool Simp_ClientActor_LardLad::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ClientActor_NPC::HandleMessage(pxMsg);
}

void Simp_ClientActor_LardLad::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientActor_LardLad)
        ->InitialiseFromUpdateMsg(pxMsg);
}

// Head follows the NPC's aim euler while m_bUseHeadAimEuler is set.
bool Simp_ClientActor_LardLad::GetHeadEuler(Asura_Euler_3 &xEuler) const
{
    if (m_bUseHeadAimEuler)
    {
        xEuler = m_xAimEuler;
        return true;
    }
    return false;
}

bool Simp_ClientActor_LardLad::LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput)
{
    return Simp_ClientEntity_PhysicalObject::LOSTest(pxInput, pxOutput);
}
