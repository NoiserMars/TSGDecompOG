// Wii command console platform layer: border, font scale, untextured background, black colour.
#include "Asura_MemoryManagement_System.h"
#include "Asura_CommandConsole.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_CommandConsole::Platform_Initialise()
{
    SetBorderX(7.5f);
    SetFontScale(0.55f);
    SetTexture(-1);
    SetBackgroundColour(0xFF000000);
}
