// Wii skybox layer. Render setup and rendering go to the Wii skybox; skybox objects always modify the fog.
#include "Asura_MemoryManagement_System.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Wii_Skybox.h"
#include "Asura_Skybox.h"
void Asura_Skybox::Platform_DoRenderSetup()
{
    Asura_Wii_Skybox::DoRenderSetup();
}

void Asura_Skybox::Platform_Reset()
{
}

void Asura_Skybox::Platform_Initialise()
{
}

void Asura_Skybox::Platform_Render()
{
    Asura_Wii_Skybox::Render();
}

void Asura_Skybox::Platform_Shutdown()
{
}

bool Asura_Skybox::Platform_ShouldModifyFogForSkyboxObjects()
{
    return true;
}
