// Client volume trigger, client half (classification 40). Reserved chunk word skipped. Occupied while any active
// camera's position is inside one of the volumes; un-triggered once deactivated.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_ClientVolumeTrigger.h"
#include "Asura_Camera.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ClientEntity_ClientVolumeTrigger::Asura_ClientEntity_ClientVolumeTrigger(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ClientEntity_AdvancedVolumeTrigger(uGuid, pcChunkBuffer)
{
    Classification = AsuraEntityClass_ClientVolumeTrigger;
    pcChunkBuffer += sizeof(int);
}

bool Asura_ClientEntity_ClientVolumeTrigger::IsVolumeOccupied()
{
    for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); i++) {
        Asura_Camera::SetCameraIndex(i);
        if (Asura_Camera::IsCameraActive() && Contains(Asura_Camera::GetPosition()))
            return true;
    }
    return false;
}

void Asura_ClientEntity_ClientVolumeTrigger::Update()
{
    Asura_ClientEntity_Trigger::Update();
    if (m_bHasAlreadyTriggered && !m_bActive) {
        m_bHasAlreadyTriggered = false;
        OnUnTrigger();
    }
}
