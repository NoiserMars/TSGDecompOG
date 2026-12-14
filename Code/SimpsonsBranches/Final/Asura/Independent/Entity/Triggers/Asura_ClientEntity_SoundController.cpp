// Client side of Asura_ServerEntity_SoundController. Names a phonon (server chunk: version word, then the phonon's
// Guid); messages 3 / 4 / 5 switch it on, off, or trigger it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_SoundController.h"
#include "Asura_ServerEntity_Activatable.h"
#include "Asura_Phonon.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_SoundController>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_SoundController> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_SoundController>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The sound-controller list has 16 buckets.
Asura_Hashed_List<Asura_ClientEntity_SoundController> Asura_ClientEntity_SoundController::s_xList(4);

Asura_ClientEntity_SoundController::Asura_ClientEntity_SoundController(const char *pcChunkBuffer)
{
    bool bInitiallyActive;
    Asura_ServerEntity_Activatable::ParseChunkBuffer(pcChunkBuffer, &bInitiallyActive, 0);

    Classification = AsuraEntityClass_SoundController;

    pcChunkBuffer += sizeof(int);

    m_uPhononGuid = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);

    if (bInitiallyActive)
        ProcessActivationMessage();
    else
        ProcessDeactivationMessage();

    s_xList.AddToList(this);
}

Asura_ClientEntity_SoundController::~Asura_ClientEntity_SoundController()
{
    s_xList.RemoveFromList(this);
}

bool Asura_ClientEntity_SoundController::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        ProcessActivationMessage();
        return true;
    case ASURA_MSG_DEACTIVATE:
        ProcessDeactivationMessage();
        return true;
    case ASURA_MSG_TRIGGER:
        ProcessTriggerMessage();
        return true;
    }
    return Asura_Entity::HandleMessage(pxMessage);
}

void Asura_ClientEntity_SoundController::ProcessActivationMessage()
{
    Asura_Phonon *pxPhonon = Asura_Phonon_System::GetPhonon(m_uPhononGuid);
    if (pxPhonon) pxPhonon->Activate();
}

void Asura_ClientEntity_SoundController::ProcessDeactivationMessage()
{
    Asura_Phonon *pxPhonon = Asura_Phonon_System::GetPhonon(m_uPhononGuid);
    if (pxPhonon) pxPhonon->Deactivate();
}

void Asura_ClientEntity_SoundController::ProcessTriggerMessage()
{
    Asura_Phonon *pxPhonon = Asura_Phonon_System::GetPhonon(m_uPhononGuid);
    if (pxPhonon) pxPhonon->Trigger();
}

void Asura_ClientEntity_SoundController::Activate(bool bActivate)
{
    if (bActivate)
        ProcessActivationMessage();
    else
        ProcessDeactivationMessage();
}

void Asura_ClientEntity_SoundController::SetPosition(const Asura_Vector_3 &xPos)
{
    Asura_Phonon *pxPhonon = Asura_Phonon_System::GetPhonon(m_uPhononGuid);
    if (pxPhonon) {
        pxPhonon->SetPosition(xPos);
    }
}
