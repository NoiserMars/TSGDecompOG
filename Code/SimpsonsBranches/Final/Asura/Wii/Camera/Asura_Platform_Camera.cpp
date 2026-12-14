// The Wii camera's near and far clip defaults.
#include "Asura_MemoryManagement_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Camera.h"   // Asura_CameraData
void Asura_CameraData::Platform_InitialiseNearFarClip()
{
    m_fFarClip = 2000.0f;
    m_fNearClip = 0.25f;
}
