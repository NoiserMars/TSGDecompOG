// Cutscene. Owns its actors and events. Initialise starts the actors, events and (optionally) a streamed sound track;
// Update advances the timer (looping or finishing at the end time), then events and actors; Finish stops them. A
// negative frame time means use the game time. Subtitles fade in / out over a quarter second at the screen bottom.
// NOTE: float tests against zero are written as plain truth tests (`if (fStartTime)`), the form the original uses.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_Event.h"
#include "Asura_Cutscene_Actor_Camera.h"
#include "Asura_Cutscene_System.h"
#include "Asura_ClientCutscene_Actor_Camera.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Sound_System.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_Handle.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_Music_System.h"
#include "Asura_StreamingBackgroundSound_System.h"
#include "Asura_Network.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_Font_System.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_CommandConsole.h"
#include "Asura_Hash.h"
#include "Asura_RoundToInt.h"
#include "MSL_string.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Cutscene::ToolsPlayback;

static inline float Min(float fA, float fB)
{
    return fA < fB ? fA : fB;
}

Asura_Cutscene::Asura_Cutscene(const Asura_String &name)
{
    CutsceneName = name.Buffer;
    CutsceneDirectory = "";
    NumberOfActors = 0;
    Actors = 0;
    NumberOfEvents = 0;
    Events = 0;
    UseSoundTrack = false;
    Playing = false;
    m_bHasEverPlayed = false;
    HadAnUpdate = false;
    m_fCutsceneStartTime = 0.0f;
    CutsceneEndTime = 0.0f;
    m_usEndCutsceneMessageBlock = 0xffff;
    m_iCutsceneFlags = 516;
    m_uSubtitleHash = 0;
    m_fSubtitleEndTime = 0.0f;
    m_bWaitingForSoundTrack = false;
    m_bAdvancingToTime = false;
    m_bSkipMessagesAfterLoad = false;
    m_uEnabledEvents = 0xffffffff;
    m_fSoundTrackVolume = 1.0f;
    m_pxActiveCamera = 0;
    m_iNumberOfCameras = -1;
    SoundTrackHandle = -1;
    m_fCurrentVolume = 1.0f;
    PlaysOnServer = false;
    m_pxProfileData = 0;
}

Asura_Cutscene::~Asura_Cutscene()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_CUTSCENE);

    if (Playing)
        Asura_Cutscene::Finish();

    if (m_pxProfileData)
        delete m_pxProfileData;

    int i;
    for (i = 0; i < NumberOfActors; i++)
        delete Actors[i];
    if (Actors) {
        delete[] Actors;
        Actors = 0;
    }

    for (i = 0; i < NumberOfEvents; i++)
        delete Events[i];
    if (Events) {
        delete[] Events;
        Events = 0;
    }

    Asura_ResourceAllocator::PopResource();
}

Asura_Cutscene *Asura_Cutscene::AllocateCutscene(int iCutsceneType, const Asura_String &xName)
{
    Asura_Cutscene *pxCutscene = Project_AllocateCutscene(iCutsceneType, xName);
    if (!pxCutscene && iCutsceneType == 0)
        pxCutscene = new Asura_Cutscene(xName);
    return pxCutscene;
}

void Asura_Cutscene::PreDestructionCleanup()
{
    Asura_StaticMessage_System::s_xHandler.DeleteMessageBlock(m_usEndCutsceneMessageBlock);
    m_usEndCutsceneMessageBlock = 0xffff;

    int i;
    for (i = 0; i < NumberOfActors; i++)
        Actors[i]->PreDestructionCleanup();
    for (i = 0; i < NumberOfEvents; i++)
        Events[i]->PreDestructionCleanup(this);
}



void Asura_Cutscene::Initialise()
{
    if (Playing)
        Finish();

    Timer = 0.0f;
    Playing = true;
    m_bHasEverPlayed = true;
    HadAnUpdate = false;
    m_uSubtitleHash = 0;
    m_fSubtitleEndTime = 0.0f;
    m_pxActiveCamera = 0;
    m_bSkipMessagesAfterLoad = false;

    int i;
    for (i = 0; i < NumberOfActors; i++)
        Actors[i]->Initialise();

    for (i = 0; i < NumberOfActors; i++)
        Actors[i]->InitialiseAttachments();

    if (ControlsCamera())
        Asura_Render::s_bCutsceneHasCameraControl = true;

    if (m_iCutsceneFlags & 1) {
        CutsceneEndTime = 0.0f;
        for (i = 0; i < NumberOfActors; i++) {
            float fTime = Actors[i]->GetLastPointTime();
            if (fTime > CutsceneEndTime)
                CutsceneEndTime = fTime;
        }
    }

    for (i = 0; i < NumberOfEvents; i++)
        Events[i]->Initialise();

    if (ShouldUseSoundTrack()) {
        if (!(m_iCutsceneFlags & 0x800)) {
            if (CutsceneSoundTrackIsExclusive()) {
                Asura_MetaMusic_System::Pause(false);
                Asura_StreamingBackgroundSound_System::StopAll();
            } else {
                Asura_MetaMusic_System::Pause(false);
            }
            if (Asura_Sound_System::s_pxStreamingSoundList->Position == Asura_Sound_System::Platform_GetMaxStreamingSounds()) {
                if (!Asura_Music_System::StopSecondary()) {
                    Asura_MetaMusic_System::PauseAndReleaseSound(true);
                    Asura_MetaMusic_System::Unpause();
                    if (Asura_Sound_System::s_pxStreamingSoundList->Position ==
                        Asura_Sound_System::Platform_GetMaxStreamingSounds())
                        Asura_Sound_System::EnsureAllStreamingSoundsAreStopped();
                }
            }
        }

        Asura_Cutscene_System::s_bPlayingSoundTrack = true;

        char szSoundName[256];
        LocaliseSoundName(SoundTrackName.Buffer, szSoundName, 256);
        SoundTrackHandle = Asura_Sound_System::CreateStreamingSound(szSoundName, Asura_Sound_System::SoundGroup_SoundFX);
        if (SoundTrackHandle != -1) {
            Asura_Sound_System::PlayStreamingSound(SoundTrackHandle, false, true);
            UpdateVolume(true);
            m_bWaitingForSoundTrack = true;
            Asura_Sound_System::PauseStreamingSound(SoundTrackHandle);
            if (m_iCutsceneFlags & 0x1000) {
                float fSoundTrackLength = Asura_Sound_System::GetStreamingSoundLength(SoundTrackHandle);
                if (fSoundTrackLength > 0.0f)
                    SetCutsceneEndTimeFromRealTimeDuration(fSoundTrackLength);
            }
        }
    }

    float fStartTime = m_fCutsceneStartTime;
    if (fStartTime)
        AdvanceToTime(fStartTime);

    Asura_Cutscene_System::s_xHandler.CutsceneStarted(this);
}

void Asura_Cutscene::Finish()
{
    if (Playing) {
        Playing = false;

        int i;
        for (i = 0; i < NumberOfEvents; i++)
            Events[i]->Finish();
        for (i = 0; i < NumberOfActors; i++)
            Actors[i]->Finish();

        if (ShouldUseSoundTrack()) {
            Asura_Cutscene_System::s_bPlayingSoundTrack = false;
            if (SoundTrackHandle != -1) {
                Asura_Sound_System::StopStreamingSound(SoundTrackHandle);
                Asura_Sound_System::ReleaseStreamingSound(SoundTrackHandle);
                SoundTrackHandle = -1;
            }
            if (!(m_iCutsceneFlags & 0x800))
                Asura_MetaMusic_System::Unpause();
        }

        if (ControlsCamera())
            Asura_Render::s_bCutsceneHasCameraControl = false;

        Asura_Cutscene_System::s_xHandler.CutsceneFinished(this);

        if (m_pxProfileData && m_pxProfileData->bProfiling) {
            float fAvgFPS = m_pxProfileData->uNumSamples ?
                                m_pxProfileData->fFPSSum / (float)m_pxProfileData->uNumSamples : 0.0f;
            unsigned int uSamples = 1;
            if (m_pxProfileData->uNumSamples >= 1)
                uSamples = m_pxProfileData->uNumSamples;
            Asura_CommandConsole::Printf(
                "Cutscene '%s' finished. Average FPS: %.1f. Min FPS: %.1f. Max tris: %u. Avg tris: %u.",
                CutsceneName.Buffer, fAvgFPS, m_pxProfileData->fMinFPS, m_pxProfileData->uMaxTris,
                m_pxProfileData->uTotalTris / uSamples);
            m_pxProfileData->bProfiling = false;
        }
    }
}

void Asura_Cutscene::PerformEndOfCutsceneTasks()
{
    if (m_usEndCutsceneMessageBlock == 0xffff)
        return;
    if (!Asura_Network::s_pfnProject_ServerMessageHandler)
        return;
    if (m_bSkipMessagesAfterLoad)
        return;
    Asura_StaticMessage_System::s_xHandler.SendMessages(m_usEndCutsceneMessageBlock, 999, 0.0f);
}

void Asura_Cutscene::Update(float fFrameTime)
{
    if (SoundTrackHandle != -1 && m_bWaitingForSoundTrack && !m_bAdvancingToTime) {
        if (Asura_Sound_System::StreamingSoundIsReady(SoundTrackHandle) && HadAnUpdate) {
            Asura_Sound_System::ResumeStreamingSound(SoundTrackHandle);
            m_bWaitingForSoundTrack = false;
        }
        if (!ToolsPlayback)
            fFrameTime = 0.0f;
    }

    if (SoundTrackHandle != -1)
        UpdateVolume(false);

    if (CutsceneEndTime && Timer == CutsceneEndTime && !ToolsPlayback) {
        Finish();
        PerformEndOfCutsceneTasks();
        return;   // the end-of-cutscene path returns before HadAnUpdate is set
    } else {
        if (fFrameTime < 0.0f)
            fFrameTime = Asura_Timers::s_fGameTime;

        Timer += fFrameTime;

        if (CutsceneEndTime && Timer >= CutsceneEndTime) {
            if (m_iCutsceneFlags & 2) {
                while (Timer >= CutsceneEndTime)
                    Timer -= CutsceneEndTime;
                fFrameTime = Timer;
                float fStartTimeCopy = m_fCutsceneStartTime;
                m_fCutsceneStartTime = 0.0f;
                Finish();
                Initialise();
                m_fCutsceneStartTime = fStartTimeCopy;
                Timer = fFrameTime;
            } else {
                fFrameTime -= Timer - CutsceneEndTime;
                if (fFrameTime < 0.0f)
                    fFrameTime = 0.0f;
                Timer = CutsceneEndTime;
            }
        }

        int i;
        for (i = 0; i < NumberOfEvents; i++)
            Events[i]->Update(this);
        for (i = 0; i < NumberOfActors; i++)
            Actors[i]->Update(fFrameTime);

        if (m_pxProfileData && m_pxProfileData->bProfiling) {
            unsigned int uTris = 0;
            for (int iSystem = 0; iSystem < 11; iSystem++)
                uTris += Asura_Render::s_aiNumberOfTrianglesRendered[iSystem];
            m_pxProfileData->uTotalTris += uTris;
            if (uTris > m_pxProfileData->uMaxTris)
                m_pxProfileData->uMaxTris = uTris;
            float fFPS = Asura_Timers::s_fFrameRate;
            if (fFPS < m_pxProfileData->fMinFPS)
                m_pxProfileData->fMinFPS = fFPS;
            m_pxProfileData->fFPSSum += fFPS;
            m_pxProfileData->uNumSamples++;
        }
    }

    HadAnUpdate = true;
}

void Asura_Cutscene::AdvanceToTime(float time)
{
    if (Playing) {
        if (time < Timer) {
            Finish();
            Initialise();
        }
        m_bAdvancingToTime = true;
        Update(time - Timer);
        if (m_bSkipMessagesAfterLoad)
            Update(0.0f);
        m_bAdvancingToTime = false;
    }
}

void Asura_Cutscene::SkipToEndOfCutscene()
{
    if (Playing) {
        if (CutsceneEndTime && !(m_iCutsceneFlags & 2)) {
            AdvanceToTime(CutsceneEndTime + 1.0f);
            if (Playing)
                Update(-1.0f);
            return;
        }
        Finish();
    }
}

void Asura_Cutscene::Render()
{
    if (Playing) {
        if (!HadAnUpdate)
            Update(0.0f);
        for (int i = 0; i < NumberOfActors; i++)
            Actors[i]->Render();
    }
}

void Asura_Cutscene::RenderShadows()
{
    if (Playing) {
        if (!HadAnUpdate)
            Update(0.0f);
        for (int i = 0; i < NumberOfActors; i++)
            Actors[i]->RenderShadow();
    }
}

void Asura_Cutscene::SetSubtitle(unsigned int uSubtitleHash, float fEndTime)
{
    m_uSubtitleHash = uSubtitleHash;
    m_fSubtitleStartTime = Timer;
    m_fSubtitleEndTime = fEndTime;
}

void Asura_Cutscene::RenderSubtitles()
{
    if (!m_uSubtitleHash)
        return;
    if (Timer > m_fSubtitleEndTime)
        return;
    const wchar_t *wszText = Asura_HashedLocalisedText::GetString(0x25c2af8a, m_uSubtitleHash);    // "Cutscene"
    if (!wszText)
        return;
    float fTimeFromEnd = Min(Timer - m_fSubtitleStartTime, m_fSubtitleEndTime - Timer);
    float fAlpha = Min(1.0f, fTimeFromEnd / 0.25f);
    RenderSubtitle(wszText, fAlpha);
}

inline void Asura_Cutscene::GetSubtitleRect(Asura_Bounding_Rectangle &xRect)
{
    xRect.MinX = 0.06f;
    xRect.MaxX = 0.94f;
    xRect.MinY = Min(0.875f, 1.0f - Asura_Cutscene_System::GetWidescreenBarHeight());
    xRect.MaxY = 1.0f;
}

void Asura_Cutscene::RenderSubtitle(const wchar_t *wszText, float fAlpha) const
{
    Asura_Bounding_Rectangle xRect;
    GetSubtitleRect(xRect);
    Asura_Font_System::SetFont(Asura_Cutscene_System::s_uSubtitleFontIndex);
    unsigned int uColour = 0x00ffffff;
    uColour |= RoundToInt(255.0f * fAlpha) << 24;
    Asura_Font_System::Print(xRect, 0.0f, 0.0f, 0.75f, 0.9f, uColour, 197, wszText);
}

void Asura_Cutscene::SetProfiling(bool bProfiling)
{
    if (bProfiling && !Asura_Network::s_pfnProject_ClientMessageHandler)
        bProfiling = false;

    if (bProfiling) {
        if (!m_pxProfileData)
            m_pxProfileData = new ProfileData;
        if (m_pxProfileData) {
            m_pxProfileData->bProfiling = true;
            m_pxProfileData->uTotalTris = 0;
            m_pxProfileData->uMaxTris = 0;
            m_pxProfileData->fMinFPS = 1.0e30f;
            m_pxProfileData->fFPSSum = 0.0f;
            m_pxProfileData->uNumSamples = 0;
        }
    } else if (m_pxProfileData) {
        m_pxProfileData->bProfiling = false;
    }
}

bool Asura_Cutscene::ControlsCamera() const
{
    return !Asura_ClientCutscene_Actor_Camera::Disable && GetNumberOfCameras() != 0;
}

bool Asura_Cutscene::WouldCutsceneBePlayingAtThisTime(float fTime) const
{
    if (CutsceneEndTime == 0.0f)
        return true;
    if (m_iCutsceneFlags & 2)
        return true;
    return fTime < CutsceneEndTime;
}

void Asura_Cutscene::SendAllMessages()
{
    for (int i = 0; i < NumberOfEvents; i++) {
        if (Events[i]->m_iType == 4 && !Events[i]->m_bIgnoreWhenAdvancingToTime)
            Events[i]->Trigger(this);
    }
    PerformEndOfCutsceneTasks();
}

void Asura_Cutscene::LocaliseSoundName(const char *pcName, char *pcResult, unsigned int) const
{
    strcpy(pcResult, pcName);
}

Asura_Cutscene_Actor *Asura_Cutscene::FindCutsceneActor(unsigned int uGuid)
{
    for (int i = 0; i < NumberOfActors; i++) {
        if (uGuid == Actors[i]->m_uGuid)
            return Actors[i];
    }
    return 0;
}

Asura_Cutscene_Actor *Asura_Cutscene::GetActorByName(const char *pszName)
{
    if (!pszName)
        return 0;
    int iNumberOfActors = NumberOfActors;
    Asura_Cutscene_Actor **ppxActors;
    for (int i = 0; i < iNumberOfActors; i++) {
        ppxActors = Actors;
        if (strcmp(pszName, ppxActors[i]->ActorName.Buffer) == 0)
            return ppxActors[i];
    }
    return 0;
}

bool Asura_Cutscene::SetActiveCamera(Asura_Cutscene_Actor_Camera *pxActor)
{
    if (!pxActor || !pxActor->IsCamera() || !Playing)
        return false;
    m_pxActiveCamera = pxActor;
    return true;
}

bool Asura_Cutscene::SetActiveCameraByHash(unsigned int uHash)
{
    for (int i = 0; i < NumberOfActors; i++) {
        if (Actors[i]->IsCamera() && uHash == Asura_GetHashID(Actors[i]->ActorName.Buffer))
            return SetActiveCamera((Asura_Cutscene_Actor_Camera *)Actors[i]);
    }
    return false;
}

bool Asura_Cutscene::ShouldRenderWidescreenBars() const
{
    return ControlsCamera() && (m_iCutsceneFlags & 4);
}

void Asura_Cutscene::SetCutsceneEndTimeFromRealTimeDuration(float fDuration)
{
    float fTimeScale = 1.0f;
    float fRealTime = 0.0f;
    float fCutsceneTime = m_fCutsceneStartTime;

    for (int i = 0; i < NumberOfEvents; i++) {
        Asura_Cutscene_Event *pxEvent = Events[i];
        if (pxEvent->m_iType == 1) {
            if (pxEvent->m_fTriggerTime > fCutsceneTime) {
                float fTimeDiff = pxEvent->m_fTriggerTime - fCutsceneTime;
                fRealTime += fTimeDiff / fTimeScale;
                fCutsceneTime = pxEvent->m_fTriggerTime;
            }
            if (fRealTime >= fDuration)
                break;
            fTimeScale = ((Asura_Cutscene_Event_TimeScale *)pxEvent)->m_fTimeScale;
        }
    }

    fCutsceneTime += fTimeScale * (fDuration - fRealTime);
    CutsceneEndTime = fCutsceneTime;
}

// NOTE: inline helpers are defined after the last ordinary function, which keeps the header virtuals they call
// (IsCamera, GetVolume) in the original's order.
inline unsigned int Asura_Cutscene::GetNumberOfCameras() const
{
    if (m_iNumberOfCameras < 0) {
        Asura_Cutscene *pxThis = const_cast<Asura_Cutscene *>(this);
        pxThis->m_iNumberOfCameras = 0;
        for (int i = 0; i < NumberOfActors; i++) {
            if (Actors[i]->IsCamera())
                pxThis->m_iNumberOfCameras++;
        }
    }
    return m_iNumberOfCameras;
}

inline void Asura_Cutscene::UpdateVolume(bool bForceUpdate)
{
    if (SoundTrackHandle != -1) {
        float fVolume = m_fSoundTrackVolume * GetVolume();
        fVolume *= Asura_Sound_Mixer_System::GetMixerVolume(Asura_Sound_Mixer_System::FindChannelInternal(0x92934229));    // "Cutscenes"
        if (bForceUpdate || fVolume != m_fCurrentVolume) {
            m_fCurrentVolume = fVolume;
            Asura_Sound_System::StreamingSoundSetVolume(SoundTrackHandle, fVolume);
        }
    }
}
