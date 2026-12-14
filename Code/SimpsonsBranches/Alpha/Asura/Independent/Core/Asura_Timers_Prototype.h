#ifndef ASURA_TIMERS_H
#define ASURA_TIMERS_H

// Prototype Asura_Timers: the tick functions the profiling code uses (public wrappers over private platform calls).
// Only what these files use is declared.
// NOTE: uses the retail header's include guard, so a file never sees both.

// Game timer tick functions.
class Asura_Timers {
public:
    static unsigned int GetCurTicks() { return Platform_GetCurTicks(); }
    static unsigned int GetElapsedTicks(unsigned int uStartTicks) { return Platform_GetElapsedTicks(uStartTicks); }
    static float TicksToSeconds(unsigned int uTicks) { return Platform_TicksToSeconds(uTicks); }

private:
    static unsigned int Platform_GetCurTicks();
    static unsigned int Platform_GetElapsedTicks(unsigned int uStartTicks);
    static float Platform_TicksToSeconds(unsigned int uTicks);
};

#endif
