#ifndef ASURA_TIMERS_H
#define ASURA_TIMERS_H

//-----------------------------------------------------------------------------
// Purpose: Game timers. Frame time and rate, game time and scale, local time, frame number, time shared with the
//          server.
//-----------------------------------------------------------------------------
class Asura_Timers {
    static void Platform_Initialise();
    static void Platform_Reset();
    static void Platform_Shutdown();
    static void Platform_Update();
    static unsigned int Platform_GetTicksThisFrame();
    static unsigned int Platform_GetTicksInFrame();
    static float Platform_GetTickFrequency();
    static float Platform_GetDefaultFrameRate();

public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void HandlePrimaryTimer();
    static float GetTimeInFrame();
    static void UpdateServerAbsoluteTime(float fNewServerTime, float fCurrentLatency, bool bInstant);
    static bool HasServerAbsoluteTimeBeenSynchronised();
    static void SetGameTimeScale(float scale) { s_fGameTimeScale = scale; }
    static bool GetSystemPause() { return s_bSystemPause; }
    static void SetSystemPause(bool bPause) { s_bSystemPause = bPause; }
    static float GetGameTimeScale()
    {
        if (s_bSystemPause) return 0.0f;
        return s_fGameTimeScale;
    }
    static float GetFrameTime() { return s_fFrameTime; }
    static float GetActualFrameTime() { return s_fActualFrameTime; }
    static float GetGameTimeSlice() { return s_fGameTime; }
    static float GetLocalUnscaledTime() { return s_fLocalUnscaledTime; }
    static float GetLocalScaledTime() { return s_fLocalScaledTime; }
    static unsigned int GetFrameNumber() { return s_uFrameNumber; }
    static float GetServerAbsoluteTime() { return s_fServerAbsoluteTime; }

    static float s_fLocalUnscaledTime;
    static float s_fLocalScaledTime;
private:
    static float s_fPreviousFrameTime;
public:
    static float s_fFrameRate;
    static float s_fSmoothedFrameRate;
    static float s_fFrameTime;
    static float s_fGameTime;
private:
    static float s_fGameTimeScale;
    static float s_fTickFrequency;
public:
    static unsigned int s_uFrameNumber;
    static unsigned int s_uMilliSecondsSinceStart;
    static float s_fServerAbsoluteTime;
private:
    static float s_fTicksPerMilliSecond;
    static float s_fFixedFrameRate;
    static float s_fFixedFrameTime;
    static float s_fActualFrameRate;
    static float s_fActualFrameTime;
    static float s_fMaxFrameRate;
    static bool s_bSystemPause;
};
#endif
