// Client lift (client physical object, classification 21). Server sends position updates (message 91) and sound events
// (message 142, first word = event hash). A looping event keeps a handle that follows the lift; it's stopped on the
// next event or on destruction.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_Lift.h"
#include "Asura_Message.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

struct LiftSoundEventData {
    unsigned int m_uEventHash;
};

Asura_ClientEntity_Lift::Asura_ClientEntity_Lift()
{
    m_iSoundHandle = -1;
    Classification = AsuraEntityClass_Lift;
}

Asura_ClientEntity_Lift::~Asura_ClientEntity_Lift()
{
    if (m_iSoundHandle != -1)
        Asura_Sound_Event_System::Stop(m_iSoundHandle);
}

void Asura_ClientEntity_Lift::Update()
{
}

void Asura_ClientEntity_Lift::Render()
{
    if (m_iSoundHandle != -1)
        Asura_Sound_Event_System::UpdatePosition(m_iSoundHandle, *GetCurrentPosition());
    Asura_ClientEntity_PhysicalObject::Render();
}

bool Asura_ClientEntity_Lift::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENTUPDATE: {
        float fTime = pxMessage->SentTime;
        ProcessClientUpdate((const Asura_Message_PhysicalObject_ClientUpdate *)pxMessage->m_pData, fTime, true);
        return true;
    }
    case ASURA_MSG_PLAYSOUNDEVENT: {
        const LiftSoundEventData *pxData = (const LiftSoundEventData *)pxMessage->m_pData;
        if (m_iSoundHandle != -1) {
            Asura_Sound_Event_System::Stop(m_iSoundHandle);
            m_iSoundHandle = -1;
        }
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(pxData->m_uEventHash);
        if (pxEvent && pxEvent->m_bEndlessPlayback)
            Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSoundHandle, GetCurrentPosition(), 1.0f);
        else if (pxEvent)
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        return true;
    }
    }
    return false;
}
