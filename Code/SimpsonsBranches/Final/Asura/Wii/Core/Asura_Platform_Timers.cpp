#include "Asura_Timers.h"
#include "Asura_MemoryManagement_System.h"

extern "C" unsigned long OSGetTick();

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
static unsigned int g_uLastTickCount;
static float g_fFrequency = static_cast<float>(*reinterpret_cast<unsigned long *>(0x800000f8) >> 2);
static float g_fTickLength = 1.0f / g_fFrequency;

void Asura_Timers::Platform_Initialise() {}
void Asura_Timers::Platform_Reset() { g_uLastTickCount = OSGetTick(); }
void Asura_Timers::Platform_Shutdown() {}

void Asura_Timers::Platform_Update()
{
    if (s_fMaxFrameRate > 0.0f) {
        float fMinFrameTime = 1.0f / s_fMaxFrameRate;
        do {} while (GetTimeInFrame() < fMinFrameTime);
    }
}

unsigned int Asura_Timers::Platform_GetTicksThisFrame()
{
    unsigned int ticks = OSGetTick();
    unsigned int previous = g_uLastTickCount;
    g_uLastTickCount = ticks;
    return ticks - previous;
}

unsigned int Asura_Timers::Platform_GetTicksInFrame()
{
    return OSGetTick() - g_uLastTickCount;
}

float Asura_Timers::Platform_GetTickFrequency() { return g_fFrequency; }
float Asura_Timers::Platform_GetDefaultFrameRate() { return 60.0f; }
