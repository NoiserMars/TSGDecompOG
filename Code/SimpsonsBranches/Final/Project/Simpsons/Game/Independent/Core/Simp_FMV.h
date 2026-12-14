#ifndef SIMP_FMV_H
#define SIMP_FMV_H

#include "Asura_LocalisedText.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Rumble_System.h"
#include "Asura_FileAccess.h"

#include "Asura_String.h"   // Asura_PrintfToBfr

#include "Asura_FMVSubtitles.h"
#include "Asura_HashedLocalisedText.h"

// FMV playback, optional subtitles, optionally skippable. Actual Wii playback is in Platform_PlayFMV.
class Simp_FMV {
public:
    static void PlayFMV(const char *pcFMVName, const char *pcFMVPath, bool bSubtitles, bool bSkippable);
    static void Platform_PlayFMV(const char *pcFMVName, const char *pcFMVPath, bool bSubtitles, bool bSkippable);
};

#endif
