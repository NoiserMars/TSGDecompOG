// Behaviour for the Matt Groening boss. Stands still and plays his code animation.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_Groening.h"
#include "Simp_Messages.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour_Groening::Axon_Project_Behaviour_Groening(Axon_Project_Brain *brain)
    : Axon_Project_Behaviour(brain, 0x3fc)
{
    m_eState=MGS_UNSET;
    m_uSubState=0;
    m_fInStateTimer=0.0f;
}
Axon_Project_Behaviour_Groening::~Axon_Project_Behaviour_Groening() {}
bool Axon_Project_Behaviour_Groening::HandleMessage(const Asura_Message *message)
{
    switch (message->m_usMsgID) {
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID: return true;
    default: return false;
    }
}
bool Axon_Project_Behaviour_Groening::Activate() { return true; }
void Axon_Project_Behaviour_Groening::Deactivate()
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

void Axon_Project_Behaviour_Groening::PerFrameUpdate(float timeSlice)
{
    if (m_bIsFinished) return;
    m_fInStateTimer += timeSlice;
    Simp_ServerActor_NPC *pxMatt=static_cast<Simp_ServerActor_NPC *>(m_pxBrain->m_pxMyServerActor);
    unsigned int uCodeAnimFlag=0;
    switch (m_eState) {
    case MGS_UNSET:
        pxMatt->m_uAnimToPlay=0x8493a5ff;    // "selmatty_fly"
        m_pxBrain->StandStill();
        uCodeAnimFlag=0x100;
        m_pxBrain->m_uCodeAnimFlags=0;
        m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlag;
        break;
    default:
        m_fInStateTimer=0.0f;
        m_eState=MGS_UNSET;
        m_uSubState=0;
        m_bIsFinished=true;
        break;
    }
    if (pxMatt->m_uUseGuid)
        m_pxBrain->m_uCodeAnimFlags |= uCodeAnimFlag;
}
