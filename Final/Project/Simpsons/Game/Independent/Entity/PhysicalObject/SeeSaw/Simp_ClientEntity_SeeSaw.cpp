// Client see-saw: TSG client physical object, always counts as moving, plays the sound events the server sends.
// Endless event -> plays into the see-saw's own handle (stops the previous one); anything else plays once at its pos.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_SeeSaw.h"
#include "Asura_Message.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Sets the classification. A see-saw always counts as moving and starts with no sound playing.
Simp_ClientEntity_SeeSaw::Simp_ClientEntity_SeeSaw() : m_iSoundHandle(-1)
{
    Classification = SIMP_ENTITYCLASS_SEESAW;
    m_bEntityAlwaysMoves = true;
}

// Plays a sound-event message (first word is the event hash). Any other message goes to the physical object.
bool Simp_ClientEntity_SeeSaw::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_PLAYSOUNDEVENT)
    {
        Asura_Sound_Event *pxEvent =
            Asura_Sound_Event_Storage::s_xHandler.FindEvent(*static_cast<const unsigned int *>(pxMsg->m_pData));

        if (m_iSoundHandle != -1)
        {
            Asura_Sound_Event_System::Stop(m_iSoundHandle);
            m_iSoundHandle = -1;
        }

        if (pxEvent && pxEvent->m_bEndlessPlayback)
        {
            if (pxEvent) Asura_Sound_Event_System::PlayEvent(pxEvent, &m_iSoundHandle, GetCurrentPosition(), 1.0f);
        }
        else
        {
            if (pxEvent) Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
        return true;
    }

    return Simp_ClientEntity_PhysicalObject::HandleMessage(pxMsg);
}

// Creates a see-saw from its creation message and places its shape.
void Simp_ClientEntity_SeeSaw::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_SeeSaw *pxSeeSaw = new Simp_ClientEntity_SeeSaw;
    pxSeeSaw->HandleMessage(pxMsg);
    pxSeeSaw->InitialiseShapePositionAndOrientation();
}
