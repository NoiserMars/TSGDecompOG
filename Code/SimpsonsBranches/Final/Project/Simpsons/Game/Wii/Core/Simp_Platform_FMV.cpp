// Wii half of the TSG FMV player. Movies play through Bink, with subtitles, sized to the screen.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Platform_FMV.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// The movie playing now, minus its extension, for the size callback.
static const char *g_szLastFilenameNoExt;

static void VideoSizeCallback(Asura_Wii_Bink::Movie_Render_Params &xParams);

// With subtitles a movie lives under ntsc/<language>/[<path>/]<name>, otherwise under ntsc/[<path>/]<name>.
// The language folder here is always "en", even though the current language still gets queried.
// NOTE: the buffer sizes 32 and 31 are what the game passes.
void Simp_FMV::Platform_PlayFMV(const char *pcFMVName, const char *pcFMVPath, bool bSubtitles, bool bSkippable)
{
    char acFileName[32];
    Asura_LocalisedText::GetCurrentLanguage();
    const char *pcRegion = "ntsc";
    const char *pcLanguage = "en";

    if (bSubtitles)
    {
        if (pcFMVPath)
        {
            Asura_PrintfToBfr(acFileName, "%s/%s/%s/%s", 32, true, pcRegion, pcLanguage, pcFMVPath, pcFMVName);
        }
        else
        {
            Asura_PrintfToBfr(acFileName, "%s/%s/%s", 31, true, pcRegion, pcLanguage, pcFMVName);
        }
    }
    else
    {
        if (pcFMVPath)
        {
            Asura_PrintfToBfr(acFileName, "%s/%s/%s", 31, true, pcRegion, pcFMVPath, pcFMVName);
        }
        else
        {
            Asura_PrintfToBfr(acFileName, "%s/%s", 31, true, pcRegion, pcFMVName);
        }
    }

    g_szLastFilenameNoExt = pcFMVName;
    Asura_Wii_Bink::PlayFMV(acFileName, 0, bSkippable, VideoSizeCallback, Asura_FMVSubtitles::RenderSubtitleByTime);
    g_szLastFilenameNoExt = 0;
}

// Four named movies keep their height and get narrowed to 3:4 of it. Every other movie keeps
// its width and gets widened by 4:3. Both cases are centred.
static void VideoSizeCallback(Asura_Wii_Bink::Movie_Render_Params &xParams)
{
    if (stricmp(g_szLastFilenameNoExt, "gracie") && stricmp(g_szLastFilenameNoExt, "bsh_01c") &&
        stricmp(g_szLastFilenameNoExt, "bsh_01d") && stricmp(g_szLastFilenameNoExt, "bsh_01e"))
    {
        if (!xParams.m_bWideScreen)
        {
            float fScreenWidth = (float)Asura_GX::GetScreenWidth();
            xParams.m_fDisplayWidth = (4.0f / 3.0f) * fScreenWidth;
            xParams.m_fDisplayLeft = 0.5f * (fScreenWidth - xParams.m_fDisplayWidth);
        }
    }
    else
    {
        if (!xParams.m_bWideScreen)
        {
            float fScreenHeight = (float)Asura_GX::GetScreenHeight();
            xParams.m_fDisplayHeight = 0.75f * fScreenHeight;
            xParams.m_fDisplayTop = 0.5f * (fScreenHeight - xParams.m_fDisplayHeight);
        }
    }
}
