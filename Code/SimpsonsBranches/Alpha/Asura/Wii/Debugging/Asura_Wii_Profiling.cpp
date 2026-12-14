// Wii profiling, up to 64 profile types. Each times CPU via a profiling-system timer, GPU between draw-sync tokens,
// and the command-FIFO bytes it writes. Render draws them as bars against 1/60 s divisions (CPU, GPU, FIFO rows);
// the division count only settles down after eight shorter frames.
#include "Asura_Wii_Profiling.h"
#include "Asura_Profiling_System.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_Render.h"
#include "Asura_Overlay_Quad.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#define OS_BUS_CLOCK (*(unsigned long *)0x800000F8)
#define OS_TIMER_CLOCK (OS_BUS_CLOCK / 4)
#define OSTicksToMilliseconds(ticks) ((ticks) / (OS_TIMER_CLOCK / 1000))

// Render on / off flag; per profile type the timer, FIFO start and size, GPU start and duration, bar colour.
bool Asura_Wii_Profiling::s_bRenderingEnabled;

static int g_aiProfileTimerHandles[64];
static void *g_aiProfileFifoBufs[64];
static unsigned int g_aiProfileFifoSizes[64];
static unsigned long g_aiProfileGPUStarts[64];
static unsigned long g_aiProfileGPUDurations[64];

static const unsigned int g_auProfileColours[64] = {
    0xFFDDDDDD, 0xFF2222FF, 0xFF22FF22, 0xFFFF2222, 0xFF22FFFF, 0xFFFFFF22, 0xFFFF22FF, 0xFF000000,
    0xFFFFFFFF, 0xFF5555DD, 0xFF55DD55, 0xFFDD5555, 0xFF55DDDD, 0xFFDDDD55, 0xFFDD55DD, 0xFF555555,
    0xFFDDDDDD, 0xFF2222FF, 0xFF22FF22, 0xFFFF2222, 0xFF22FFFF, 0xFFFFFF22, 0xFFFF22FF, 0xFF222222,
    0xFFFFFFFF, 0xFF5555DD, 0xFF55DD55, 0xFFDD5555, 0xFF55DDDD, 0xFFDDDD55, 0xFFDD55DD, 0xFF555555,
    0xFF000080, 0xFF008000, 0xFF800000, 0xFFFF8000, 0xFFFFC0C0, 0xFFC08000, 0xFFFF22FF, 0xFF222222,
    0xFFFFFFFF, 0xFF5555DD, 0xFF55DD55, 0xFFDD5555, 0xFF55DDDD, 0xFFDDDD55, 0xFFDD55DD, 0xFF555555,
    0xFFDDDDDD, 0xFF2222FF, 0xFF22FF22, 0xFFFF2222, 0xFF22FFFF, 0xFFFFFF22, 0xFFFF22FF, 0xFF222222,
    0xFFFFFFFF, 0xFF5555DD, 0xFF55DD55, 0xFFDD5555, 0xFF55DDDD, 0xFFDDDD55, 0xFFDD55DD, 0xFF555555,
};

// True if a timer handle is in use.
static inline bool IsValidTimerHandle(const int &iTimerHandle)
{
    return iTimerHandle != -1;
}

void Asura_Wii_Profiling::Initialise()
{
    for (int i = 0; i < 64; i++) {
        g_aiProfileTimerHandles[i] = -1;
    }
    Asura_Profiling_System::Initialise();
    Asura_CommandConsole::AddVar(L"Wii.RenderProfileBars", &s_bRenderingEnabled, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Asura_Wii_Profiling::Shutdown()
{
    for (int i = 0; i < 64; i++) {
        if (IsValidTimerHandle(g_aiProfileTimerHandles[i])) {
            Asura_Profiling_System::DestroyTimer(g_aiProfileTimerHandles[i]);
            g_aiProfileTimerHandles[i] = -1;
        }
    }
}

void Asura_Wii_Profiling::RegisterLabel(int iProfileType, const char *szLabel)
{
}

void Asura_Wii_Profiling::StartGPUProfile(int iProfileType)
{
    g_aiProfileGPUStarts[iProfileType] = OSGetTick();
}

void Asura_Wii_Profiling::StopGPUProfile(int iProfileType)
{
    unsigned long uTicks = OSGetTick() - g_aiProfileGPUStarts[iProfileType];
    if (OSTicksToMilliseconds(uTicks) > 33)
        uTicks = 0;
    g_aiProfileGPUDurations[iProfileType] += uTicks;
}

void Asura_Wii_Profiling::StartProfile(int iProfileType)
{
    if (g_aiProfileTimerHandles[iProfileType] == -1)
        g_aiProfileTimerHandles[iProfileType] = Asura_Profiling_System::CreateTimer();
    Asura_Profiling_System::StartTiming(g_aiProfileTimerHandles[iProfileType]);
    GXFifoObj currFifoObj;
    void *pxReadPtr;
    void *pxWritePtr;
    GXGetCPUFifo(&currFifoObj);
    GXGetFifoPtrs(&currFifoObj, &pxReadPtr, &pxWritePtr);
    g_aiProfileFifoBufs[iProfileType] = pxWritePtr;
    AddDrawSyncCallback(0xFFBC + iProfileType);
}

void Asura_Wii_Profiling::StopProfile(int iProfileType)
{
    Asura_Profiling_System::StopTiming(g_aiProfileTimerHandles[iProfileType]);
    GXFifoObj currFifoObj;
    void *pxReadPtr;
    void *pxWritePtr;
    GXGetCPUFifo(&currFifoObj);
    GXGetFifoPtrs(&currFifoObj, &pxReadPtr, &pxWritePtr);
    unsigned int uSize;
    if ((unsigned int)pxWritePtr > (unsigned int)g_aiProfileFifoBufs[iProfileType]) {
        uSize = (unsigned int)pxWritePtr - (unsigned int)g_aiProfileFifoBufs[iProfileType];
    } else {
        GXGetFifoBase(&currFifoObj);
        unsigned int uFifoSize = GXGetFifoSize(&currFifoObj) - (unsigned int)g_aiProfileFifoBufs[iProfileType];
        uSize = uFifoSize + (unsigned int)pxWritePtr;
    }
    g_aiProfileFifoSizes[iProfileType] += uSize;
    AddDrawSyncCallback(0xFF7B + iProfileType);
}

// Draws the divisions, then each profile type's CPU, GPU and FIFO bars, with the rest of each total in green.
void Asura_Wii_Profiling::Render()
{
    if (!s_bRenderingEnabled)
        return;

    float fTotalCPU = Asura_Profiling_System::GetTotalDuration(g_aiProfileTimerHandles[0]);
    float fTotal;   // NOTE: declared and never used, as in the original

    int iDivisions = (int)(fTotalCPU / (1.0f / 60.0f)) + 1;
    static int ls_iLastDivisions = iDivisions;
    static int ls_iClampCount = 0;
    if (iDivisions < ls_iLastDivisions) {
        if (ls_iClampCount++ < 8) {
            iDivisions = ls_iLastDivisions;
        }
    } else {
        ls_iClampCount = 0;
    }
    iDivisions = iDivisions < 12 ? iDivisions : 12;
    ls_iLastDivisions = iDivisions;

    float fOneOverDivisions = 1.0f / (float)iDivisions;
    float fDivisionWidth = 544.0f * fOneOverDivisions;

    Asura_Render::CurrentStates.RequestTextureIndex(0, -1);
    Asura_Render::CurrentStates.RequestZBufferEnabled(false);
    Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);

    for (int i = 0; i < iDivisions; i++) {
        float fX = 48.0f + fDivisionWidth * (float)i;
        Asura_Render::Overlay.TextureIndex = -1;
        Asura_Render::Overlay.Colour = (i & 1) ? 0xFF333333 : 0xFF666666;
        Asura_Render::Overlay.SetRectXY(fX, 48.0f, fDivisionWidth, 30.0f);
        Asura_Render::Overlay.Render(true);
    }

    {
        float fRunningTotal = 0.0f;
        for (int i = 1; i < 64; i++) {
            if (IsValidTimerHandle(g_aiProfileTimerHandles[i])) {
                float fValue = fOneOverDivisions *
                               (60.0f * Asura_Profiling_System::GetTotalDuration(g_aiProfileTimerHandles[i]));
                float fX = 48.0f + 544.0f * fRunningTotal;
                Asura_Render::Overlay.Colour = g_auProfileColours[i];
                Asura_Render::Overlay.SetRectXY(fX, 50.0f, 544.0f * fValue, 4.0f);
                Asura_Render::Overlay.Render(true);
                fRunningTotal += fValue;
            }
        }
        float fValue = fOneOverDivisions * (60.0f * fTotalCPU);
        float fX = 48.0f + 544.0f * fRunningTotal;
        Asura_Render::Overlay.Colour = 0xFF80FF00;
        Asura_Render::Overlay.SetRectXY(fX, 50.0f, 544.0f * (fValue - fRunningTotal), 4.0f);
        Asura_Render::Overlay.Render(true);
    }

    {
        float fRunningTotal = 0.0f;
        for (int i = 1; i < 64; i++) {
            if (g_aiProfileTimerHandles[i] != -1) {
                float fValue = fOneOverDivisions *
                               (60.0f * ((float)g_aiProfileGPUDurations[i] / (float)OS_TIMER_CLOCK));
                float fX = 48.0f + 544.0f * fRunningTotal;
                Asura_Render::Overlay.Colour = g_auProfileColours[i];
                Asura_Render::Overlay.SetRectXY(fX, 60.0f, 544.0f * fValue, 4.0f);
                Asura_Render::Overlay.Render(true);
                fRunningTotal += fValue;
            }
        }
    }

    {
        float fRunningTotal = 0.0f;
        GXFifoObj currFifoObj;
        GXGetCPUFifo(&currFifoObj);
        float fInverseFifoSize = 1.0f / (float)GXGetFifoSize(&currFifoObj);
        for (int i = 1; i < 64; i++) {
            if (g_aiProfileFifoSizes[i] != 0) {
                float fValue = fInverseFifoSize * (float)g_aiProfileFifoSizes[i];
                float fX = 48.0f + 544.0f * fRunningTotal;
                Asura_Render::Overlay.Colour = g_auProfileColours[i];
                Asura_Render::Overlay.SetRectXY(fX, 72.0f, 544.0f * fValue, 4.0f);
                Asura_Render::Overlay.Render(true);
                fRunningTotal += fValue;
            }
        }
        float fValue = (float)g_aiProfileFifoSizes[0] * fInverseFifoSize;
        float fX = 48.0f + 544.0f * fRunningTotal;
        Asura_Render::Overlay.Colour = 0xFF80FF00;
        Asura_Render::Overlay.SetRectXY(fX, 72.0f, 544.0f * (fValue - fRunningTotal), 4.0f);
        Asura_Render::Overlay.Render(true);
    }
}

void Asura_Wii_Profiling::ClearValues()
{
    for (int i = 0; i < 64; i++) {
        if (IsValidTimerHandle(g_aiProfileTimerHandles[i])) {
            Asura_Profiling_System::ResetTimer(g_aiProfileTimerHandles[i]);
            g_aiProfileFifoSizes[i] = 0;
            g_aiProfileGPUDurations[i] = 0;
        }
    }
}
