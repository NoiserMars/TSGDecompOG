// Project sound hooks. The core sound bank is Sounds\GmSnd.asrBE; every sound loads and keeps its volume, pan and
// fade.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Sound_System.h"
#include "Asura_ChunkLoading_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Sound_System::LoadCoreProjectSounds()
{
    LoadAsuraFile("Sounds\\GmSnd.asrBE");
}

void Asura_Sound_System::Project_Update()
{
}

bool Asura_Sound_System::Project_Adjust3dVolumePanAndFade(const int iSound, float &fVolume, float &fPan, float &fFade)
{
    return true;
}

bool Asura_Sound_System::Project_Adjust2dVolume(const int iSound, float &fVolume)
{
    return true;
}

bool Asura_Sound_System::Project_ShouldLoadSound(Asura_Sound_ID eSound)
{
    return true;
}
