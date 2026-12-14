// Lights chunk. Sets the ambient colour; reads the entity ambient colour (also packed as a rounded 0xRRGGBB), the
// bottom (hemisphere) ambient colour and the hemisphere ambient flag; allocates light storage and reads every light;
// then builds the static photon list. Light visibility chunks are unused.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Lights.h"
#include "Asura_Light.h"
#include "Asura_Lighting_System.h"
#include "Asura_FileAccess.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Rounds to the nearest integer.
static inline int RoundToInt(float fValue)
{
    return (int)(fValue > 0.0f ? 0.5f + fValue : fValue - 0.5f);
}

bool Asura_Chunk_Lights::Process(int fileHandle) const
{
    Asura_Lighting_System::AmbientR = AmbientR;
    Asura_Lighting_System::AmbientG = AmbientG;
    Asura_Lighting_System::AmbientB = AmbientB;
    Asura_FileAccess::ReadData(fileHandle, &Asura_Lighting_System::s_fEntityAmbientR, 4, false);
    Asura_FileAccess::ReadData(fileHandle, &Asura_Lighting_System::s_fEntityAmbientG, 4, false);
    Asura_FileAccess::ReadData(fileHandle, &Asura_Lighting_System::s_fEntityAmbientB, 4, false);
    Asura_Lighting_System::s_uEntityAmbientRGB = (RoundToInt(255.0f * Asura_Lighting_System::s_fEntityAmbientR) << 16) |
                                                 (RoundToInt(255.0f * Asura_Lighting_System::s_fEntityAmbientG) << 8) |
                                                 RoundToInt(255.0f * Asura_Lighting_System::s_fEntityAmbientB);
    Asura_FileAccess::ReadData(fileHandle, &Asura_Lighting_System::s_fBottomAmbientR, 4, false);
    Asura_FileAccess::ReadData(fileHandle, &Asura_Lighting_System::s_fBottomAmbientG, 4, false);
    Asura_FileAccess::ReadData(fileHandle, &Asura_Lighting_System::s_fBottomAmbientB, 4, false);
    {
        unsigned int uUseHemisphereAmbient;
        Asura_FileAccess::ReadData(fileHandle, &uUseHemisphereAmbient, 4, false);
        Asura_Lighting_System::s_bUseHemisphereAmbient = uUseHemisphereAmbient != 0;
    }
    Asura_Lighting_System::LightStorage = new Asura_Light[NumberOfLights];
    Asura_Light source;
    for (int i = 0; i < NumberOfLights; i++) {
        Asura_Light *light = Asura_Lighting_System::AllocateLight();
        if (!light)
            return false;
        Asura_FileAccess::ReadData(fileHandle, &source, sizeof(Asura_Light), false);
        *light = source;
        *light = source;
    }
    Asura_Lighting_System::MakeStaticPhotonsList();
    return true;
}

// Light visibility chunks are refused.
bool Asura_Chunk_LightVisibilities::Process(int fileHandle) const
{
    return false;
}
