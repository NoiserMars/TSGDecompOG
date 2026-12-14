#ifndef ASURA_PROFILING_SYSTEM_H
#define ASURA_PROFILING_SYSTEM_H

//-----------------------------------------------------------------------------
// Purpose: Profiling system. 64 timer slots accumulating min, max and total ticks of what they time, and a run count.
//-----------------------------------------------------------------------------
class Asura_Profiling_System {
public:
    class Timer {
    public:
        unsigned int m_xTotalDuration;              // 0x00 total ticks
        unsigned int m_xMinDuration;                // 0x04 shortest run, in ticks
        unsigned int m_xMaxDuration;                // 0x08 longest run, in ticks
        unsigned int m_uTriggerCount;               // 0x0C number of runs
        unsigned char m_ucInUse : 1;                // 0x10 bit 0: the slot is taken
        unsigned char m_ucTiming : 1;               // 0x10 bit 1: timing is running
    };

    static void Initialise();
    static int CreateTimer();
    static void DestroyTimer(const int iTimerHandle);
    static void ResetTimer(const int iTimerHandle);
    static void StartTiming(const int iTimerHandle);
    static unsigned int StopTiming(const int iTimerHandle);
    static float GetTotalDuration(const int iTimerHandle);

    static Timer s_axTimers[64];
};
typedef char AsuraProfilingTimerSize[sizeof(Asura_Profiling_System::Timer) == 20 ? 1 : -1];

#endif
