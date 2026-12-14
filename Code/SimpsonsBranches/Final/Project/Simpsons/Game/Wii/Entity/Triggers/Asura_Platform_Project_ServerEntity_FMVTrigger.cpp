// Wii project hook for the FMV trigger. A trigger enabled for the Wii plays its FMV with no path, subtitles on and
// skipping allowed.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ServerEntity_FMVTrigger.h"
#include "Simp_FMV.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_ServerEntity_FMVTrigger::PlatformProject_PlayFMV() const
{
    if (m_bWii)
        Simp_FMV::PlayFMV(m_xFMVName.Buffer, 0, true, true);
}
