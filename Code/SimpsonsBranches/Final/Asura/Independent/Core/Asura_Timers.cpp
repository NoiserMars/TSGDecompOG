// Engine timers. Frame time and rate (5 fps minimum cap, smoothed over the last ten frames), game time and its
// scale, fixed frame time, server absolute time.
#include "Asura_Timers.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
float Asura_Timers::s_fLocalUnscaledTime;
float Asura_Timers::s_fLocalScaledTime;
float Asura_Timers::s_fPreviousFrameTime;
float Asura_Timers::s_fFrameRate;
float Asura_Timers::s_fSmoothedFrameRate;
float Asura_Timers::s_fFrameTime;
float Asura_Timers::s_fGameTime;
float Asura_Timers::s_fGameTimeScale;
float Asura_Timers::s_fTickFrequency;
unsigned int Asura_Timers::s_uFrameNumber;
unsigned int Asura_Timers::s_uMilliSecondsSinceStart;
float Asura_Timers::s_fServerAbsoluteTime;
float Asura_Timers::s_fTicksPerMilliSecond;
float Asura_Timers::s_fFixedFrameRate;
float Asura_Timers::s_fFixedFrameTime;
float Asura_Timers::s_fActualFrameRate;
float Asura_Timers::s_fActualFrameTime;
float Asura_Timers::s_fMaxFrameRate;
bool Asura_Timers::s_bSystemPause;
static float g_fFixedGameTime;
static float g_afFPSTable[10];
static unsigned int g_uCurFPSTableEntry;

#include "Asura_CommandConsole.h"

// Starts the frame count; adds the Game.TimeScale console variable (0 to 2).
void Asura_Timers::Initialise()
{
    Platform_Initialise();
    s_uFrameNumber = 0;
    s_uMilliSecondsSinceStart = 0;
    Reset();
    Asura_CommandConsole::AddVar(L"Game.TimeScale", &s_fGameTimeScale, 0.0f, 2.0f,
                                Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

// Restarts every timer at the platform's default frame rate.
void Asura_Timers::Reset()
{
    Platform_Reset();
    s_fTickFrequency = Platform_GetTickFrequency();
    s_fTicksPerMilliSecond = 0.001f * s_fTickFrequency;
    s_fFrameRate = Platform_GetDefaultFrameRate();
    s_fSmoothedFrameRate = s_fFrameRate;
    s_fFrameTime = 1.0f / s_fSmoothedFrameRate;
    s_fLocalUnscaledTime = 0.0f;
    s_fLocalScaledTime = 0.0f;
    g_fFixedGameTime = 0.0f;
    s_fFixedFrameRate = 0.0f;
    s_fFixedFrameTime = 0.0f;
    s_fPreviousFrameTime = s_fFrameTime;
    s_fActualFrameTime = s_fFrameTime;
    s_fActualFrameRate = s_fFrameRate;
    for (unsigned int u = 0; u < 10; ++u) g_afFPSTable[u] = s_fFrameRate;
    s_fGameTimeScale = 1.0f;
    s_fServerAbsoluteTime = 0.0f;
}

void Asura_Timers::Shutdown() { Platform_Shutdown(); }

// Once a frame: waits out the fixed frame time if set, then works out this frame's time, game time, smoothed frame
// rate and server time.
void Asura_Timers::HandlePrimaryTimer()
{
    if (s_fFixedFrameTime > 0.0f) {
        do {} while (static_cast<float>(Platform_GetTicksInFrame()) / s_fTickFrequency < s_fFixedFrameTime);
    }
    Platform_Update();
    unsigned int uTicksThisFrame = Platform_GetTicksThisFrame();
    float floatTicks = static_cast<float>(uTicksThisFrame);
    float milliseconds = floatTicks / s_fTicksPerMilliSecond;
    if (milliseconds > 0.0f) milliseconds = 0.5f + milliseconds;
    else milliseconds = milliseconds - 0.5f;
    float uncappedFrameTime = floatTicks / s_fTickFrequency;
    s_fPreviousFrameTime = s_fFrameTime;
    int iMilliseconds = static_cast<int>(milliseconds);
    s_uMilliSecondsSinceStart += iMilliseconds;
    if (uTicksThisFrame != 0) s_fFrameRate = s_fTickFrequency / floatTicks;
    else s_fFrameRate = Platform_GetDefaultFrameRate();
    if (s_fFrameRate < 5.0f) s_fFrameRate = 5.0f;
    s_fActualFrameRate = s_fFrameRate;
    s_fFrameTime = 1.0f / s_fActualFrameRate;
    s_fActualFrameTime = s_fFrameTime;
    s_fLocalUnscaledTime += s_fFrameTime;
    if (g_fFixedGameTime > 0.0f) s_fGameTime = g_fFixedGameTime * GetGameTimeScale();
    else s_fGameTime = s_fFrameTime * GetGameTimeScale();
    s_fLocalScaledTime += s_fGameTime;
    ++s_uFrameNumber;
    g_afFPSTable[g_uCurFPSTableEntry++] = s_fFrameRate;
    if (g_uCurFPSTableEntry == 10) g_uCurFPSTableEntry = 0;
    float fpsSum = 0.0f;
    for (unsigned int i = 0; i < 10; ++i) fpsSum += g_afFPSTable[i];
    s_fSmoothedFrameRate = 0.1f * fpsSum;
    s_fServerAbsoluteTime += uncappedFrameTime;
}

// Time so far in the current frame, in seconds.
float Asura_Timers::GetTimeInFrame()
{
    float fTicksThisFrame = static_cast<float>(Platform_GetTicksInFrame());
    return fTicksThisFrame / s_fTickFrequency;
}

// DOES_NOTHING: server time is never synchronised in this build.
void Asura_Timers::UpdateServerAbsoluteTime(float fNewServerTime, float fCurrentLatency, bool bInstant) {}
bool Asura_Timers::HasServerAbsoluteTimeBeenSynchronised() { return false; }
