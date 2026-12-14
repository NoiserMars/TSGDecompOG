// FMV playback, with the movie's subtitles if asked for.
#include "Asura_MemoryManagement_System.h"
#include "Simp_FMV.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Plays a movie with rumble stopped. With subtitles: loads the current language's subtitle file first (if any),
// unloads its text page after.
void Simp_FMV::PlayFMV(const char *pcFMVName, const char *pcFMVPath, bool bSubtitles, bool bSkippable)
{
    if (bSubtitles) {
        Asura_FMVSubtitles::Initialise();
        char acSubtitleFile[32];
        Asura_PrintfToBfr(acSubtitleFile, "subtitle\\%s\\%s.asrBE", sizeof(acSubtitleFile), true,
                          Asura_LocalisedText::GetTwoCharCodeForCurLang(), pcFMVName);
        if (Asura_FileAccess::Platform_FileExists(acSubtitleFile))
            Asura_ChunkLoading_System::LoadAsuraFile(acSubtitleFile, 0);
    }
    Asura_Rumble_System::StopAllRumbling();
    Platform_PlayFMV(pcFMVName, pcFMVPath, bSubtitles, bSkippable);
    if (bSubtitles) {
        Asura_HashedLocalisedText::UnloadPage(0x25c2af8a);   // "Cutscene"
        Asura_FMVSubtitles::Shutdown();
    }
}
