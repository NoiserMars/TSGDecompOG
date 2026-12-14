// Project special-effect hooks. The special effects themselves are Simp_SpecialFX's; the other hooks are empty.
#include "Asura_MemoryManagement_System.h"
#include "Asura_SpecialFX_System.h"
#include "Asura_Decal_System.h"
#include "Asura_Beam_System.h"
#include "Asura_RGBA.h"
#include "Simp_SpecialFX.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Outline and darken colours from Simp_SpecialFX.h (opaque black and quarter-alpha black). Every file that
// includes it gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

void Asura_SpecialFX_System::Project_Initialise()
{
    Simp_SpecialFX::Initialise();
}

void Asura_SpecialFX_System::Project_Shutdown()
{
    Simp_SpecialFX::Shutdown();
}

void Asura_SpecialFX_System::Project_Reset()
{
}

void Asura_SpecialFX_System::Project_Update()
{
}

void Asura_SpecialFX_System::Project_Render()
{
}

void Asura_SpecialFX_System::Project_RenderLate()
{
}

void Asura_Decal_System::Project_SetupTemplates()
{
}

void Asura_Beam_System::Project_Initialise()
{
}

void Asura_Beam_System::Project_Reset()
{
}

void Asura_Beam_System::Project_Shutdown()
{
}
