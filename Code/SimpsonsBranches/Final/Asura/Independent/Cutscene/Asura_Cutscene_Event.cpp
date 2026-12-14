// Cutscene events: allocation by type, shared trigger logic, per-event behaviour.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_Event.h"
#include "Asura_Cutscene_Actor_Camera.h"
#include "Asura_ClientCutscene_Actor_Camera.h"
#include "Asura_Camera.h"
#include "Asura_Timers.h"
#include "Asura_Network.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Beam_System.h"
#include "Asura_TiledTextureManagement.h"
#include "Asura_FullScreenSFX_System.h"
#include "Asura_DepthOfField_System.h"
#include "Asura_RoundToInt.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Cutscene_Event::Asura_Cutscene_Event(int iType, Asura_Cutscene *pxCutscene)
{
    m_iType = iType;
    m_fTriggerTime = 0.0f;
    m_pxTargetActor = 0;
    m_xTargetActorName = "";
    m_iParentEventIndex = -1;
    m_pxCutscene = pxCutscene;
    m_iAnimationFlag = 1;
    m_pxAnimationFlagActor = 0;
    m_xAnimationFlagActorName = "";
    m_uEventFlags = 0;
    m_iEnableID = 0;
}

// Creates the event of the given type (project gets first chance).
Asura_Cutscene_Event *Asura_Cutscene_Event::AllocateEvent(int iEventType, Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event *pxEvent = Project_AllocateEvent(iEventType, pxCutscene);
    if (!pxEvent) {
        switch (iEventType) {
        case ACET_AnimationChange:
            pxEvent = new Asura_Cutscene_Event_AnimationChange(pxCutscene);
            break;
        case ACET_SecondaryAnimation:
            pxEvent = new Asura_Cutscene_Event_SecondaryAnimation(pxCutscene);
            break;
        case ACET_TimeScale:
            pxEvent = new Asura_Cutscene_Event_TimeScale(pxCutscene);
            break;
        case ACET_FieldOfView:
            pxEvent = new Asura_Cutscene_Event_FieldOfView(pxCutscene);
            break;
        case ACET_Trigger:
            pxEvent = new Asura_Cutscene_Event_Trigger(pxCutscene);
            break;
        case ACET_LoopBack:
            pxEvent = new Asura_Cutscene_Event_LoopBack(pxCutscene);
            break;
        case ACET_ActivateAttachment:
            pxEvent = new Asura_Cutscene_Event_Attachment(ACET_ActivateAttachment, pxCutscene);
            break;
        case ACET_DeactivateAttachment:
            pxEvent = new Asura_Cutscene_Event_Attachment(ACET_DeactivateAttachment, pxCutscene);
            break;
        case ACET_AttachmentControl:
            pxEvent = new Asura_Cutscene_Event_AttachmentControl(pxCutscene);
            break;
        case ACET_NextScriptLine:
            pxEvent = new Asura_Cutscene_Event_NextScriptLine(pxCutscene);
            break;
        case ACET_Beam:
            pxEvent = new Asura_Cutscene_Event_Beam(pxCutscene);
            break;
        case ACET_Fade:
            pxEvent = new Asura_Cutscene_Event_Fade(pxCutscene);
            break;
        case ACET_ReactivateAttachment:
            pxEvent = new Asura_Cutscene_Event_Attachment(ACET_ReactivateAttachment, pxCutscene);
            break;
        case ACET_DepthOfField:
            pxEvent = new Asura_Cutscene_Event_DepthOfField(pxCutscene);
            break;
        case ACET_TemplateWrapper:
            pxEvent = new Asura_Cutscene_Event_TemplateWrapper(pxCutscene);
            break;
        case ACET_TextureAnimation:
            pxEvent = new Asura_Cutscene_Event_TextureAnimation(pxCutscene);
            break;
        case ACET_Subtitle:
            pxEvent = new Asura_Cutscene_Event_Subtitle(pxCutscene);
            break;
        case ACET_Sound:
            pxEvent = new Asura_Cutscene_Event_Sound(pxCutscene);
            break;
        case ACET_ChangeCamera:
            pxEvent = new Asura_Cutscene_Event_ChangeCamera(pxCutscene);
            break;
        case ACET_ChangeCameraTarget:
            pxEvent = new Asura_Cutscene_Event_ChangeCameraTarget(pxCutscene);
            break;
        }
    }
    return pxEvent;
}

void Asura_Cutscene_Event::Initialise()
{
    m_bTriggered = false;
    m_fNextTriggerTime = m_fTriggerTime;
}

// Animation-flag-timed events are re-timed from the moment they fire.
void Asura_Cutscene_Event::Trigger(Asura_Cutscene *pxCutscene)
{
    if (m_pxAnimationFlagActor && m_pxCutscene)
        m_fNextTriggerTime = m_pxCutscene->Timer + m_fTriggerTime;
    m_bTriggered = true;
}

// An animation-flag event can fire again once the cutscene passes its trigger time.
void Asura_Cutscene_Event::UpdateAfterTrigger(Asura_Cutscene *pxCutscene)
{
    if (m_pxAnimationFlagActor && m_pxCutscene && m_pxCutscene->Timer > m_fNextTriggerTime)
        m_bTriggered = false;
}

inline bool Asura_Cutscene_Event::IsTimeToTrigger(float fTime)
{
    if (m_pxAnimationFlagActor) {
        int iFlags = m_pxAnimationFlagActor->GetAnimationFlagsForLastFrame();
        if (iFlags & m_iAnimationFlag)
            return true;
        return false;
    }
    if (!m_bTriggered) {
        if (m_fNextTriggerTime <= fTime) {
            m_bTriggered = true;
            return true;
        }
        return false;
    }
    return false;
}

inline bool Asura_Cutscene_Event::IsEnabled() const
{
    if (!m_iEnableID)
        return true;
    return (m_pxCutscene->m_uEnabledEvents & (1 << (m_iEnableID - 1))) != 0;
}

// Fires when its time (or animation flag) comes, unless skipped while advancing or disabled.
void Asura_Cutscene_Event::Update(Asura_Cutscene *pxCutscene)
{
    if (HasBeenTriggered()) {
        UpdateAfterTrigger(pxCutscene);
        return;
    }
    if (IsTimeToTrigger(pxCutscene->Timer)) {
        if ((m_bIgnoreWhenAdvancingToTime && pxCutscene->m_bAdvancingToTime) || !IsEnabled())
            Asura_Cutscene_Event::Trigger(pxCutscene);
        else
            Trigger(pxCutscene);
    }
}

Asura_Cutscene_Event_AnimationChange::Asura_Cutscene_Event_AnimationChange(Asura_Cutscene *_Cutscene)
    : Asura_Cutscene_Event(0, _Cutscene)
{
    m_iAnimationIndex = -1;
    m_iAnimationFlags = 1;
    m_fTweenDuration = 0.2f;
    m_fStartTimer = 0.0f;
    m_fEndTimer = 0.0f;
}

void Asura_Cutscene_Event_AnimationChange::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (!m_pxTargetActor)
        return;
    if (m_pxTargetActor->IsHierarchyActor()) {
        if (m_iAnimationIndex != -1) {
            Asura_Cutscene_Actor_Hierarchy *actor = (Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor;
            if (m_iAnimationFlags & 0x80000000)
                actor->PlayAnimationToPos(m_iAnimationIndex, m_fNextTriggerTime, m_fStartTimer, m_fEndTimer,
                                          m_iAnimationFlags & 0x3ffffffe, m_fTweenDuration);
            else
                actor->ChangeAnimation(m_iAnimationIndex, m_fNextTriggerTime, m_iAnimationFlags & 0x3fffffff,
                                       m_fTweenDuration);
            actor->m_bIgnoreAnimMovement = (m_iAnimationFlags & 0x40000000) != 0;
        }
    } else if (m_pxTargetActor->Type == ACAT_Camera) {
        ((Asura_Cutscene_Actor_Camera *)m_pxTargetActor)->ChangeAnimation(m_iAnimationIndex, m_fNextTriggerTime,
                                                                          m_iAnimationFlags);
    }
}

void Asura_Cutscene_Event_AnimationChange::LoadFiles()
{
    if (m_pxTargetActor && m_iAnimationIndex != -1)
        m_pxTargetActor->LoadAnimFile(m_pxCutscene->AnimationNames.GetName(m_iAnimationIndex),
                                      m_pxCutscene->AnimationFileNames.GetName(m_iAnimationIndex));
}

// Releases the animation's names from the cutscene's lists.
void Asura_Cutscene_Event_AnimationChange::PreDestructionCleanup(Asura_Cutscene *cutscene)
{
    if (m_iAnimationIndex != -1) {
        cutscene->AnimationNames.RemoveName(m_iAnimationIndex);
        cutscene->AnimationFileNames.RemoveName(m_iAnimationIndex);
        m_iAnimationIndex = -1;
    }
}

Asura_Cutscene_Event_SecondaryAnimation::Asura_Cutscene_Event_SecondaryAnimation(Asura_Cutscene *_Cutscene)
    : Asura_Cutscene_Event_AnimationChange(_Cutscene)
{
    m_iType = 3;
    m_fWeight = 1.0f;
    m_fDuration = 0.0f;
    m_fTweenDuration = 0.0f;
    m_iAnimHandle = -1;
}

void Asura_Cutscene_Event_SecondaryAnimation::Initialise()
{
    Asura_Cutscene_Event::Initialise();
    m_iAnimHandle = -1;
}

void Asura_Cutscene_Event_SecondaryAnimation::Finish()
{
    if (m_iAnimHandle != -1 && m_pxTargetActor) {
        ((Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor)->RemoveSecondaryAnimation(m_iAnimHandle);
        m_iAnimHandle = -1;
    }
}

// Secondary animation without a duration stays on (handle not kept).
void Asura_Cutscene_Event_SecondaryAnimation::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_pxTargetActor) {
        if (m_iAnimationIndex != -1) {
            Asura_Cutscene_Actor_Hierarchy *actor = (Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor;
            bool bAutoRemove = m_fDuration == 0.0f;
            if (m_iAnimationFlags & 0x80000000)
                m_iAnimHandle = actor->PlaySecondaryAnimationToPos(m_iAnimationIndex, m_fNextTriggerTime,
                                                                   m_fStartTimer, m_fEndTimer,
                                                                   m_iAnimationFlags & 0x3ffffffe, m_fWeight,
                                                                   m_fTweenDuration, bAutoRemove);
            else
                m_iAnimHandle = actor->PlaySecondaryAnimation(m_iAnimationIndex, m_fNextTriggerTime,
                                                              m_iAnimationFlags & 0x3fffffff, m_fWeight,
                                                              m_fTweenDuration, bAutoRemove);
            if (m_fDuration == 0.0f)
                m_iAnimHandle = -1;
        }
    }
}

void Asura_Cutscene_Event_SecondaryAnimation::UpdateAfterTrigger(Asura_Cutscene *pxCutscene)
{
    if (m_iAnimHandle != -1 && pxCutscene->Timer >= m_fDuration + m_fNextTriggerTime && m_pxTargetActor) {
        ((Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor)->RemoveSecondaryAnimation(m_iAnimHandle);
        m_iAnimHandle = -1;
    }
}

Asura_Cutscene_Event_TextureAnimation::Asura_Cutscene_Event_TextureAnimation(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(14, pxCutscene)
{
    m_iSequence = 0;
    m_fSpeed = 1.0f;
    m_uTextureAnimFlags = 0;
}

void Asura_Cutscene_Event_TextureAnimation::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_pxTargetActor)
        ((Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor)->ChangeTextureAnimation(m_iSequence, m_fSpeed,
                                                                                    m_uTextureAnimFlags);
}

Asura_Cutscene_Event_TimeScale::Asura_Cutscene_Event_TimeScale(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(1, pxCutscene)
{
    m_fTimeScale = 1.0f;
    m_fPreCutsceneTimeScale = 1.0f;
}

void Asura_Cutscene_Event_TimeScale::Initialise()
{
    Asura_Cutscene_Event::Initialise();
    m_fPreCutsceneTimeScale = Asura_Timers::GetGameTimeScale();
}

void Asura_Cutscene_Event_TimeScale::Finish()
{
    Asura_Timers::SetGameTimeScale(m_fPreCutsceneTimeScale);
}

void Asura_Cutscene_Event_TimeScale::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    Asura_Timers::SetGameTimeScale(m_fTimeScale);
}

Asura_Cutscene_Event_FieldOfView::Asura_Cutscene_Event_FieldOfView(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(2, pxCutscene)
{
    m_fDuration = 0.0f;
    m_fFinalFOV = 75.0f;
}

// Starts from the target camera's FOV (the game camera's if no camera is named).
void Asura_Cutscene_Event_FieldOfView::Trigger(Asura_Cutscene *cutscene)
{
    Asura_Cutscene_Event::Trigger(cutscene);
    if (m_xTargetActorName.IsNull()) {
        float fFOV = 2.0f * Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX;
        m_fInitialFOV = 57.29578f * fFOV;
    } else if (m_pxTargetActor && m_pxTargetActor->IsCamera()) {
        float fFOV = ((Asura_Cutscene_Actor_Camera *)m_pxTargetActor)->m_fCurrentFOV;
        m_fInitialFOV = 57.29578f * fFOV;
    } else {
        m_fInitialFOV = m_fFinalFOV;
    }
    m_bFinished = false;
    UpdateAfterTrigger(cutscene);
}

void Asura_Cutscene_Event_FieldOfView::UpdateAfterTrigger(Asura_Cutscene *pxCutscene)
{
    if (m_bFinished || Asura_ClientCutscene_Actor_Camera::Disable)
        return;
    float newFOV;
    if (pxCutscene->Timer >= m_fDuration + m_fNextTriggerTime) {
        m_bFinished = true;
        newFOV = m_fFinalFOV;
    } else {
        newFOV = m_fInitialFOV + (m_fFinalFOV - m_fInitialFOV) * ((pxCutscene->Timer - m_fNextTriggerTime) / m_fDuration);
    }
    newFOV = 0.017453292f * newFOV;
    if (m_xTargetActorName.IsNull()) {
        for (int i = 0; i < m_pxCutscene->NumberOfActors; i++) {
            if (m_pxCutscene->Actors[i]->IsCamera())
                ((Asura_Cutscene_Actor_Camera *)m_pxCutscene->Actors[i])->m_fCurrentFOV = newFOV;
        }
    } else if (m_pxTargetActor && m_pxTargetActor->IsCamera()) {
        ((Asura_Cutscene_Actor_Camera *)m_pxTargetActor)->m_fCurrentFOV = newFOV;
    }
}

Asura_Cutscene_Event_Trigger::Asura_Cutscene_Event_Trigger(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(4, pxCutscene)
{
    m_sMessageBlock = 0xffff;
}

void Asura_Cutscene_Event_Trigger::PreDestructionCleanup(Asura_Cutscene *pxCutscene)
{
    Asura_StaticMessage_System::s_xHandler.DeleteMessageBlock(m_sMessageBlock);
    m_sMessageBlock = 0xffff;
}

// Sends the message block on the server, unless the messages already went before a load.
void Asura_Cutscene_Event_Trigger::Trigger(Asura_Cutscene *pxCutscene)
{
    if (m_sMessageBlock != 0xffff && Asura_Network::s_pfnProject_ServerMessageHandler &&
        !pxCutscene->m_bSkipMessagesAfterLoad)
        Asura_StaticMessage_System::s_xHandler.SendMessages(m_sMessageBlock, 999, 0.0f);
    Asura_Cutscene_Event::Trigger(pxCutscene);
}

Asura_Cutscene_Event_LoopBack::Asura_Cutscene_Event_LoopBack(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(5, pxCutscene)
{
    m_fNumSecondsToLoopBack = 0.0f;
    m_iEventToLoopBackTo = -1;
}

// Moves the affected events back by whole loops so the cutscene repeats from the loop start.
void Asura_Cutscene_Event_LoopBack::Trigger(Asura_Cutscene *pxCutscene)
{
    float fTimeToLoopBackTo;
    if (m_iEventToLoopBackTo >= 0) {
        Asura_Cutscene_Event *pEvent = pxCutscene->Events[m_iEventToLoopBackTo];
        m_fNumSecondsToLoopBack = m_fTriggerTime - pEvent->m_fTriggerTime;
        if (m_fNumSecondsToLoopBack < 0.0f)
            m_fNumSecondsToLoopBack = 0.0f;
        fTimeToLoopBackTo = pEvent->m_fTriggerTime;
    } else {
        fTimeToLoopBackTo = m_fTriggerTime - m_fNumSecondsToLoopBack;
    }
    float fTriggerTime = m_fTriggerTime;
    float fLoopDuration = fTriggerTime - fTimeToLoopBackTo;
    if (fLoopDuration) {
        int iLoops = RoundToInt((pxCutscene->Timer - fTriggerTime) / fLoopDuration);
        fTriggerTime += iLoops * fLoopDuration;
        if (fTriggerTime + fLoopDuration <= pxCutscene->Timer)
            fTriggerTime += fLoopDuration;
    }
    for (int i = 0; i < pxCutscene->NumberOfEvents; i++) {
        Asura_Cutscene_Event *pEvent = pxCutscene->Events[i];
        if ((!m_pxTargetActor || pEvent->m_pxTargetActor == m_pxTargetActor) &&
            pEvent->m_fTriggerTime >= fTimeToLoopBackTo) {
            pEvent->m_bTriggered = false;
            pEvent->m_fNextTriggerTime = (fTriggerTime - fTimeToLoopBackTo) + pEvent->m_fNextTriggerTime;
        }
    }
}

Asura_Cutscene_Event_Attachment::Asura_Cutscene_Event_Attachment(int iType, Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(iType, pxCutscene)
{
    m_uAttachmentID = 0;
}

// Type 6 activates the attachment, type 11 restarts it, others deactivate it.
void Asura_Cutscene_Event_Attachment::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_pxTargetActor && m_pxTargetActor->IsHierarchyActor() && m_uAttachmentID) {
        Asura_Cutscene_Actor_Hierarchy *pxActor = (Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor;
        if (m_iType == 6) {
            pxActor->ActivateAttachment(m_uAttachmentID, true);
        } else if (m_iType == 11) {
            pxActor->ActivateAttachment(m_uAttachmentID, false);
            pxActor->ActivateAttachment(m_uAttachmentID, true);
        } else {
            pxActor->ActivateAttachment(m_uAttachmentID, false);
        }
    }
}

Asura_Cutscene_Event_AttachmentControl::Asura_Cutscene_Event_AttachmentControl(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(19, pxCutscene)
{
    m_uNumAttachments = 0;
    m_pxAttachments = 0;
}

Asura_Cutscene_Event_AttachmentControl::~Asura_Cutscene_Event_AttachmentControl()
{
    delete[] m_pxAttachments;
}

void Asura_Cutscene_Event_AttachmentControl::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_pxTargetActor && m_pxTargetActor->IsHierarchyActor()) {
        Asura_Cutscene_Actor_Hierarchy *pxActor = (Asura_Cutscene_Actor_Hierarchy *)m_pxTargetActor;
        for (unsigned int i = 0; i < m_uNumAttachments; i++) {
            switch (m_pxAttachments[i].m_uType) {
            case Asura_Cutscene_Event_AttachmentControl_Attachment::ACT_Activate:
                pxActor->ActivateAttachment(m_pxAttachments[i].m_uID, true);
                break;
            case Asura_Cutscene_Event_AttachmentControl_Attachment::ACT_Deactivate:
                pxActor->ActivateAttachment(m_pxAttachments[i].m_uID, false);
                break;
            case Asura_Cutscene_Event_AttachmentControl_Attachment::ACT_Restart:
                pxActor->ActivateAttachment(m_pxAttachments[i].m_uID, false);
                pxActor->ActivateAttachment(m_pxAttachments[i].m_uID, true);
                break;
            }
        }
    }
}

Asura_Cutscene_Event_NextScriptLine::Asura_Cutscene_Event_NextScriptLine(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(8, pxCutscene)
{
}

void Asura_Cutscene_Event_NextScriptLine::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
}

Asura_Cutscene_Event_Beam::Asura_Cutscene_Event_Beam(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(9, pxCutscene)
{
    m_xParam.m_xInitialPosition.Zero();
    m_xParam.m_xEndPosition.Zero();
    m_xParam.m_fDuration = 1.0f;
    m_xParam.m_xTemplate.fInitialRadius = 0.1f;
    m_xParam.m_xTemplate.fEndRadius = 0.1f;
    m_xParam.m_xTemplate.fNearSpeed = 0.0f;
    m_xParam.m_xTemplate.fFarSpeed = 0.0f;
    m_xParam.m_xTemplate.fDecayRate = 1.0f;
    m_xParam.m_xTemplate.uTileHashID = 0;
    int i;
    for (i = 0; i < 4; i++)
        m_xParam.m_xTemplate.xInitialNearColour.m_afChannels[i] = 1.0f;
    for (i = 0; i < 4; i++)
        m_xParam.m_xTemplate.xInitialFarColour.m_afChannels[i] = 1.0f;
    for (i = 0; i < 4; i++)
        m_xParam.m_xTemplate.xEndNearColour.m_afChannels[i] = 1.0f;
    for (i = 0; i < 4; i++)
        m_xParam.m_xTemplate.xEndFarColour.m_afChannels[i] = 1.0f;
    m_uBeamID = 0;
}

void Asura_Cutscene_Event_Beam::Finish()
{
    if (m_uBeamID) {
        Asura_Beam_System::DeallocateBeam(m_uBeamID);
        m_uBeamID = 0;
    }
}

// The beam decays over the event's duration.
void Asura_Cutscene_Event_Beam::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_xParam.m_fDuration) {
        m_xParam.m_xTemplate.fDecayRate = 1.0f / m_xParam.m_fDuration;
        m_xParam.m_xTemplate.iTileHandle =
            Asura_TiledTextureManagement::GetHandleOfTile(m_xParam.m_xTemplate.uTileHashID);
        Asura_Beam *pxBeam = Asura_Beam_System::CreateBeam(m_xParam.m_xInitialPosition, m_xParam.m_xEndPosition,
                                                           m_xParam.m_xTemplate);
        if (pxBeam)
            m_uBeamID = pxBeam->m_uID;
        m_fLastTimer = m_fTriggerTime;
        UpdateAfterTrigger(pxCutscene);
    }
}

void Asura_Cutscene_Event_Beam::UpdateAfterTrigger(Asura_Cutscene *pxCutscene)
{
    if (m_uBeamID) {
        if (m_fLastTimer >= m_fTriggerTime + m_xParam.m_fDuration)
            return;
        float fTime = pxCutscene->Timer - m_fLastTimer;
        m_fLastTimer = pxCutscene->Timer;
        Asura_Beam_System::SetTimesliceForBeam(m_uBeamID, fTime);
    }
}

Asura_Cutscene_Event_Fade::Asura_Cutscene_Event_Fade(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(10, pxCutscene)
{
    m_fRed = 0.0f;
    m_fGreen = m_fBlue = 0.0f;
    m_fDuration = 1.0f;
    m_uFlags = 1;
}

void Asura_Cutscene_Event_Fade::Finish()
{
    if (m_uFlags & 2)
        Asura_FullScreenSFX_System::CancelFade();
}

// Fades to (flag 1) or from the colour. When advancing to a time only the rest of the fade plays.
void Asura_Cutscene_Event_Fade::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    Asura_FullScreenSFX_System::FADE eFade;
    int iRed = RoundToInt(255.0f * m_fRed);
    int iGreen = RoundToInt(255.0f * m_fGreen);
    int iBlue = RoundToInt(255.0f * m_fBlue);
    unsigned int uColour = 0xff000000 | (iRed << 16) | (iGreen << 8) | iBlue;
    eFade = Asura_FullScreenSFX_System::FADE_FROM_COLOUR;
    if (m_uFlags & 1)
        eFade = Asura_FullScreenSFX_System::FADE_TO_COLOUR;
    float fDuration = m_fDuration;
    if (pxCutscene->m_bAdvancingToTime) {
        fDuration = m_fDuration - (pxCutscene->Timer - m_fTriggerTime);
        if (fDuration < 0.0f)
            fDuration = 0.0f;
    }
    if (pxCutscene->m_bAdvancingToTime && pxCutscene->m_bSkipMessagesAfterLoad && fDuration <= 0.0f)
        return;
    Asura_FullScreenSFX_System::CancelFade();
    Asura_FullScreenSFX_System::BeginFade(eFade, fDuration, uColour);
}

Asura_Cutscene_Event_DepthOfField::Asura_Cutscene_Event_DepthOfField(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(12, pxCutscene)
{
    m_fDistInFront = 0.0f;
    m_fDistBehind = 0.0f;
}

void Asura_Cutscene_Event_DepthOfField::Initialise()
{
    Asura_Cutscene_Event::Initialise();
    m_fPreCutscene_NearZ = Asura_DepthOfField_System::GetCurrentNearZ();
    m_fPreCutscene_FarZ = Asura_DepthOfField_System::GetCurrentFarZ();
    m_fPreCutscene_DistInFront = Asura_DepthOfField_System::GetFollowEntityDistInFront();
    m_fPreCutscene_DistBehind = Asura_DepthOfField_System::GetFollowEntityDistBehind();
    m_uPreCutscene_Guid = Asura_DepthOfField_System::GetFollowEntity();
}

// Restores the depth of field from before the cutscene.
void Asura_Cutscene_Event_DepthOfField::Finish()
{
    if (m_bTriggered) {
        Asura_DepthOfField_System::SetNearAndFarZ(m_fPreCutscene_NearZ, m_fPreCutscene_FarZ);
        Asura_DepthOfField_System::SetFollowEntity(m_uPreCutscene_Guid, m_fPreCutscene_DistInFront,
                                                   m_fPreCutscene_DistBehind);
    }
}

// Zero distances turn DOF off; with a target actor the distances follow it.
void Asura_Cutscene_Event_DepthOfField::Trigger(Asura_Cutscene *pxCutscene)
{
    if (Asura_ClientCutscene_Actor_Camera::Disable)
        return;
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_fDistInFront || m_fDistBehind) {
        if (m_pxTargetActor) {
            Asura_DepthOfField_System::SetFollowEntity(m_pxTargetActor->m_uGuid, m_fDistInFront, m_fDistBehind);
        } else {
            Asura_DepthOfField_System::Reset();
            Asura_DepthOfField_System::SetNearAndFarZ(m_fDistInFront, m_fDistBehind);
        }
    } else {
        Asura_DepthOfField_System::Reset();
    }
}

Asura_Cutscene_Event_Subtitle::Asura_Cutscene_Event_Subtitle(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(15, pxCutscene)
{
    m_uTextHash = 0;
    m_fDuration = 0.0f;
}

// Shows the subtitle until the next subtitle event, the cutscene's end or its own duration's end.
void Asura_Cutscene_Event_Subtitle::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    float fMaxEndTime = pxCutscene->CutsceneEndTime;
    for (int i = 0; i < pxCutscene->NumberOfEvents; i++) {
        if (pxCutscene->Events[i]->m_iType == 15 && pxCutscene->Events[i]->m_fTriggerTime > m_fTriggerTime) {
            fMaxEndTime = pxCutscene->Events[i]->m_fTriggerTime;
            break;
        }
    }
    if (m_fDuration) {
        float fEndTime = m_fDuration + m_fTriggerTime;
        fMaxEndTime = fMaxEndTime < fEndTime ? fMaxEndTime : fEndTime;
    }
    pxCutscene->SetSubtitle(m_uTextHash, fMaxEndTime);
}

Asura_Cutscene_Event_Sound::Asura_Cutscene_Event_Sound(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(16, pxCutscene)
{
}

Asura_Cutscene_Event_ChangeCamera::Asura_Cutscene_Event_ChangeCamera(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(17, pxCutscene)
{
}

void Asura_Cutscene_Event_ChangeCamera::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_pxTargetActor && m_pxTargetActor->IsCamera())
        m_pxCutscene->SetActiveCamera((Asura_Cutscene_Actor_Camera *)m_pxTargetActor);
}

Asura_Cutscene_Event_ChangeCameraTarget::Asura_Cutscene_Event_ChangeCameraTarget(Asura_Cutscene *pxCutscene)
    : Asura_Cutscene_Event(18, pxCutscene)
{
}

void Asura_Cutscene_Event_ChangeCameraTarget::Trigger(Asura_Cutscene *pxCutscene)
{
    Asura_Cutscene_Event::Trigger(pxCutscene);
    if (m_pxTargetActor && m_pxTargetActor->IsCamera())
        ((Asura_Cutscene_Actor_Camera *)m_pxTargetActor)->SetCameraTarget(m_xCameraTargetName.GetString());
}
