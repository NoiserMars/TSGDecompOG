// Cutscene attachments: creation by type, switching on / off, and keeping what they carry at the actor's marker
// (hierarchy, shape, another actor, client entity, corona or particle effect).
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Cutscene_Attachment.h"
#include "Asura_Animation.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Hash.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_Corona_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_CombinedList.h"
#include "Asura_ClientEntity_AdvancedLight.h"
#include "Asura_ClientEntity_PFX_Effect.h"
#include "Asura_ClientEntity_SoundController.h"
#include "Asura_Guid.h"
#include "Asura_Entity_Classification.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Makes an attachment of the given type (project types first).
Asura_Cutscene_Attachment *Asura_Cutscene_Attachment::AllocateAttachment(Asura_Cutscene_Actor_Hierarchy *pxActor,
                                                                         int iType)
{
    Asura_Cutscene_Attachment *pxAttachment = Project_AllocateAttachment(pxActor, iType);
    if (pxAttachment)
        return pxAttachment;
    switch (iType) {
    case AsuraCutsceneAttachment_Hierarchy:
        return new Asura_Cutscene_Attachment_Hierarchy(pxActor);
    case AsuraCutsceneAttachment_Shape:
        return new Asura_Cutscene_Attachment_Shape(pxActor);
    case AsuraCutsceneAttachment_Actor:
        return new Asura_Cutscene_Attachment_Actor(pxActor);
    case AsuraCutsceneAttachment_Entity:
        return new Asura_Cutscene_Attachment_Entity(pxActor);
    case AsuraCutsceneAttachment_Corona:
        return new Asura_Cutscene_Attachment_Corona(pxActor);
    case AsuraCutsceneAttachment_PFX:
        return new Asura_Cutscene_Attachment_PFX(pxActor);
    }
    return 0;
}

Asura_Cutscene_Attachment::~Asura_Cutscene_Attachment()
{
}

// An attachment flagged to start active is switched on when the cutscene starts.
void Asura_Cutscene_Attachment::Initialise()
{
    if (m_uFlags & 1)
        Activate(true);
}

void Asura_Cutscene_Attachment::Finish()
{
    Activate(false);
}

void Asura_Cutscene_Attachment::Activate(bool bActive)
{
    if (m_bActive != bActive) {
        m_bActive = bActive;
        HandleActiveStatusChange();
    }
    m_pxActor->GetAnimation();
}

Asura_Cutscene_Attachment_Hierarchy::~Asura_Cutscene_Attachment_Hierarchy()
{
}

// Builds the model from the cutscene's skin and anim names and starts its animation.
void Asura_Cutscene_Attachment_Hierarchy::Initialise()
{
    Asura_Cutscene *pxCutscene = m_pxActor->Cutscene;
    if (!pxCutscene->PlaysOnServer && m_iSkinID != -1) {
        const Asura_String &xSkinName = pxCutscene->SkinNames.GetName(m_iSkinID);
        if (xSkinName.LengthInCharacters && m_iAnimID != -1) {
            const Asura_String &xAnimName = pxCutscene->AnimationNames.GetName(m_iAnimID);
            if (xAnimName.LengthInCharacters) {
                if (!m_pxAnimation)
                    m_pxAnimation = new Asura_Animation(xSkinName.GetString());
                else
                    m_pxAnimation->SetSkin(xSkinName.GetString());
                m_pxAnimation->m_xPrimaryWrapper.StartAnim2(Asura_GetHashID(xAnimName.GetString()), 1, 0.2f, 0.0f);
            }
        }
    }
    Asura_Cutscene_Attachment::Initialise();
}

void Asura_Cutscene_Attachment_Hierarchy::Finish()
{
    Asura_Cutscene_Attachment::Finish();
    delete m_pxAnimation;
    m_pxAnimation = 0;
}

// While active, links the model to the actor's marker.
void Asura_Cutscene_Attachment_Hierarchy::HandleActiveStatusChange()
{
    if (m_xMarkerName.IsNull())
        return;
    if (IsPlayingOnServer())
        return;
    Asura_Animation *pxParentAnimation = m_pxActor->GetAnimation();
    if (pxParentAnimation && m_pxAnimation) {
        if (m_bActive)
            pxParentAnimation->LinkAnimation(m_pxAnimation, m_xMarkerName.GetString(), false, 0);
        else
            pxParentAnimation->UnlinkAnimation(m_pxAnimation);
    }
}

// Returns the attachment's skin and anim names to the cutscene.
void Asura_Cutscene_Attachment_Hierarchy::PreDestructionCleanup()
{
    Asura_Cutscene *pxCutscene = m_pxActor->Cutscene;
    if (m_iAnimID != -1) {
        pxCutscene->AnimationNames.RemoveName(m_iAnimID);
        pxCutscene->AnimationFileNames.RemoveName(m_iAnimID);
        m_iAnimID = -1;
    }
    if (m_iSkinID != -1) {
        pxCutscene->SkinNames.RemoveName(m_iSkinID);
        pxCutscene->SkinFileNames.RemoveName(m_iSkinID);
        m_iSkinID = -1;
    }
}

void Asura_Cutscene_Attachment_Hierarchy::InvalidateBonesUpdateFrameStamp()
{
    Asura_Animation *pxAnimation = m_pxAnimation;
    if (pxAnimation) {
        pxAnimation->m_uFrameOfLastBoneUpdate = 0xFFFFFFFF;
        pxAnimation->m_uFrameOfLastBoundingBoxUpdate = 0xFFFFFFFF;
    }
}

Asura_Cutscene_Attachment_Shape::~Asura_Cutscene_Attachment_Shape()
{
}

// Sets the shape again so it's made fresh for the cutscene.
void Asura_Cutscene_Attachment_Shape::Initialise()
{
    unsigned int uShapeHashID = m_xShapeInstance.m_uShapeHashID;
    m_xShapeInstance.SetShape(0);
    m_xShapeInstance.SetShape(uShapeHashID);
    Asura_Cutscene_Attachment::Initialise();
}

// Draws the shape at the marker; ignores module linking if the cutscene does.
void Asura_Cutscene_Attachment_Shape::Render()
{
    if (!m_bActive)
        return;
    Asura_Vector_3 xPos;
    Asura_Matrix_3x3 xMat;
    if (GetPosition(xPos, xMat)) {
        Asura_Cutscene *pxCutscene = m_pxActor->Cutscene;
        if (pxCutscene && (pxCutscene->m_iCutsceneFlags & 0x10))
            m_xShapeInstance.m_uFlags |= 0x40;
        else
            m_xShapeInstance.m_uFlags &= ~0x40;
        m_xShapeInstance.SetNewPosAndOri(xPos, xMat);
        m_xShapeInstance.Render(0);
    }
}

void Asura_Cutscene_Attachment_Shape::RenderShadow()
{
    if (m_bActive)
        m_xShapeInstance.RenderShadow(0);
}

void Asura_Cutscene_Attachment_Shape::HandleActiveStatusChange()
{
}

// Finds the attached actor by name.
void Asura_Cutscene_Attachment_Actor::Initialise()
{
    m_pxAttachedActor = 0;
    Asura_Cutscene *pxCutscene = GetCutscene();
    for (int i = 0; i < pxCutscene->NumberOfActors; i++) {
        if (!m_xAttachedActorName.Compare(pxCutscene->Actors[i]->ActorName, true)) {
            m_pxAttachedActor = pxCutscene->Actors[i];
            break;
        }
    }
    Asura_Cutscene_Attachment::Initialise();
}

// While active, the attached actor is drawn only through the attachment.
void Asura_Cutscene_Attachment_Actor::HandleActiveStatusChange()
{
    if (m_pxAttachedActor && !IsPlayingOnServer()) {
        if (m_bActive && m_pxAttachedActor->m_bAttached)
            m_bActive = false;
        m_pxAttachedActor->m_bAttached = m_bActive;
    }
}

// Moves the attached actor to the marker.
void Asura_Cutscene_Attachment_Actor::Update(float fFrameTime)
{
    if (m_bActive && m_pxAttachedActor) {
        Asura_Vector_3 xPos;
        Asura_Matrix_3x3 xMat;
        if (GetPosition(xPos, xMat)) {
            m_pxAttachedActor->Position = xPos;
            m_pxAttachedActor->Orientation = xMat;
        }
    }
}

void Asura_Cutscene_Attachment_Actor::Render()
{
    if (m_bActive && m_pxAttachedActor) {
        m_pxAttachedActor->m_bAttached = false;
        m_pxAttachedActor->Render();
        m_pxAttachedActor->m_bAttached = true;
    }
}

void Asura_Cutscene_Attachment_Actor::RenderShadow()
{
    if (!m_bActive || !m_pxAttachedActor)
        return;
    m_pxAttachedActor->m_bAttached = false;
    m_pxAttachedActor->RenderShadow();
    m_pxAttachedActor->m_bAttached = true;
}

// Swaps the entity with the attachment and places it at the marker.
void Asura_Cutscene_Attachment_Entity::HandleActiveStatusChange()
{
    if (m_uEntityGUID == ASURA_GUID_UNREGISTERED)
        return;
    Asura_Cutscene *pxCutscene = m_pxActor->Cutscene;
    if (pxCutscene->PlaysOnServer)
        return;
    ActivateEntity(m_uEntityGUID, m_usEntityClassification, m_bActive, (pxCutscene->m_iCutsceneFlags & 0x10) != 0);
    if (m_bActive) {
        m_bHasUpdated = false;
        UpdatePosition();
    }
}

// Finds the entity's classification; lights get marked as cutscene-controlled.
void Asura_Cutscene_Attachment_Entity::Initialise()
{
    Asura_Entity_Client *pxEntity = Asura_Entity_Client::FindObject(m_uEntityGUID, false);
    if (!pxEntity) {
        m_usEntityClassification = 0;
        return;
    }
    m_usEntityClassification = pxEntity->GetClassification();
    if (m_usEntityClassification == AsuraEntityClass_AdvancedLight)
        Asura_ClientEntity_AdvancedLight::FindEntity(m_uEntityGUID)->SetCutsceneControlled(true);
    Asura_Cutscene_Attachment::Initialise();
}

void Asura_Cutscene_Attachment_Entity::Finish()
{
    if (m_usEntityClassification == AsuraEntityClass_AdvancedLight) {
        Asura_ClientEntity_AdvancedLight *pxLight = Asura_ClientEntity_AdvancedLight::FindEntity(m_uEntityGUID);
        if (pxLight)
            pxLight->SetCutsceneControlled(false);
    }
    Asura_Cutscene_Attachment::Finish();
}

void Asura_Cutscene_Attachment_Entity::Render()
{
    UpdatePosition();
}

// Moves the entity to the marker once it has moved far enough.
void Asura_Cutscene_Attachment_Entity::UpdatePosition()
{
    if (!m_bActive || m_uEntityGUID == ASURA_GUID_UNREGISTERED)
        return;
    Asura_Vector_3 xPos;
    Asura_Matrix_3x3 xOri;
    if (!GetPosition(xPos, xOri))
        return;
    Asura_Vector_3 xVelocity;
    xVelocity.x = xVelocity.y = xVelocity.z = 0.0f;
    if (m_bHasUpdated) {
        float fTime = Asura_Timers::GetGameTimeSlice();
        if (fTime >= 0.0001f) {
            xVelocity = xPos - m_xLastPosition;
            xVelocity *= 1.0f / fTime;
        }
    }
    if (!m_bHasUpdated || !xPos.ApproximatelyEquals(m_xLastPosition, 0.000001f))
        MoveEntity(m_uEntityGUID, m_usEntityClassification, xPos, xOri, &xVelocity, !m_bHasUpdated);
    m_xLastPosition = xPos;
    m_bHasUpdated = true;
}

inline bool Asura_Cutscene_Attachment_Entity::MoveEntity(unsigned int uGuid, unsigned short usClassification,
                                                         const Asura_Vector_3 &xPosition,
                                                         const Asura_Matrix_3x3 &xOrientation,
                                                         const Asura_Vector_3 *pxVelocity, bool bTeleport)
{
    switch (usClassification) {
    case AsuraEntityClass_SoundController:
        Asura_ClientEntity_SoundController::FindEntity(uGuid)->SetPosition(xPosition);
        break;
    case AsuraEntityClass_PFX_Effect: {
        Asura_ClientEntity_PFX_Effect *pxEffect = Asura_ClientEntity_PFX_Effect::FindEntity(uGuid);
        if (pxEffect)
            pxEffect->SetPositionAndOrientation(xPosition, xOrientation, bTeleport);
        break;
    }
    case AsuraEntityClass_AdvancedLight: {
        Asura_ClientEntity_AdvancedLight *pxLight = Asura_ClientEntity_AdvancedLight::FindEntity(uGuid);
        if (pxLight)
            pxLight->SetPositionAndOrientation(xPosition, xOrientation);
        break;
    }
    }
    return true;
}

// Switches a light, particle effect or sound entity on or off.
void Asura_Cutscene_Attachment_Entity::ActivateEntity(unsigned int uGUID, unsigned short usClassification,
                                                      bool bActivate, bool bIgnoreModuleLinking)
{
    switch (usClassification) {
    case AsuraEntityClass_SoundController: {
        Asura_ClientEntity_SoundController *pxSound = Asura_ClientEntity_SoundController::FindEntity(uGUID);
        if (pxSound)
            pxSound->Activate(bActivate);
        break;
    }
    case AsuraEntityClass_PFX_Effect: {
        Asura_ClientEntity_PFX_Effect *pxEffect = Asura_ClientEntity_PFX_Effect::FindEntity(uGUID);
        if (pxEffect) {
            pxEffect->Activate(bActivate);
            if (bIgnoreModuleLinking)
                pxEffect->SetIgnoreModuleLinking(bIgnoreModuleLinking);
        }
        break;
    }
    case AsuraEntityClass_AdvancedLight: {
        Asura_ClientEntity_AdvancedLight *pxLight = Asura_ClientEntity_AdvancedLight::FindEntity(uGUID);
        if (pxLight)
            pxLight->ClientSideActivate(bActivate);
        break;
    }
    }
}

// Makes the corona and links it to the marker while active; destroyed when switched off.
void Asura_Cutscene_Attachment_Corona::HandleActiveStatusChange()
{
    if (m_bActive) {
        int iHandle;
        Asura_Animation *pxParentAnimation = m_pxActor->GetAnimation();
        if (pxParentAnimation && m_iTextureID != -1) {
            iHandle = Asura_Corona_System::s_xHandler.CreateCorona();
            if (iHandle != -1) {
                Asura_Corona_System::s_xHandler.SetRadius(iHandle, m_fSize);
                Asura_Corona_System::s_xHandler.SetTextureIndex(iHandle, m_iTextureID);
                Asura_Corona_System::s_xHandler.SetColour(iHandle, m_fRed, m_fGreen, m_fBlue);
                Asura_Corona_System::s_xHandler.SetFlag_OnlyDrawIfPositionSetPerFrame(iHandle, true);
                Asura_Corona_System::s_xHandler.SetFlag_UseDirectionEffect(iHandle, m_uCoronaFlags & 1);
                Asura_Corona_System::s_xHandler.SetFlag_DontFadeWithDistance(iHandle, true);
                m_pxAnimationAttachment = new Asura_AnimationAttachment_Corona(iHandle, true);
                m_pxAnimationAttachment->LinkAttachment(pxParentAnimation, m_xMarkerName.GetString(), false);
            }
        }
    } else if (m_pxAnimationAttachment) {
        m_pxAnimationAttachment->UnlinkAttachment();
        Asura_Corona_System::s_xHandler.DestroyCorona(m_pxAnimationAttachment->GetCoronaHandle());
        delete m_pxAnimationAttachment;
        m_pxAnimationAttachment = 0;
    }
}

// Stops the effect at the end of the cutscene.
void Asura_Cutscene_Attachment_PFX::Finish()
{
    if (m_iEffectID) {
        Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
        if (pxEffect)
            pxEffect->Stop(true);
        m_iEffectID = 0;
    }
    Asura_Cutscene_Attachment::Finish();
}

// Switched on: starts the effect at the marker. Switched off: lets it die out.
void Asura_Cutscene_Attachment_PFX::HandleActiveStatusChange()
{
    if (m_bActive) {
        if (m_iEffectID) {
            Asura_PFX_Entity_Effect *pxEffect =
                (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
            if (pxEffect)
                pxEffect->Stop(true);
            m_iEffectID = 0;
        }
        if (m_uEffectTemplateHash) {
            m_iEffectID = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                                          m_uEffectTemplateHash, 0, 15);
            Asura_PFX_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
            if (pxEffect) {
                bool bIgnoreModuleLinking = (m_pxActor->Cutscene->m_iCutsceneFlags >> 4) & 1;
                if (bIgnoreModuleLinking)
                    pxEffect->SetIgnoreModuleLinking(bIgnoreModuleLinking);
            }
            m_bHasUpdatedPosition = false;
            UpdatePosition();
        }
    } else if (m_iEffectID) {
        Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
        if (pxEffect)
            pxEffect->Stop(false);
    }
}

void Asura_Cutscene_Attachment_PFX::Update(float fFrameTime)
{
    UpdatePosition();
}

// Moves the effect to the marker (teleports it the first time).
inline void Asura_Cutscene_Attachment_PFX::UpdatePosition()
{
    if (!m_bActive || !m_iEffectID)
        return;
    Asura_PFX_Entity_Effect *pxEffect = (Asura_PFX_Entity_Effect *)Asura_PFX_System::s_xHandler.GetEffect(m_iEffectID);
    if (!pxEffect)
        return;
    Asura_Vector_3 xPos;
    Asura_Matrix_3x3 xMat;
    if (GetPosition(xPos, xMat)) {
        pxEffect->SetPosition(xPos, xMat, !m_bHasUpdatedPosition);
        m_bHasUpdatedPosition = true;
    }
}
