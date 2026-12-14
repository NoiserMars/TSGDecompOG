// Eat (80 Bites contestants). Stands still, eats for 1s. A flinch interrupts it and respawns the food pickup.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Eat.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_Eat::Axon_Project_Behaviour_Eat(Axon_Project_Brain *brain)
    : Axon_Project_Behaviour(brain, 0x3f0)
{
    m_fTimer=0.0f;
    m_uGuidOfPickupObject=ASURA_GUID_UNREGISTERED;
}
Axon_Project_Behaviour_Eat::~Axon_Project_Behaviour_Eat() {}
bool Axon_Project_Behaviour_Eat::HandleMessage(const Asura_Message *message)
{
    switch (message->m_usMsgID) {
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID:
        if (message->m_pData)
            m_uGuidOfPickupObject = static_cast<const unsigned int *>(message->m_pData)[2];
        return true;
    default: return false;
    }
}
void Axon_Project_Behaviour_Eat::Deactivate()
{
    Axon_Behaviour *pxChild = m_pxChild;
    Axon_Behaviour *current = pxChild;
    while (current) {
        pxChild = pxChild->m_pxSibling;
        UnlinkChild(current);
        m_pxBrain->DestroyBehaviour(current);
        current = pxChild;
    }
}

void Axon_Project_Behaviour_Eat::Update(float fTimeslice)
{
    if (m_bIsFinished) return;
    m_pxBrain->StandStill();
    m_fTimer += fTimeslice;
    if (m_fTimer >= 1.0f) {
        m_bIsFinished=true;
    } else if (m_pxBrain->m_pxMyServerActor->IsFlinching()) {
        m_bIsFinished=true;
        Simp_ServerEntity_PickupObject *pickup=Simp_ServerEntity_PickupObject::Find(m_uGuidOfPickupObject);
        if (pickup) pickup->InstantRespawn();
    }
}
