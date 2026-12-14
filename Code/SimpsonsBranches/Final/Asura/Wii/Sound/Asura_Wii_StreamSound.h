#ifndef ASURA_WII_STREAMSOUND_H
#define ASURA_WII_STREAMSOUND_H

#include "Asura_Sound_System.h"

class Asura_Wii_Bink;
// Wii streamed sounds; each of the two streams plays as a Bink movie.
class Asura_Wii_StreamSound {
public:
    static void Initialise();
    static void Shutdown();
    static bool Create(int iIndex, const char *pcFilename, Asura_Sound_System::SoundGroup eSoundGroup);
    static void Play(int iIndex, bool bLooping);
    static void Stop(int iIndex);
    static void Release(int iIndex);
    static void Update();
    static void Pause(int iIndex);
    static void Resume(int iIndex);
    static void SetVolume(int iIndex, float fVolume);
    static void UpdateVolume();
    static float GetLength(int iIndex);
    static float GetPosition(int iIndex);
    static bool IsFinished(int iIndex);

    static Asura_Wii_Bink *s_axStreamingSounds;
};

#endif
