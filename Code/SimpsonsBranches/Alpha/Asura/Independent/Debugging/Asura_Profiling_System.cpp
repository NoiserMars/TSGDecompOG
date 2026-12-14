// Profiling system, 64 timer slots. Slots are created, reset and destroyed. Start / stop timing (stop accumulates
// min, max and total ticks plus a trigger count); total readable in seconds.
#include "Asura_Timers_Prototype.h"
#include "Asura_Profiling_System.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Per-slot start time, and the slots.
static unsigned int g_axStartTimes[64];
Asura_Profiling_System::Timer Asura_Profiling_System::s_axTimers[64];

void Asura_Profiling_System::Initialise()
{
    for (int i = 0; i < 64; i++)
        s_axTimers[i].m_ucInUse = 0;
}

// Takes a free slot and resets it; -1 if every slot is in use.
int Asura_Profiling_System::CreateTimer()
{
    for (int i = 0; i < 64; i++) {
        if (!s_axTimers[i].m_ucInUse) {
            ResetTimer(i);
            return i;
        }
    }
    return -1;
}

void Asura_Profiling_System::DestroyTimer(const int iTimerHandle)
{
    s_axTimers[iTimerHandle].m_ucInUse = 0;
}

void Asura_Profiling_System::ResetTimer(const int iTimerHandle)
{
    s_axTimers[iTimerHandle].m_xTotalDuration = 0;
    s_axTimers[iTimerHandle].m_uTriggerCount = 0;
    s_axTimers[iTimerHandle].m_ucInUse = s_axTimers[iTimerHandle].m_ucTiming = 0;
    s_axTimers[iTimerHandle].m_ucInUse = 1;
}

void Asura_Profiling_System::StartTiming(const int iTimerHandle)
{
    if (s_axTimers[iTimerHandle].m_ucInUse == 1 && !s_axTimers[iTimerHandle].m_ucTiming) {
        s_axTimers[iTimerHandle].m_ucTiming = 1;
        g_axStartTimes[iTimerHandle] = Asura_Timers::GetCurTicks();
    }
}

// Stops a running timer and records the duration. Returns it in ticks, 0 if the timer wasn't running.
unsigned int Asura_Profiling_System::StopTiming(const int iTimerHandle)
{
    if (s_axTimers[iTimerHandle].m_ucInUse == 1 && s_axTimers[iTimerHandle].m_ucTiming == 1) {
        unsigned int uDuration = Asura_Timers::GetElapsedTicks(g_axStartTimes[iTimerHandle]);
        if (uDuration < s_axTimers[iTimerHandle].m_xMinDuration)
            s_axTimers[iTimerHandle].m_xMinDuration = uDuration;
        if (uDuration > s_axTimers[iTimerHandle].m_xMaxDuration)
            s_axTimers[iTimerHandle].m_xMaxDuration = uDuration;
        s_axTimers[iTimerHandle].m_xTotalDuration += uDuration;
        s_axTimers[iTimerHandle].m_uTriggerCount++;
        s_axTimers[iTimerHandle].m_ucTiming = 0;
        return uDuration;
    }
    return 0;
}

float Asura_Profiling_System::GetTotalDuration(const int iTimerHandle)
{
    return Asura_Timers::TicksToSeconds(s_axTimers[iTimerHandle].m_xTotalDuration);
}
