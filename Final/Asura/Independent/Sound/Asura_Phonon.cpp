// Phonons (placed sound sources), kept by the handler in a hash tree by GUID. Per update: start the sound event when
// active and in range, keep its parameters current, retrigger per its settings, stop it when out of range or
// deactivated.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Phonon.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Sound_Event.h"
#include "Asura_String.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Phonon_Handler Asura_Phonon_System::s_xHandler;
unsigned int Asura_Phonon_System::s_uNextGuid = 100000;
bool Asura_Phonon_System::s_bDisablePhonons;
unsigned int Asura_Phonon_System::s_uNumPlayingPhonons;

// Starts, updates, retriggers or stops the phonon's sound event, and counts it when it is playing.
void Asura_Phonon_Handler::UpdatePhonon(unsigned int uHash, Asura_Phonon *pxPhonon)
{
    if (Asura_Phonon_System::s_bDisablePhonons) {
        Asura_Sound_Event_System::Stop(pxPhonon->m_iSoundEventHandle);
        return;
    }
    bool bPhononInRange = Asura_Sound_System::IsSphereInRange(pxPhonon->m_xPosition, pxPhonon->m_fLargestRadius);
    if (pxPhonon->m_iSoundEventHandle == -1) {
        if (!pxPhonon->m_bIsActive)
            return;
        if (!bPhononInRange)
            return;
        pxPhonon->m_iSoundEventHandle = Asura_Sound_Event_System::CreatePhononInstance(pxPhonon);
        pxPhonon->m_bHasChanged = pxPhonon->m_iSoundEventHandle != -1;
    } else if (!pxPhonon->m_bIsActive) {
        Asura_Sound_Event_System::Stop(pxPhonon->m_iSoundEventHandle);
        return;
    } else if (!bPhononInRange) {
        Asura_Sound_Event_System::Stop(pxPhonon->m_iSoundEventHandle);
        return;
    }
    if (pxPhonon->m_iSoundEventHandle == -1)
        return;

    if (pxPhonon->m_bHasChanged) {
        if (Asura_Sound_Event_System::IsPlaying(pxPhonon->m_iSoundEventHandle))
            Asura_Sound_Event_System::UpdatePhononInstanceParameters(pxPhonon->m_iSoundEventHandle, pxPhonon);
        pxPhonon->m_bHasChanged = false;
    }
    if (pxPhonon->m_bIsActive) {
        if (!Asura_Sound_Event_System::IsPlaying(pxPhonon->m_iSoundEventHandle)) {
            if (!pxPhonon->m_pxEvent) {
                char szTmp[128];
                Asura_PrintfToBfr(szTmp, "Phonon with GUID=%d has a missing sound event", 128, true,
                                  pxPhonon->m_uGuid);
            } else {
                if (pxPhonon->m_pxEvent->IsEndlessPlayback())
                    pxPhonon->m_bShouldTrigger = true;
                else if (pxPhonon->m_bRetriggerable) {
                    if (pxPhonon->m_bUseRetriggerRadius)
                        pxPhonon->m_bShouldTrigger =
                            Asura_Sound_System::IsSphereInRange(pxPhonon->m_xPosition, pxPhonon->m_fRetriggerRadius);
                    else if (pxPhonon->m_bUseRetriggerBoundingBox)
                        pxPhonon->m_bShouldTrigger = Asura_Sound_System::IsBBInRange(pxPhonon->m_xRetriggerBoundingBox);
                    else
                        pxPhonon->m_bShouldTrigger = true;
                }
                if (pxPhonon->m_bShouldTrigger) {
                    Asura_Sound_Event_System::TriggerPhononInstanceEventPlay(pxPhonon->m_iSoundEventHandle, pxPhonon);
                    pxPhonon->m_bShouldTrigger = false;
                }
            }
        }
    } else {
        Asura_Sound_Event_System::Stop(pxPhonon->m_iSoundEventHandle);
    }
    if (pxPhonon->m_iSoundEventHandle == -1 ? false : Asura_Sound_Event_System::IsPlaying(pxPhonon->m_iSoundEventHandle))
        Asura_Phonon_System::s_uNumPlayingPhonons++;
}

void Asura_Phonon_Handler::SilencePhonon(unsigned int uHash, Asura_Phonon *pxPhonon)
{
    Asura_Sound_Event_System::Stop(pxPhonon->m_iSoundEventHandle);
}

// Adds a phonon; GUID 999 asks for the next free GUID.
Asura_Phonon *Asura_Phonon_Handler::AllocatePhonon(unsigned int uGuid)
{
    if (uGuid == ASURA_GUID_UNREGISTERED) {
        while (GetPhonon(Asura_Phonon_System::s_uNextGuid))
            Asura_Phonon_System::s_uNextGuid++;
        uGuid = Asura_Phonon_System::s_uNextGuid++;
    } else if (uGuid >= Asura_Phonon_System::s_uNextGuid) {
        Asura_Phonon_System::s_uNextGuid = uGuid + 1;
    }
    Asura_Phonon *pxPhonon = m_xPhononTree.AddNode(uGuid);
    if (!pxPhonon)
        return 0;
    pxPhonon->m_uGuid = uGuid;
    pxPhonon->m_bShouldTrigger = true;
    pxPhonon->m_iSoundEventHandle = -1;
    pxPhonon->m_bIsActive = false;
    return pxPhonon;
}

void Asura_Phonon_System::Initialise()
{
}

void Asura_Phonon_System::Shutdown()
{
    Asura_Phonon_Handler &xHandler = s_xHandler;
    xHandler.Silence();
    xHandler.Reset();
    s_uNextGuid = 100000;
}

void Asura_Phonon_System::Reset()
{
    Asura_Phonon_Handler &xHandler = s_xHandler;
    xHandler.Silence();
    xHandler.Reset();
    s_uNextGuid = 100000;
}

// Stops every phonon's sound event.
void Asura_Phonon_System::Silence()
{
    s_xHandler.Silence();
}

void Asura_Phonon::Activate()
{
    m_bIsActive = true;
}

void Asura_Phonon::Deactivate()
{
    m_bIsActive = false;
}

void Asura_Phonon::Trigger()
{
    m_bIsActive = true;
    m_bShouldTrigger = true;
}

void Asura_Phonon::SetPosition(const Asura_Vector_3 &xPosition)
{
    m_xPosition = xPosition;
    if (m_iSoundEventHandle != -1)
        Asura_Sound_Event_System::UpdatePosition(m_iSoundEventHandle, m_xPosition);
}

// Hearing radius: half the outer cuboid's diagonal, or the outer radius.
void Asura_Phonon::CalculateLargestRadius()
{
    if (m_bUseCuboidFalloff)
        m_fLargestRadius = m_xOuterCuboidRadius.Magnitude();
    else
        m_fLargestRadius = m_fOuterRadius;
}
