// Game FMV subtitle settings: on/off from the options menu, opaque white.
#include "Asura_MemoryManagement_System.h"
#include "Asura_FMVSubtitles.h"
#include "Simp_Menus.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_FMVSubtitles::Project_ShouldDisplaySubtitles()
{
    return Simp_Menus::s_bSubtitlesOn;
}

unsigned int Asura_FMVSubtitles::Project_GetTextARGB()
{
    return 0xFFFFFFFF;
}
