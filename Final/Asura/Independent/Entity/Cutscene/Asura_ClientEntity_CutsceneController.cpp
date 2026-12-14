// Client cutscene controller. Messages 99 / 100 start its cutscene (99 profiles it from the start; 100 resumes at the
// message's time, optionally skipping the end-of-cutscene messages and camera); 4 stops it. Also updates its enabled
// events (102) and active camera (84).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_CutsceneController.h"
#include "Asura_ClientCutscene_Actor_Camera.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Cutscene_Messages.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ClientEntity_CutsceneController::Asura_ClientEntity_CutsceneController()
{
    Classification = AsuraEntityClass_CutsceneController;
    m_bInitialised = false;
    m_bPlaying = false;
    m_uCutsceneHash = 0;
    m_pxCutscene = 0;
    AddToUpdateableList();
}

Asura_ClientEntity_CutsceneController::~Asura_ClientEntity_CutsceneController()
{
    if (GetCutsceneHash()) {
        Asura_Cutscene *pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(m_uCutsceneHash);
        if (pxCutscene && pxCutscene->Playing)
            pxCutscene->Finish();
    }
    RemoveFromUpdateableList(true);
}

void Asura_ClientEntity_CutsceneController::Update()
{
    if (m_bPlaying) {
        if (m_pxCutscene && m_pxCutscene->Playing)
            m_pxCutscene->Update(-1.0f);
        else
            m_bPlaying = false;
    }
}

void Asura_ClientEntity_CutsceneController::Render()
{
    if (m_bPlaying) {
        if (m_pxCutscene && m_pxCutscene->Playing)
            m_pxCutscene->Render();
        else
            m_bPlaying = false;
    }
}

bool Asura_ClientEntity_CutsceneController::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;

    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CUTSCENECONTROLLER_PROFILE_CUTSCENE:
    case ASURA_MSG_CUTSCENECONTROLLER_ACTIVATE: {
        const Asura_Msg_ActivateCutscene *pxData = (const Asura_Msg_ActivateCutscene *)pxMessage->m_pData;
        if (!m_bInitialised) {
            m_pxCutscene = Asura_Cutscene_System::s_xHandler.GetCutsceneByHash(pxData->m_uHash);
            m_uCutsceneHash = pxData->m_uHash;
            if (!m_pxCutscene)
                return false;
            m_bInitialised = true;
        }
        if (!m_pxCutscene->Playing) {
            bool bProfile = pxMessage->m_usMsgID == ASURA_MSG_CUTSCENECONTROLLER_PROFILE_CUTSCENE;
            float fTimer = 0.0f;
            if (pxMessage->m_usMsgID != ASURA_MSG_CUTSCENECONTROLLER_PROFILE_CUTSCENE)
                fTimer = pxData->m_fTimer;
            bool bSkipMessagesAfterLoad = (pxData->m_ucFlags & Asura_Msg_ActivateCutscene::FLAG_SKIP_MESSSAGES_AFTER_LOAD) != 0;
            bool bOldUseSoundTrack = m_pxCutscene->UseSoundTrack;
            bool bOldCameraDisable = Asura_ClientCutscene_Actor_Camera::Disable;
            if ((pxData->m_ucFlags & Asura_Msg_ActivateCutscene::FLAG_SKIP_MESSSAGES_AFTER_LOAD) && fTimer >= m_pxCutscene->CutsceneEndTime &&
                0.0f != m_pxCutscene->CutsceneEndTime && !(m_pxCutscene->m_iCutsceneFlags & 2)) {
                m_pxCutscene->UseSoundTrack = false;
                Asura_ClientCutscene_Actor_Camera::Disable = true;
            }
            m_pxCutscene->Initialise();
            m_pxCutscene->m_uEnabledEvents = pxData->m_uEnabledEvents;
            m_pxCutscene->SetProfiling(bProfile);
            m_bPlaying = true;
            if (0.0f != fTimer) {
                m_pxCutscene->m_bSkipMessagesAfterLoad = bSkipMessagesAfterLoad;
                m_pxCutscene->AdvanceToTime(fTimer);
                m_pxCutscene->m_bSkipMessagesAfterLoad = false;
            }
            if (bSkipMessagesAfterLoad) {
                m_pxCutscene->UseSoundTrack = bOldUseSoundTrack;
                Asura_ClientCutscene_Actor_Camera::Disable = bOldCameraDisable;
            }
        }
        return true;
    }
    case ASURA_MSG_DEACTIVATE:
        if (!m_pxCutscene)
            return false;
        if (m_pxCutscene->Playing) {
            m_pxCutscene->Finish();
            m_bPlaying = false;
        }
        return true;
    case ASURA_MSG_CUTSCENECONTROLLER_CLIENTUPDATE:
        return true;
    case ASURA_MSG_CUTSCENECONTROLLER_UPDATEEVENTSTATE:
        if (m_pxCutscene)
            m_pxCutscene->m_uEnabledEvents = *(const unsigned int *)pxMessage->m_pData;
        return true;
    case ASURA_MSG_CUTSCENE_SETCAMERA: {
        const unsigned int *puCameraHash = (const unsigned int *)pxMessage->m_pData;
        if (m_pxCutscene && m_pxCutscene->Playing && *puCameraHash)
            m_pxCutscene->SetActiveCameraByHash(*puCameraHash);
        return true;
    }
    }
    return false;
}
