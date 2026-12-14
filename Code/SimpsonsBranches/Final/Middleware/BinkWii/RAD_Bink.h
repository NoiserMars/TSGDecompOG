#ifndef RAD_BINK_H
#define RAD_BINK_H

// Parts of the RAD Bink SDK (Wii) the game calls. Movie handle's leading fields, frame buffers, sound and memory
// hooks, playback, and the sample texture code that draws the decoded planes with GX.
#include "RVL_GX.h"

extern "C" {
struct BINKFRAMEBUFFERS;

// Bink movie. Only the leading fields the game reads are declared; the handle is only used through pointers.
struct BINK {
    unsigned int Width;                     // 0x00
    unsigned int Height;                    // 0x04
    unsigned int Frames;                    // 0x08
    unsigned int FrameNum;                  // 0x0C
    unsigned int LastFrameNum;              // 0x10
    unsigned int FrameRate;                 // 0x14
    unsigned int FrameRateDiv;              // 0x18
};

struct BINKPLANE {
    int Allocate;
    void *Buffer;
    unsigned int BufferPitch;
};

struct BINKFRAMEPLANESET {
    BINKPLANE YPlane;
    BINKPLANE cRPlane;
    BINKPLANE cBPlane;
    BINKPLANE APlane;
};

struct BINKFRAMEBUFFERS {
    int TotalFrames;
    unsigned int YABufferWidth;
    unsigned int YABufferHeight;
    unsigned int cRcBBufferWidth;
    unsigned int cRcBBufferHeight;
    unsigned int FrameNum;
    BINKFRAMEPLANESET Frames[2];
};

// ARAM allocation hooks for the AX sound output.
struct RADARAMCALLBACKS {
    void *(*aram_malloc)(unsigned int num_bytes);
    void (*aram_free)(void *ptr);
};

typedef void *(*BINKSNDOPEN)(unsigned int uParam);

void *BinkOpenAX(unsigned int uParam);
int BinkSetSoundSystem(BINKSNDOPEN pfnOpen, unsigned int uParam);
const char *BinkGetError(void);
void BinkSetMemory(void *(*pfnAlloc)(unsigned int), void (*pfnFree)(void *));
void BinkSetSoundTrack(unsigned int uTotalTracks, unsigned int *puTrackIDs);
BINK *BinkOpen(const char *pcName, unsigned int uFlags);
void BinkClose(BINK *pxBink);
int BinkWait(BINK *pxBink);
int BinkDoFrame(BINK *pxBink);
void BinkNextFrame(BINK *pxBink);
int BinkShouldSkip(BINK *pxBink);
int BinkPause(BINK *pxBink, int iPause);
void BinkGoto(BINK *pxBink, unsigned int uFrame, int iFlags);
void BinkSetVolume(BINK *pxBink, unsigned int uTrackID, int iVolume);
void BinkGetFrameBuffersInfo(BINK *pxBink, BINKFRAMEBUFFERS *pxBuffers);
void BinkRegisterFrameBuffers(BINK *pxBink, BINKFRAMEBUFFERS *pxBuffers);

// Sample code's GX textures for the decoded frames.
struct BINKFRAMETEXTURES {
    GXTexObj Ytexture;
    GXTexObj cRtexture;
    GXTexObj cBtexture;
    GXTexObj Atexture;
};

struct BINKTEXTURESET {
    BINKFRAMETEXTURES textures[2];
    BINKFRAMEBUFFERS bink_buffers;
    void *base_ptr;
    unsigned int framesize;
    unsigned int YAdeswizzle_width;
    unsigned int YAdeswizzle_height;
    unsigned int cRcBdeswizzle_width;
    unsigned int cRcBdeswizzle_height;
    GXTexObj YAdeswizzle;
    GXTexObj cRcBdeswizzle;
    int drawing[2];
};

int Create_Bink_textures(BINKTEXTURESET *pxSet);
void Free_Bink_textures(BINKTEXTURESET *pxSet);
void Wait_for_Bink_textures(BINKTEXTURESET *pxSet);
void Sync_Bink_textures(BINKTEXTURESET *pxSet);
void Draw_Bink_textures(BINKTEXTURESET *pxSet, unsigned int uWidth, unsigned int uHeight, float fX, float fY,
                        float fXScale, float fYScale, float fAlpha, int iIsPremultipliedAlpha);
}

#endif
