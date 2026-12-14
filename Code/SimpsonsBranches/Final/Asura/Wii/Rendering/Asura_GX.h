#ifndef ASURA_GX_H
#define ASURA_GX_H

#include "Asura_RenderStates.h"   // ASURA_ZBUFFERCMP_ID
#include "Asura_RGBA.h"

class Asura_TextureAnimationOutput;
class Asura_Bounding_Box;
class Asura_Vector_3;
struct _GXColor;
struct _GXRenderModeObj;

//-----------------------------------------------------------------------------
// Purpose: Wii rendering service, static class over GX.
//-----------------------------------------------------------------------------
// Start-up / shutdown, frame begin / end / copy / swap, projection and viewing area, z-buffer mode, TEV stage
// set-up, entity lights, the white texture and the render lock.
class Asura_GX {
public:
    // The jobs run when the GPU reaches a draw sync token.
    enum GPU_CALLBACK_TOKEN {
        GPU_CALLBACK_TOKEN_0,
        GPU_CALLBACK_TOKEN_1,
        GPU_CALLBACK_TOKEN_2,
        GPU_CALLBACK_TOKEN_3,
        GPU_CALLBACK_SMOOTHSKIN_RENDERBUFFER
    };
    static void AddDrawSyncCallback(GPU_CALLBACK_TOKEN eToken);
    // Video retrace callbacks. Before the retrace: show the next frame buffer. After: advance the frame count and the
    // GPU break point.
    static void RetraceCallback(unsigned long ulRetraceCount);
    static void RetraceCallback2(unsigned long ulRetraceCount);
    static unsigned int GetScreenWidth();
    static unsigned int GetScreenHeight();
    static _GXRenderModeObj *GetRenderModeObject() { return &s_xRenderModeObj; }
    // Adds the white texture, keeps its index in s_iWhiteTextureIndex and loads the textures.
    static void LoadWhiteTexture();
    static void InitialiseTevStages(unsigned int uMaterialFlags, unsigned int uPrevTevStages, unsigned int uPrevTexGens,
                                    const Asura_TextureAnimationOutput *pxTextureAnim);
    static bool IsAlphaTextureLoaded() { return s_cTexturesLoaded == 2; }
    static void Initialise();
    static void InitVertexFormats();
    static void FlushFrame();
    static void ClearZBuffer();
    static void SetViewingArea();
    static void Set3DProjection(bool bThreeD, bool bForce);
    static void Shutdown();
    static void BeginFrame();
    static void EndFrame();
    static void CopyBuffer();
    static bool ReadyToDraw();
    static void LockMutex();
    static void UnlockMutex();
    static void SetUpEntityLights(const Asura_Bounding_Box &xBB, Asura_Vector_3 *pxPosToLight, _GXColor *pxColour);
    static void SetZBufferMode(bool bEnabled, ASURA_ZBUFFERCMP_ID eMode, bool bWriteEnabled);
    // Blacks out the video and returns to the Wii menu.
    static void ReturnToMenu();
    // Restarts, returns to the menu or shuts down when the reset or power button has been pressed and no save is busy.
    static void CheckForRestart();
    static bool s_bFirstFrame;
    static bool s_bWireFrame;
    static bool s_bThreeD;
    static bool s_bResetHasBeenPressed;
    static bool s_bPowerHasBeenPressed;
    static bool s_bFatalError;
    static void *s_pvFrameBuffer[2];
    static void *s_pvDefaultFifo;
    static _GXRenderModeObj s_xRenderModeObj;
    static float s_xViewMatrix[3][4];
    static float s_xProjMatrix[4][4];
    static Asura_RGBA s_rgbaClearcol;
    static unsigned char s_cTexturesLoaded;
    static float s_fCurrentZOffset;
    static int s_iWhiteTextureIndex;
    // Called at the end of InitVertexFormats to add the project's vertex formats.
    static void (*s_pfnVertexFormatSetupCB)();
};

#endif
