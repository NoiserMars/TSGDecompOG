#ifndef RVL_VI_H
#define RVL_VI_H

// Revolution SDK VI: blanks the screen and waits for the retrace before leaving the game.
extern "C" {
void VISetBlack(int iBlack);
void VIFlush(void);
void VIWaitForRetrace(void);
}

// Video set-up: render mode, frame buffers, retrace callbacks, screen dimming.
struct _GXRenderModeObj;
extern "C" {
typedef void (*VIRetraceCallback)(unsigned long ulRetraceCount);
void VIInit(void);
void VIConfigure(const _GXRenderModeObj *pxRenderMode);
void VISetNextFrameBuffer(void *pvFrameBuffer);
void VISetTrapFilter(unsigned char ucFilter);
VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback pfnCallback);
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback pfnCallback);
unsigned long VIGetTvFormat(void);
unsigned long VIGetNextField(void);
unsigned long VIGetDTVStatus(void);
unsigned long VIGetDimmingCount(void);
int VIEnableDimming(int bEnable);
}
#define VIPadFrameBufferWidth(width) ((unsigned short)(((unsigned short)(width) + 15) & ~15))

#endif
