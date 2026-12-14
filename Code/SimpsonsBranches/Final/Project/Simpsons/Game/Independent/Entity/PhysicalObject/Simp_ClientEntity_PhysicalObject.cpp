// TSG client physical object, layered over the engine's client physical object (virtual base). In a 32-bucket
// hashed list by Guid, plus a second list while targetable. Messages: server client update, sound events at the
// object, PFX (attached to a marker, bone-relative to the anim, or one-shot at a marker / given pos / the object),
// dialogue events played as the object.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete
#include "Simp_ClientEntity_PhysicalObject.h"
#include "Simp_Player_Message.h"   // Simp_Message_PhysicalObject_ClientUpdate
#include "Simp_PhysicalObject_Message.h"   // the sound-event and PFX payloads
#include "Simp_Client.h"   // Simp_MsgData_PlayDialogueEvent
#include "Asura_Message.h"
#include "Asura_Physics_Object.h"
#include "Asura_Animation.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Sound_Event.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Axon_System.h"   // Axon_Project_System::IsEngagedInPlayerCombat
#include "Simp_Dialogue_Manager.h"
#include "Simp_Messages.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The engine's shared constants.
namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
    extern Asura_Matrix_3x3 IdentityMatrix3x3;
    extern Asura_Quat IdentityQuat;
}

// Both of this file's lists share one instantiation.
template <> inline Asura_Hashed_List<Simp_ClientEntity_PhysicalObject>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_PhysicalObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The lists key on Guid, read through the virtual bases.
template <> inline void Asura_Hashed_List<Simp_ClientEntity_PhysicalObject>::AddToList(
    Simp_ClientEntity_PhysicalObject *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject> *node = new Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject>;
    node->m_pxObject = object;
    node->m_pxNext = m_ppxHeadOfList[index];
    node->m_bDeleted = false;
    m_ppxHeadOfList[index] = node;
}

template <> inline void Asura_Hashed_List<Simp_ClientEntity_PhysicalObject>::RemoveFromList(
    Simp_ClientEntity_PhysicalObject *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject> *previous = 0;
    for (Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject> *node = m_ppxHeadOfList[index]; node;
         previous = node, node = node->m_pxNext) {
        if (node->m_pxObject == object) {
            if (m_uNumIterationsInProgress) {
                node->m_bDeleted = true;
            } else {
                if (previous)
                    previous->m_pxNext = node->m_pxNext;
                else
                    m_ppxHeadOfList[index] = node->m_pxNext;
                delete node;
            }
            return;
        }
    }
}

// Every client physical object, and the targetable ones. 32 buckets each.
Asura_Hashed_List<Simp_ClientEntity_PhysicalObject> Simp_ClientEntity_PhysicalObject::s_xList(5);
Asura_Hashed_List<Simp_ClientEntity_PhysicalObject> Simp_ClientEntity_PhysicalObject::s_xTargetList(5);

// Finds a targetable object by Guid, skipping destroyed objects and deleted nodes.
static inline Simp_ClientEntity_PhysicalObject *FindTargetableEntity(unsigned int guid)
{
    Simp_ClientEntity_PhysicalObject *pxObject;
    Asura_Hashed_Node<Simp_ClientEntity_PhysicalObject> *pxNode;
    if (guid == 999) return 0;
    for (pxNode = Simp_ClientEntity_PhysicalObject::s_xTargetList.m_ppxHeadOfList[
             guid & (Simp_ClientEntity_PhysicalObject::s_xTargetList.m_uHashSize - 1)];
         pxNode; pxNode = pxNode->m_pxNext) {
        pxObject = pxNode->m_pxObject;
        if (guid == pxObject->Guid && !pxObject->IsDestroyed() && !pxNode->m_bDeleted)
            return pxObject;
    }
    return 0;
}

// Clears the members and adds the object to the list.
Simp_ClientEntity_PhysicalObject::Simp_ClientEntity_PhysicalObject()
    : m_pxDynamicObject(0), m_iCollisionBoxIndex(-1), m_uResistance(0)
{
    s_xList.AddToList(this);
}

// Destroys the physics object and removes the object from both lists.
Simp_ClientEntity_PhysicalObject::~Simp_ClientEntity_PhysicalObject()
{
    if (m_pxDynamicObject)
    {
        Asura_Physics_Object::Destroy(m_pxDynamicObject);
        m_pxDynamicObject = 0;
    }

    s_xList.RemoveFromList(this);
    s_xTargetList.RemoveFromList(this);
}

// Handles the client update, sound event, PFX and dialogue event messages. Anything else goes to the engine's
// handler.
#pragma opt_propagation off
bool Simp_ClientEntity_PhysicalObject::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->GetMsgID()) {
    case ASURA_MSG_CLIENTUPDATE: {
        // Server update: extract the payload, then apply it.
        Simp_Message_PhysicalObject_ClientUpdate *pxData = (Simp_Message_PhysicalObject_ClientUpdate *)pxMsg->GetData();
        if (pxData)
        {
            pxData->Extract_PhysicalObject(this, pxMsg->GetSentTime());

            ProcessClientUpdate(pxData, pxMsg->GetSentTime(), true);
        }
        return true;
    }
    case SIMP_MSGID_PLAY_SOUND_EVENT: {
        // Plays the sound event at the object (the payload's position is ignored).
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(
            ((Simp_MsgData_PlaySoundEvent *)pxMsg->GetData())->m_uSoundEventHash);
        if (pxEvent)
        {
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
        return true;
    }
    case SIMP_MSGID_PLAY_PFX:
    case SIMP_MSGID_PLAY_PFX_WITH_ID: {
        // Plays a PFX: attached to a marker, bone-relative to the animation, or one-shot at a marker, the given position or
        // the object. The second message form carries the ID for the new attachment.
        int iID = 0;
        if (pxMsg->GetMsgID() == SIMP_MSGID_PLAY_PFX_WITH_ID)
            iID = ((Simp_MsgData_PlayPFXWithID *)pxMsg->GetData())->m_iID;
        Simp_MsgData_PlayPFX *pxData = (Simp_MsgData_PlayPFX *)pxMsg->GetData();
        Asura_Animation *pxAnimation = GetAnimationForPFXAttachments();

        if (pxData->m_uMarkerHash && pxData->m_bAttach && pxAnimation)
        {
            unsigned int uPFXID = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                                                  pxData->m_uPFXEffectHash, 0, 15);
            Asura_AnimationAttachment_PFX *pxAttachment = new Asura_AnimationAttachment_PFX(uPFXID, true);
            if (pxAttachment->LinkAttachment(pxAnimation, pxData->m_uMarkerHash, true))
                pxAttachment->SetID(iID);
        }
        else if (pxData->m_bAttach && pxAnimation)
        {
            unsigned int uPFXID = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3,
                                                                  pxData->m_uPFXEffectHash, 0, 527);
            Asura_AnimationAttachment_BoneRelativePFX *pxAttachment =
                new Asura_AnimationAttachment_BoneRelativePFX(uPFXID, true);
            pxAttachment->m_uStartOnFirstUpdate = true;
            pxAnimation->UpdateBoundingBox(*GetCurrentPosition(), *GetCurrentOrientation());
            if (pxAttachment->LinkAttachment_BoneRelative(pxAnimation, pxAnimation->m_xBSCentre - *GetCurrentPosition(),
                                                          Asura_Maths::IdentityQuat, 0, true))
                pxAttachment->SetID(iID);
        }
        else if (pxData->m_uMarkerHash && pxAnimation)
        {
            Asura_Vector_3 xPos;
            Asura_Matrix_3x3 xOri;

            if (pxAnimation->GetMarkerLocationFromHash(pxData->m_uMarkerHash, &xPos, &xOri, true, -1))
            {
                Asura_PFX_Entity_Effect::Create(xPos, xOri, pxData->m_uPFXEffectHash, 0, 15);
            }
        }
        else if (pxData->m_bUseDirection)
        {
            Asura_PFX_Entity_Effect::Create(pxData->m_bUsePosition ? pxData->m_xPosition
                                            : (pxAnimation ? pxAnimation->m_xBSCentre : *GetCurrentPosition()),
                                            pxData->m_xDirection, pxData->m_uPFXEffectHash, 0, 15);
        }
        else
        {
            Asura_PFX_Entity_Effect::Create(pxData->m_bUsePosition ? pxData->m_xPosition
                                            : (pxAnimation ? pxAnimation->m_xBSCentre : *GetCurrentPosition()),
                                            *GetCurrentOrientation(), pxData->m_uPFXEffectHash, 0, 15);
        }
        return true;
    }
    case SIMP_MSGID_PLAY_DIALOGUE_EVENT: {
        // Flag-1 events are skipped while the player is in combat. The event plays as this object.
        Simp_MsgData_PlayDialogueEvent *pxData = (Simp_MsgData_PlayDialogueEvent *)pxMsg->GetData();
        if ((pxData->m_uFlags & 1) == 1 && Axon_Project_System::IsEngagedInPlayerCombat())
            return true;
        Simp_Dialogue_Manager::PlayDialogueEvent(pxData->m_uDialogueEventHash, Guid, false, false);
        return true;
    }
    }

    return Asura_ClientEntity_PhysicalObject::HandleMessage(pxMsg);
}
#pragma opt_propagation reset

// Forwards to the engine's line-of-sight test.
bool Simp_ClientEntity_PhysicalObject::LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput)
{
    return Asura_ClientEntity_PhysicalObject::LOSTest(pxInput, pxOutput);
}

// Adds the object to the target list, or removes it.
void Simp_ClientEntity_PhysicalObject::SetTargetable(bool bTargetable)
{
    if (bTargetable)
    {
        if (!FindTargetableEntity(Guid))
        {
            s_xTargetList.AddToList(this);
        }
    }
    else
    {
        s_xTargetList.RemoveFromList(this);
    }
}

// The animation PFX attach to (the shape instance's).
Asura_Animation *Simp_ClientEntity_PhysicalObject::GetAnimationForPFXAttachments()
{
    return m_xShapeInstance.m_pxAnimation;
}
