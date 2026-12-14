// Wii Bink player. Movies open in the background: a request copies the movie's disc file into a queue of eight open
// tasks; the open thread opens each with Bink (waiting out disc errors) and hands the handle back under the task's
// mutex. Update picks the handle up, plays / loops / finishes the movie, keeps its volume in step with its sound group.
// PlayFMV: full-screen movie in its own loop, decoded frames drawn with GX and resized when the picture doesn't fill
// the screen.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Bink.h"
#include "RAD_Bink.h"
#include "RVL_OS.h"
#include "RVL_DVD.h"
#include "RVL_AX.h"
#include "RVL_GX.h"
#include "RVL_SC.h"
#include "Asura_Sound_System.h"
#include "Asura_Thread_System.h"
#include "Asura_WiiThreadTypes.h"
#include "Asura_Wii_MEM2.h"
#include "Asura_GX.h"
#include "Asura_Render.h"
#include "Asura_RenderStates.h"
#include "Asura_Input.h"
#include "Asura_FileAccess.h"
#include "Asura_PlatformFileAccessUtils.h"
#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_RoundToInt.h"
#include "MSL_string.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Wii_Bink::s_bInitialised;

// Background opens: ring of eight tasks, the open thread, and the mutex guarding the ring.
Asura_Wii_Bink_Open_Task Asura_Wii_Bink::s_axOpenQueue[8];
unsigned int Asura_Wii_Bink::s_uQueueHead;
unsigned int Asura_Wii_Bink::s_uQueueTail;
OSThread Asura_Wii_Bink::s_xOpenThread;
char Asura_Wii_Bink::s_acOpenThreadStack[8192] __attribute__((aligned(32)));
Asura_Mutex Asura_Wii_Bink::s_xQueueMutex;

// Frame copy for resizing a movie that doesn't fill the screen.
static GXTexObj s_texRGBResizeBuffer;
static void *s_puRGBResizeBuffer;

// The sound output's ARAM allocations come from MEM2.
static void *aram_malloc(unsigned int num_bytes)
{
    return Asura_Wii_MEM2::Allocate(num_bytes, false);
}

static void aram_free(void *ptr)
{
    Asura_Wii_MEM2::Free(ptr);
}

// Bink's own allocations, rounded up to 32 bytes.
static void *alloc32align(unsigned int num_bytes)
{
    return Asura_Wii_MEM2::Allocate((num_bytes + 31) & ~31, false);
}

static void free32align(void *ptr)
{
    Asura_Wii_MEM2::Free(ptr);
}

// True if the drive reports an error the open must wait out (fatal error, no disc, wrong disc, or retry).
static inline bool IsDiscError()
{
    switch (DVDGetDriveStatus())
    {
    case -1:
    case 4:
    case 6:
    case 11:
        return true;
    case 0:
    case 1:
    case 2:
    case 3:
    case 5:
    case 7:
    case 8:
    case 9:
    case 10:
    default:
        return false;
    }
}

// One-time Bink setup: AX sound output (MEM2 for its ARAM), memory hooks, open thread.
void Asura_Wii_Bink::Initialise()
{
    if (!s_bInitialised)
    {
        RADARAMCALLBACKS aram_callbacks = { aram_malloc, aram_free };

        AXSetCompressor(0);
        BinkSetSoundSystem(BinkOpenAX, (unsigned int)&aram_callbacks);
        BinkGetError();
        BinkSetMemory(alloc32align, free32align);

        void *pvStackTop = s_acOpenThreadStack + sizeof(s_acOpenThreadStack);
        bool bCreated = OSCreateThread(&s_xOpenThread, OpenThreadFunc, 0, pvStackTop, sizeof(s_acOpenThreadStack), 16, 1);
        if (bCreated)
        {
            OSResumeThread(&s_xOpenThread);
        }

        s_bInitialised = true;
    }
}

// Once the background open finishes, takes the handle (plus length and volume; starts it if Play was called in the
// meantime). Then decodes the next frame. A non-looping movie stops on its last frame.
void Asura_Wii_Bink::Update()
{
    if (m_pxOpenTask)
    {
        m_pxOpenTask->m_xMutex.Lock();
        if (m_pxOpenTask->m_bOpened)
        {
            m_pxBinkHandle = m_pxOpenTask->m_pxBinkHandle;
            if (m_pxBinkHandle && m_pxBinkHandle->FrameRate)
            {
                m_fLength = (float)(m_pxBinkHandle->Frames * m_pxBinkHandle->FrameRateDiv) /
                            (float)m_pxBinkHandle->FrameRate;
            }

            UpdateVolume();

            if (m_bPlayWhenOpened)
            {
                BinkPause(m_pxBinkHandle, 0);
                m_bFinished = false;
            }

            m_pxOpenTask->m_xMutex.Unlock();
            m_pxOpenTask = 0;
        }
        else
        {
            m_pxOpenTask->m_xMutex.Unlock();
            return;
        }
    }

    if (m_pxBinkHandle && !BinkWait(m_pxBinkHandle))
    {
        BinkDoFrame(m_pxBinkHandle);

        if (!m_bLooping && m_pxBinkHandle->Frames == m_pxBinkHandle->FrameNum)
        {
            m_bFinished = true;
            Stop();
        }
        else
        {
            BinkNextFrame(m_pxBinkHandle);
        }
    }
}

// Opens a movie by its disc path.
bool Asura_Wii_Bink::Create(const char *pcFilename)
{
    int iEntryNum = DVDConvertPathToEntrynum(pcFilename);
    if (iEntryNum >= 0)
        return CreateFromResource(iEntryNum, 0);

    return false;
}

// Opens the disc file (Bink reads the movie from the offset kept in its user data) and queues it for the open
// thread. Queue full -> file closed again.
bool Asura_Wii_Bink::CreateFromResource(int iEntryNum, int iOffset)
{
    if (DVDFastOpen(iEntryNum, &m_xFileInfo))
    {
        m_xFileInfo.cb.userData = (void *)iOffset;
        m_fLength = -1.0f;

        s_xQueueMutex.Lock();
        if (s_uQueueHead == ((s_uQueueTail + 1) & 7))
        {
            DVDClose(&m_xFileInfo);
            s_xQueueMutex.Unlock();
            return false;
        }

        m_pxOpenTask = &s_axOpenQueue[s_uQueueTail];
        m_pxOpenTask->m_xMutex.Lock();
        m_pxOpenTask->m_pxBinkHandle = 0;
        m_pxOpenTask->m_xFileInfo = m_xFileInfo;
        m_pxOpenTask->m_bCancelled = false;
        m_pxOpenTask->m_bOpened = false;
        m_pxOpenTask->m_xMutex.Unlock();

        s_uQueueTail = (s_uQueueTail + 1) & 7;
        s_xQueueMutex.Unlock();

        return true;
    }

    return false;
}

// Open thread. Takes the task at the head of the queue and opens it with Bink; a failed open reads the disc to find
// out why and waits while the drive reports an error. The paused movie is handed over, or closed again if it was
// released in the meantime.
void *Asura_Wii_Bink::OpenThreadFunc(void *)
{
    while (true)
    {
        Asura_Wii_Bink_Open_Task *pxTask = 0;

        s_xQueueMutex.Lock();
        if (s_uQueueHead != s_uQueueTail)
            pxTask = &s_axOpenQueue[s_uQueueHead];
        s_xQueueMutex.Unlock();

        if (pxTask)
        {
            BINK *pxBink = 0;
            while (!pxBink)
            {
                pxBink = BinkOpen((const char *)&pxTask->m_xFileInfo, 0xa00000);
                if (!pxBink)
                {
                    unsigned int auBuffer[8] __attribute__((aligned(32))) = { 0, 0, 0, 0, 0, 0, 0, 0 };
                    DVDReadAsyncPrio(&pxTask->m_xFileInfo, auBuffer, sizeof(auBuffer), 0, 0, 2);
                    if (IsDiscError())
                    {
                        while (IsDiscError())
                        {
                        }
                    }
                    else
                    {
                        BinkGetError();
                        break;
                    }
                }
            }

            pxTask->m_xMutex.Lock();
            if (pxBink)
            {
                if (pxTask->m_bCancelled)
                {
                    BinkClose(pxBink);
                    DVDClose(&pxTask->m_xFileInfo);
                }
                else
                {
                    BinkPause(pxBink, 1);
                }

                pxTask->m_pxBinkHandle = pxBink;
            }
            pxTask->m_bOpened = true;
            pxTask->m_xMutex.Unlock();

            s_uQueueHead = (s_uQueueHead + 1) & 7;
        }

        OSYieldThread();
    }
}

// Plays the movie (once it is open), looping if asked.
void Asura_Wii_Bink::Play(bool bLooping)
{
    if (m_pxOpenTask)
    {
        m_bPlayWhenOpened = true;
        m_bLooping = bLooping;
        m_bFinished = false;
    }
    else if (m_pxBinkHandle)
    {
        BinkPause(m_pxBinkHandle, 0);
        m_bLooping = bLooping;
        m_bFinished = false;
    }
}

// Stops the movie and rewinds it to the first frame.
void Asura_Wii_Bink::Stop()
{
    if (m_pxOpenTask)
    {
        m_bPlayWhenOpened = false;
    }
    else if (m_pxBinkHandle)
    {
        BinkPause(m_pxBinkHandle, 1);
        BinkGoto(m_pxBinkHandle, 0, 0);
    }
}

// Closes the movie. If it's still being opened, the open thread closes it once it is.
void Asura_Wii_Bink::Release()
{
    if (m_pxOpenTask)
    {
        m_pxOpenTask->m_xMutex.Lock();
        if (m_pxOpenTask->m_bOpened)
        {
            BinkClose(m_pxOpenTask->m_pxBinkHandle);
            DVDClose(&m_xFileInfo);
        }
        else
        {
            m_pxOpenTask->m_bCancelled = true;
        }
        m_pxOpenTask->m_xMutex.Unlock();
        m_pxOpenTask = 0;
    }
    else if (m_pxBinkHandle)
    {
        BinkClose(m_pxBinkHandle);
        m_pxBinkHandle = 0;
        DVDClose(&m_xFileInfo);
    }
}

void Asura_Wii_Bink::Pause()
{
    if (m_pxOpenTask)
    {
        m_bPlayWhenOpened = false;
    }
    else if (m_pxBinkHandle)
    {
        BinkPause(m_pxBinkHandle, 1);
    }
}

void Asura_Wii_Bink::Resume()
{
    if (m_pxOpenTask)
    {
        m_bPlayWhenOpened = true;
    }
    else if (m_pxBinkHandle)
    {
        BinkPause(m_pxBinkHandle, 0);
    }
}

void Asura_Wii_Bink::SetVolume(float fVolume)
{
    m_fVolume = fVolume;
    UpdateVolume();
}

// Draws the decoded frame at the movie's offset and scale. If the picture doesn't fill the screen, the screen is
// copied to the resize texture and drawn back into the movie's rectangle.
static void Show_frame(BINK *pxBink, BINKTEXTURESET *pxTextureSet, Asura_Wii_Bink::Movie_Render_Params xParams)
{
    float fScreenWidth = (float)Asura_GX::GetScreenWidth();
    float fScreenHeight = (float)Asura_GX::GetScreenHeight();

    Draw_Bink_textures(pxTextureSet, pxBink->Width, pxBink->Height, xParams.m_fMovieX,
                       xParams.m_fMovieY, xParams.m_fFrameWidth / fScreenWidth,
                       xParams.m_fFrameHeight / fScreenHeight, 1.0f, 1);

    if (xParams.m_fDisplayWidth != xParams.m_fFrameWidth ||
        xParams.m_fDisplayHeight != xParams.m_fFrameHeight)
    {
        Asura_GX::Set3DProjection(false, false);
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
        GXSetZCompLoc(GX_TRUE);
        GXSetCullMode(GX_CULL_NONE);
        Asura_GX::SetZBufferMode(false, ASURA_ZBUFFERCMP_ALWAYS, false);
        GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP);
        GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT1, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);

        GXSetTexCopySrc(0, 0, (unsigned short)fScreenWidth, (unsigned short)fScreenHeight);
        GXSetTexCopyDst((unsigned short)fScreenWidth, (unsigned short)fScreenHeight, GX_TF_RGBA8, GX_FALSE);
        GXCopyTex(s_puRGBResizeBuffer, GX_TRUE);

        GXSetNumChans(0);
        GXSetNumTexGens(1);
        GXSetNumTevStages(1);
        GXSetNumIndStages(0);
        GXSetTevDirect(GX_TEVSTAGE0);
        GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, 60, GX_FALSE, 125);
        GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ADDHALF, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXPixModeSync();
        GXInvalidateTexAll();
        GXLoadTexObj(&s_texRGBResizeBuffer, GX_TEXMAP0);

        GXBegin(GX_QUADS, GX_VTXFMT1, 4);
        float fLeft = xParams.m_fDisplayLeft;
        float fTop = xParams.m_fDisplayTop;
        GXPosition2f32(fLeft, fTop);
        GXTexCoord2f32(0.0f, 0.0f);
        float fRight = xParams.m_fDisplayLeft + xParams.m_fDisplayWidth;
        GXPosition2f32(fRight, fTop);
        GXTexCoord2f32(1.0f, 0.0f);
        float fBottom = xParams.m_fDisplayTop + xParams.m_fDisplayHeight;
        GXPosition2f32(fRight, fBottom);
        GXTexCoord2f32(1.0f, 1.0f);
        GXPosition2f32(fLeft, fBottom);
        GXTexCoord2f32(0.0f, 1.0f);
        GXEnd();
    }
}

// Plays a full-screen movie from FMV/ to the end, or until skipped if skippable. Every other sound and the HOME button
// menu are paused. Size callback can change the picture rect; subtitle callback draws over each frame.
// A disc error reopens the movie.
int Asura_Wii_Bink::PlayFMV(const char *pcFileName, unsigned int uTrackNo, bool bSkippable,
                             void (*pfnVideoSizeCallback)(Movie_Render_Params &), void (*pfnSubtitleCallback)(float))
{
    Asura_GX::ReadyToDraw();
    while (!Asura_GX::ReadyToDraw())
    {
        Asura_Input::Update();
        Asura_Render::BeginFrame();
        Asura_Render::EndFrame();
    }

    const GXColor xClearColour = { 0x11, 0x10, 0x10, 0x00 };
    GXSetCopyClear(xClearColour, 0xffffff);

    if (!s_bInitialised)
        Initialise();

    char szFilename[128];
    strcpy(szFilename, "FMV/");
    strcat(szFilename, pcFileName);
    strcat(szFilename, ".bik");

    Asura_Sound_System::PauseAllSystems(false);
    Asura_Wii_HomeButtonMenu::Allow(false);

    bool bEnableScreenClear = Asura_Render::s_bEnableScreenClear;
    Asura_Render::s_bEnableScreenClear = true;

    Asura_Render::Overlay.Colour = 0;
    Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_OFF;
    Asura_Render::Overlay.TextureIndex = -1;
    Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, 640.0f, 528.0f);
    Asura_Render::BeginFrame();
    Asura_Render::Overlay.Render(true);
    Asura_Render::EndFrame();
    Asura_Render::BeginFrame();
    Asura_Render::Overlay.Render(true);
    Asura_Render::EndFrame();

    s_puRGBResizeBuffer = Asura_Wii_MEM2::Allocate(GXGetTexBufferSize(640, (Asura_GX::GetScreenHeight() + 31) & 0xffe0, 6,
                                                                      GX_FALSE, 0), true);
    GXInitTexObj(&s_texRGBResizeBuffer, s_puRGBResizeBuffer, 640, Asura_GX::GetScreenHeight(), GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&s_texRGBResizeBuffer, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    BinkSetSoundTrack(1, &uTrackNo);

    int iFileTest = Asura_FileAccess::Open(szFilename, false);
    Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
    Asura_FileAccess::Close(iFileTest, 0);

    BINK *pxBinkHandle = BinkOpen(szFilename, 0x4400);
    if (pxBinkHandle)
    {
        int iVol = RoundToInt(32768.0f * Asura_Sound_System::GetSoundGroupVolume(Asura_Sound_System::SoundGroup_SoundFX));
        if (iVol < 100)
            iVol = 100;
        BinkSetVolume(pxBinkHandle, 0, iVol);

        BINKTEXTURESET texture_set;
        BinkGetFrameBuffersInfo(pxBinkHandle, &texture_set.bink_buffers);

        Movie_Render_Params xParams;
        xParams.m_bWideScreen = SCGetAspectRatio() == 1;
        xParams.m_fMovieWidth = (float)pxBinkHandle->Width;
        xParams.m_fMovieHeight = (float)pxBinkHandle->Height;
        xParams.m_fFrameWidth = (float)Asura_GX::GetScreenWidth();
        xParams.m_fFrameHeight = (float)Asura_GX::GetScreenHeight();
        xParams.m_fMovieX = 0.5f * (xParams.m_fFrameWidth - xParams.m_fMovieWidth);
        xParams.m_fMovieY = 0.5f * (xParams.m_fFrameHeight - xParams.m_fMovieHeight);
        xParams.m_fDisplayLeft = 0.0f;
        xParams.m_fDisplayTop = 0.0f;
        xParams.m_fDisplayWidth = (float)Asura_GX::GetScreenWidth();
        xParams.m_fDisplayHeight = (float)Asura_GX::GetScreenHeight();

        if (pfnVideoSizeCallback)
            pfnVideoSizeCallback(xParams);

        if (Create_Bink_textures(&texture_set))
        {
            BinkRegisterFrameBuffers(pxBinkHandle, &texture_set.bink_buffers);

            while (true)
            {
                if (!BinkWait(pxBinkHandle))
                {
                    Wait_for_Bink_textures(&texture_set);
                    BinkDoFrame(pxBinkHandle);
                    while (BinkShouldSkip(pxBinkHandle))
                    {
                        BinkNextFrame(pxBinkHandle);
                        BinkDoFrame(pxBinkHandle);
                    }
                    Sync_Bink_textures(&texture_set);

                    Asura_Input::Update();
                    Asura_GX::BeginFrame();
                    Show_frame(pxBinkHandle, &texture_set, xParams);

                    if (pfnSubtitleCallback)
                    {
                        Asura_Render::CurrentStates.RequestTextureIndex(0, -1);
                        Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_NORMAL);
                        Asura_Render::CurrentStates.RequestTranslucencyMode(ASURA_TRANSLUCENCY_OFF);
                        Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_CW);
                        Asura_Render::CurrentStates.RequestCullMode(ASURA_CULLMODE_NONE);
                        Asura_Render::CurrentStates.RequestAlphaTest(true, 10);
                        Asura_Render::CurrentStates.RequestAlphaTest(false, 10);
                        GXSetTevDirect(GX_TEVSTAGE0);
                        GXSetTevDirect(GX_TEVSTAGE1);
                        GXSetTevDirect(GX_TEVSTAGE2);
                        GXSetTevDirect(GX_TEVSTAGE3);
                        Asura_GX::InitVertexFormats();

                        pfnSubtitleCallback((float)(pxBinkHandle->FrameNum * pxBinkHandle->FrameRateDiv) /
                                            (float)pxBinkHandle->FrameRate);
                    }

                    Asura_Wii_HomeButtonMenu::Render();
                    Asura_GX::EndFrame();

                    if (pxBinkHandle->FrameNum == pxBinkHandle->Frames)
                        break;

                    BinkNextFrame(pxBinkHandle);
                }

                if (bSkippable && Asura_Input::IsDebouncedKeyPressed(0, 0))
                    break;

                if (Asura_PlatformFileAccessUtils::CheckDiscStatus(pxBinkHandle))
                {
                    BinkClose(pxBinkHandle);
                    BinkSetSoundTrack(1, &uTrackNo);
                    pxBinkHandle = BinkOpen(szFilename, 0x4000);

                    int iVol = RoundToInt(32768.0f *
                                          Asura_Sound_System::GetSoundGroupVolume(Asura_Sound_System::SoundGroup_SoundFX));
                    if (iVol < 100)
                        iVol = 100;
                    BinkSetVolume(pxBinkHandle, 0, iVol);
                    BinkRegisterFrameBuffers(pxBinkHandle, &texture_set.bink_buffers);
                }
            }

            Free_Bink_textures(&texture_set);
        }

        BinkClose(pxBinkHandle);
    }
    else
    {
        BinkGetError();
    }

    Asura_Wii_MEM2::Free(s_puRGBResizeBuffer);
    s_puRGBResizeBuffer = 0;

    Asura_Render::s_bEnableScreenClear = bEnableScreenClear;
    Asura_Sound_System::UnpauseAllSystems();
    Asura_Wii_HomeButtonMenu::Allow(true);

    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevDirect(GX_TEVSTAGE3);
    Asura_GX::InitVertexFormats();

    const GXColor xBlack = { 0, 0, 0, 0 };
    GXSetCopyClear(xBlack, 0xffffff);

    return 0;
}

// Sets the movie's volume from its own volume and its sound group's (never below 100).
void Asura_Wii_Bink::UpdateVolume()
{
    if (m_pxBinkHandle)
    {
        float fTotalVolume = m_fVolume * Asura_Sound_System::GetSoundGroupVolume(m_eSoundGroup);
        int iVol = RoundToInt(32768.0f * fTotalVolume);
        if (iVol < 100)
            iVol = 100;
        BinkSetVolume(m_pxBinkHandle, 0, iVol);
    }
}

float Asura_Wii_Bink::GetLength()
{
    return m_fLength;
}

// The play position in seconds.
float Asura_Wii_Bink::GetPosition()
{
    if (m_pxBinkHandle && m_pxBinkHandle->Frames)
        return m_fLength * (float)m_pxBinkHandle->FrameNum / (float)m_pxBinkHandle->Frames;

    return 0.0f;
}

bool Asura_Wii_Bink::IsFinished()
{
    return m_bFinished;
}
