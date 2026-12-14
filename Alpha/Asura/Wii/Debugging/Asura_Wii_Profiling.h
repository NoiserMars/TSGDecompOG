#ifndef ASURA_WII_PROFILING_H
#define ASURA_WII_PROFILING_H

//-----------------------------------------------------------------------------
// Purpose: Wii CPU / GPU / FIFO profile bars; up to 64 profile types, each timed and drawn as a bar.
//-----------------------------------------------------------------------------
class Asura_Wii_Profiling {
public:
    static void Initialise();
    static void Shutdown();
    static void RegisterLabel(int iProfileType, const char *szLabel);
    static void StartGPUProfile(int iProfileType);
    static void StopGPUProfile(int iProfileType);
    static void StartProfile(int iProfileType);
    static void StopProfile(int iProfileType);
    static void Render();
    static void ClearValues();

    static bool s_bRenderingEnabled;   // whether Render draws
};

// SDK and engine calls made by the profiling; the GX FIFO object is opaque here.
typedef struct GXFifoObj {
    unsigned char pad[128];
} GXFifoObj;
extern "C" {
void GXGetCPUFifo(GXFifoObj *fifo);
void GXGetFifoPtrs(GXFifoObj *fifo, void **readPtr, void **writePtr);
void *GXGetFifoBase(GXFifoObj *fifo);
unsigned long GXGetFifoSize(GXFifoObj *fifo);
unsigned long OSGetTick();
}
void AddDrawSyncCallback(unsigned long uToken);

#endif
