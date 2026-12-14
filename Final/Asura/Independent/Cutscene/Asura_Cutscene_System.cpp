// Cutscene system. One handler keeps every loaded cutscene and the playing / starting / finishing ones in hash trees;
// the static system forwards to it and draws the widescreen bars, subtitles and skip requests.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Cutscene.h"
#include "Asura_Hash.h"
#include "Asura_Timers.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Viewport.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Entity_Player.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Cutscene_Handler Asura_Cutscene_System::s_xHandler;
unsigned int Asura_Cutscene_System::s_uWidescreenBarColour = 0xff000000;
float Asura_Cutscene_System::s_fWidescreenRatio = 2.35f;
unsigned int Asura_Cutscene_System::s_uSubtitleFontIndex;
void (*Asura_Cutscene_System::s_pfnRenderWidescreenBars)();
bool Asura_Cutscene_System::s_bPlayingSoundTrack;
float Asura_Cutscene_System::s_fCutsceneSkipTime = -1.0f;

void Asura_Cutscene_System::Initialise()
{
}

void Asura_Cutscene_System::Shutdown()
{
    s_xHandler.Shutdown();
}

void Asura_Cutscene_System::Reset()
{
    s_xHandler.Reset();
}

void Asura_Cutscene_System::Update()
{
    s_xHandler.Update();
}

// Height of each bar as a fraction of the screen, for the widescreen ratio on this screen's aspect.
float Asura_Cutscene_System::GetWidescreenBarHeight()
{
    float fX = s_fWidescreenRatio;
    float fY = 1.0f;
    float fYOverXScreenAspect = 1.0f / Asura_Camera::GetPhysicalScreenAspectRatio();
    float fUnnormalisedHeight = (fX * fYOverXScreenAspect - fY) / 2.0f;
    float fWidescreenBarHeight = fUnnormalisedHeight / (2.0f * fUnnormalisedHeight + fY);
    return fWidescreenBarHeight;
}

// Bars are drawn while a cutscene has the camera and one of the playing cutscenes wants them.
bool Asura_Cutscene_System::ShouldRenderWidescreenBars()
{
    bool bWidescreen = false;
    if (Asura_Render::s_bCutsceneHasCameraControl) {
        bWidescreen = s_xHandler.ShouldRenderWidescreenBars();
    }
    return bWidescreen;
}

// Draws a bar across the top and bottom of the screen, unless the project draws its own.
void Asura_Cutscene_System::RenderWidescreenBars()
{
    if (s_pfnRenderWidescreenBars) {
        s_pfnRenderWidescreenBars();
    } else {
        Asura_Render::Platform_AllowFullScreenRendering();
        float fBarHeight = GetWidescreenBarHeight();
        float fScreenWidth = (float)Asura_Viewport::Width;
        float fScreenHeight = (float)Asura_Viewport::Height;
        Asura_Render::Overlay.Colour = s_uWidescreenBarColour;
        Asura_Render::Overlay.TextureIndex = -1;
        Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_NORMAL;
        Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, fScreenWidth, fBarHeight * fScreenHeight);
        Asura_Render::Overlay.Render(true);
        Asura_Render::Overlay.SetRectXY(0.0f, (1.0f - fBarHeight) * fScreenHeight, fScreenWidth,
                                        fBarHeight * fScreenHeight);
        Asura_Render::Overlay.Render(true);
        Asura_Render::Platform_FlushDisplay();
    }
}

void Asura_Cutscene_System::RenderSubtitles_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    if (ppxCutscene && *ppxCutscene) {
        (*ppxCutscene)->RenderSubtitles();
    }
}

inline bool Asura_Network::IsExternalNetworkActive()
{
    return s_bExternalNetworkActive;
}

#pragma dont_inline on
// From the first local player: skips the playing cutscenes if they can be skipped and, in a network game, tells the
// server.
bool Asura_Cutscene_System::CheckAndRequestSkipCutscenes(float fMinPlayingTime)
{
    if (GetCanSkipCutscenes(fMinPlayingTime)) {
        RequestSkipCutscenes();

        if (Asura_Network::IsExternalNetworkActive()) {
            unsigned int uFirstLocalPlayerGuid = ASURA_GUID_UNREGISTERED;
            Asura_Hashed_List_ConstIt<Asura_Entity_Player> xPlayerIt(Asura_Entity_Player::GetList());
            if (!xPlayerIt.Done()) {
                const Asura_Entity_Player *pxFirstLocalPlayer = xPlayerIt.GetCurrent();
                if (pxFirstLocalPlayer) {
                    uFirstLocalPlayerGuid = pxFirstLocalPlayer->GetGuid();
                }
            }

            Asura_Message *pxMessage = Asura_Network::CreateMessage(0x80, 0, 0, 0);
            pxMessage->From = uFirstLocalPlayerGuid;
            pxMessage->To = ASURA_GUID_SERVER;
            Asura_Network::Send(pxMessage, true, true);
        }

        return true;
    }
    return false;
}
#pragma dont_inline reset

// True if every playing cutscene that controls the camera has played for longer than fTime.
bool Asura_Cutscene_System::GetCanSkipCutscenes(float fTime)
{
    s_fCutsceneSkipTime = fTime;
    bool bCanSkip = s_xHandler.GetCanSkipCutscenes();
    s_fCutsceneSkipTime = -1.0f;
    return bCanSkip;
}

void Asura_Cutscene_System::RequestSkipCutscenes()
{
    s_xHandler.SkipCutscenes();
}

// Calls the callback for every playing cutscene.
void Asura_Cutscene_System::TraverseCurrentCutscenes(void (*pfnCallback)(unsigned int, Asura_Cutscene **), bool bFlag)
{
    Asura_Cutscene_Handler::s_pfnGenericCutsceneCallbackWithoutData = pfnCallback;
    s_xHandler.TraverseCurrentCutscenes();
    Asura_Cutscene_Handler::s_pfnGenericCutsceneCallbackWithoutData = 0;
}

void (*Asura_Cutscene_Handler::s_pfnGenericCutsceneCallbackWithoutData)(unsigned int, Asura_Cutscene **);
bool (*Asura_Cutscene_Handler::s_pfnGenericCutsceneCallbackWithData)(unsigned int, Asura_Cutscene **, void *);
void *Asura_Cutscene_Handler::s_pGenericCutsceneCallbackUserData;
unsigned int Asura_Cutscene_Handler::s_uFindCutsceneActorGuid = 999;

Asura_Cutscene_Handler::Asura_Cutscene_Handler()
{
}

Asura_Cutscene_Handler::~Asura_Cutscene_Handler()
{
}

// Stops every cutscene, destroys them all, empties the storage.
inline void Asura_Cutscene_Handler::Reset()
{
    StopAllCutscenes();
    m_xCutsceneStorage.Traverse(DestroyCutscene_Callback);
    m_xCutsceneStorage.Reset();
}

inline void Asura_Cutscene_Handler::Shutdown()
{
    Reset();
}

void Asura_Cutscene_Handler::DestroyCutscene_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    if (ppxCutscene && *ppxCutscene) {
        delete *ppxCutscene;
    }
}

// Moves started cutscenes into the current ones, removes finished ones, then updates the current ones.
inline void Asura_Cutscene_Handler::Update()
{
    if (m_xInitialisingCutscenes.m_iNumberOfNodes > 0) {
        m_xInitialisingCutscenes.Traverse(AddToCurrentCutscenes_Callback);
        m_xInitialisingCutscenes.Reset();
    }
    if (m_xFinishingCutscenes.m_iNumberOfNodes > 0) {
        m_xFinishingCutscenes.Traverse(RemoveFromCurrentCutscenes_Callback);
        m_xFinishingCutscenes.Reset();
    }
    m_xCurrentCutscenes.Traverse(Update_Callback);
}

void Asura_Cutscene_Handler::Update_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    if (ppxCutscene) {
        Asura_Cutscene *pxCutscene = *ppxCutscene;
        if (pxCutscene && pxCutscene->PlaysOnServer && pxCutscene->Playing) {
            pxCutscene->Update(Asura_Timers::s_fGameTime);
        }
    }
}

Asura_Cutscene *Asura_Cutscene_Handler::GetCutsceneByHash(const unsigned int uHash)
{
    Asura_Cutscene **ppxCutscene = m_xCutsceneStorage.GetDataByHash(uHash, true);
    if (ppxCutscene) {
        return *ppxCutscene;
    }
    return 0;
}

bool Asura_Cutscene_Handler::AddCutscene(Asura_Cutscene *pxCutscene)
{
    unsigned int uHash = Asura_GetHashID(pxCutscene->CutsceneName.Buffer);
    return m_xCutsceneStorage.AddNode(uHash, pxCutscene) != 0;
}

// A starting cutscene joins the current ones next update, unless it was finishing.
void Asura_Cutscene_Handler::CutsceneStarted(Asura_Cutscene *pxCutscene)
{
    unsigned int uHash = Asura_GetHashID(pxCutscene->CutsceneName.Buffer);
    if (!m_xFinishingCutscenes.DeleteNodeByHash(uHash)) {
        m_xInitialisingCutscenes.AddNode(uHash, pxCutscene);
    }
}

// A finishing cutscene leaves the current ones next update, unless it was still starting.
void Asura_Cutscene_Handler::CutsceneFinished(Asura_Cutscene *pxCutscene)
{
    unsigned int uHash = Asura_GetHashID(pxCutscene->CutsceneName.Buffer);
    if (!m_xInitialisingCutscenes.DeleteNodeByHash(uHash)) {
        m_xFinishingCutscenes.AddNode(uHash, pxCutscene);
    }
}

inline void Asura_Cutscene_Handler::AddToCurrentCutscenes(unsigned int uHash, Asura_Cutscene *pxCutscene)
{
    m_xCurrentCutscenes.AddNode(uHash, pxCutscene);
}

void Asura_Cutscene_Handler::AddToCurrentCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    if (ppxCutscene && *ppxCutscene) {
        Asura_Cutscene_System::s_xHandler.AddToCurrentCutscenes(uHash, *ppxCutscene);
    }
}

inline void Asura_Cutscene_Handler::RemoveFromCurrentCutscenes(unsigned int uHash)
{
    m_xCurrentCutscenes.DeleteNodeByHash(uHash);
}

void Asura_Cutscene_Handler::RemoveFromCurrentCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    Asura_Cutscene_System::s_xHandler.RemoveFromCurrentCutscenes(uHash);
}

// Finishes every cutscene: pending starts and finishes applied first, then each current one finished.
inline void Asura_Cutscene_Handler::StopAllCutscenes()
{
    m_xInitialisingCutscenes.Traverse(AddToCurrentCutscenes_Callback);
    m_xInitialisingCutscenes.Traverse(RemoveFromCurrentCutscenes_Callback);
    m_xCurrentCutscenes.Traverse(StopAllCutscenes_Callback);
    m_xCurrentCutscenes.Reset();
    m_xInitialisingCutscenes.Reset();
    m_xFinishingCutscenes.Reset();
}

void Asura_Cutscene_Handler::StopAllCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    if (ppxCutscene && *ppxCutscene) {
        (*ppxCutscene)->Finish();
    }
}

inline bool Asura_Cutscene_Handler::ShouldRenderWidescreenBars()
{
    bool bWidescreen = false;
    m_xCurrentCutscenes.Traverse(ShouldRenderWidescreenBars_Callback, &bWidescreen);
    return bWidescreen;
}

bool Asura_Cutscene_Handler::ShouldRenderWidescreenBars_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene,
                                                                 void *pUserData)
{
    if (ppxCutscene && *ppxCutscene && (*ppxCutscene)->ShouldRenderWidescreenBars()) {
        *(bool *)pUserData = true;
        return false;
    }
    return true;
}

// Calls the generic callback (with or without its data) for every playing cutscene.
inline void Asura_Cutscene_Handler::TraverseCurrentCutscenes()
{
    if (s_pfnGenericCutsceneCallbackWithoutData) {
        m_xCurrentCutscenes.Traverse(s_pfnGenericCutsceneCallbackWithoutData);
    } else if (s_pfnGenericCutsceneCallbackWithData) {
        m_xCurrentCutscenes.Traverse(s_pfnGenericCutsceneCallbackWithData, s_pGenericCutsceneCallbackUserData);
    }
}

// Actor with this guid in any loaded cutscene.
Asura_Cutscene_Actor *Asura_Cutscene_Handler::FindCutsceneActor(unsigned int uGuid)
{
    Asura_Cutscene_Actor *pxActor = 0;
    s_uFindCutsceneActorGuid = uGuid;
    m_xCutsceneStorage.Traverse(FindCutsceneActor_Callback, &pxActor);
    return pxActor;
}

bool Asura_Cutscene_Handler::FindCutsceneActor_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene,
                                                        void *pUserData)
{
    if (ppxCutscene && *ppxCutscene) {
        Asura_Cutscene_Actor *pxActor = (*ppxCutscene)->FindCutsceneActor(s_uFindCutsceneActorGuid);
        if (pxActor) {
            *(Asura_Cutscene_Actor **)pUserData = pxActor;
            return false;
        }
    }
    return true;
}

inline bool Asura_Cutscene_Handler::GetCanSkipCutscenes()
{
    bool bCanSkip = true;
    m_xCurrentCutscenes.Traverse(GetCanSkipCutscenes_Callback, &bCanSkip);
    return bCanSkip;
}

// A playing cutscene that controls the camera is skippable once it has played longer than the skip time.
bool Asura_Cutscene_Handler::GetCanSkipCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene,
                                                          void *pUserData)
{
    if (ppxCutscene) {
        Asura_Cutscene *pxCutscene = *ppxCutscene;
        if (pxCutscene && pxCutscene->ControlsCamera() && pxCutscene->Playing) {
            bool bCanSkip = false;
            if (pxCutscene->m_iCutsceneFlags & 0x200) {
                if (pxCutscene->Timer - pxCutscene->m_fCutsceneStartTime > Asura_Cutscene_System::s_fCutsceneSkipTime) {
                    bCanSkip = true;
                }
            }
            *(bool *)pUserData = *(bool *)pUserData & bCanSkip;
            return *(bool *)pUserData;
        }
    }
    return true;
}

inline void Asura_Cutscene_Handler::SkipCutscenes()
{
    m_xCurrentCutscenes.Traverse(SkipCutscenes_Callback);
}

void Asura_Cutscene_Handler::SkipCutscenes_Callback(unsigned int uHash, Asura_Cutscene **ppxCutscene)
{
    if (ppxCutscene && *ppxCutscene) {
        Asura_Cutscene *pxCutscene = *ppxCutscene;
        if (pxCutscene->ControlsCamera() && pxCutscene->Playing) {
            pxCutscene->SkipToEndOfCutscene();
        }
    }
}
