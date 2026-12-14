// Weather system chunk. Pre-version-10 chunks carry shelter records (36 bytes each), skipped. Glow tint is packed ARGB,
// unpacked from the low byte up (blue, green, red, alpha).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_WeatherSystem.h"
#include "Asura_FileAccess.h"
#include "Asura_Weather_System.h"
#include "Asura_Glow_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Extra header of an old-version chunk: shelter count and padding (24 bytes).
class OldVersionExtraHeaderData {
public:
    unsigned int uNumShelters;
    unsigned int auPad[5];
};

bool Asura_Chunk_WeatherSystem::Process(int iFileHandle) const
{
    Asura_Weather_System::Reset();
    if (Version <= 9) {
        OldVersionExtraHeaderData xExtraHdrData;
        Asura_FileAccess::ReadData(iFileHandle, &xExtraHdrData, sizeof(xExtraHdrData), false);
        if (xExtraHdrData.uNumShelters)
            Asura_FileAccess::SkipData(iFileHandle, xExtraHdrData.uNumShelters * 36);
    }
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_uSunFlags, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_xSunPos, 12, false);
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_fSunColourR, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_fSunColourG, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_fSunColourB, 4, false);
    {
        unsigned int uColour;
        float fLevel;
        Asura_RGBA xColour;
        Asura_FileAccess::ReadData(iFileHandle, &uColour, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fLevel, 4, false);
        xColour.m_fB = (int)(uColour & 0xff) / 255.0f;
        xColour.m_fG = (int)((uColour >> 8) & 0xff) / 255.0f;
        xColour.m_fR = (int)((uColour >> 16) & 0xff) / 255.0f;
        xColour.m_fA = (int)((uColour >> 24) & 0xff) / 255.0f;
        Asura_Glow_System::SetGlowTint(xColour);
        Asura_Glow_System::SetGlowLevel(fLevel);
    }
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_fHorizonGlareSizeDown, 4, false);
    Asura_FileAccess::ReadData(iFileHandle, &Asura_Weather_System::s_fHorizonGlareSizeUp, 4, false);
    return true;
}
