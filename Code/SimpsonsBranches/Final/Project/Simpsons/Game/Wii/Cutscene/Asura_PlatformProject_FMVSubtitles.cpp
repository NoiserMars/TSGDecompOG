// Wii FMV subtitle settings. Default font, 0.75 scale, box along the bottom of the screen, text bottom-justified.
#include "Asura_MemoryManagement_System.h"
#include "Asura_FMVSubtitles.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Font_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_FMVSubtitles::PlatformProject_GetFontHandleForSubtitles()
{
    return 0;
}

float Asura_FMVSubtitles::PlatformProject_GetFontScale()
{
    return 0.75f;
}

void Asura_FMVSubtitles::PlatformProject_GetBoundingRect(const wchar_t *&pwszText, Asura_Bounding_Rectangle &xRect,
                                                         unsigned int &uFlags)
{
    xRect.MinX = 0.075f;
    xRect.MaxX = 0.914f;
    xRect.MinY = 0.0f;
    xRect.MaxY = 0.905f;
    uFlags |= ASURA_TEXTFORMAT_VERTICALBOTTOMJUSTIFIED;
}
