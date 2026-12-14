// Client physical object. Shape or animated skin driven by the server's chunk record and client updates (health,
// shape / skin / animation, render flags, position); linked to a parent's animation by an attachment. The third
// LinkToParent builds a sticky attachment, and UnlinkFromParent also moves the shape instance. The dtor unlinks with
// a time of 1e30, which always wins.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_PhysicalObject.h"
#include "Asura_Teleport_Messages.h"
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_HashedList.h"
#include "Asura_Shape.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Shape_System.h"
#include "Asura_Animation.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_RoundToInt.h"
#include "Simp_Player_Message.h"
#include "MSL_math.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_PhysicalObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_PhysicalObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_PhysicalObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The physical-object list has 32 buckets.
Asura_Hashed_List<Asura_ClientEntity_PhysicalObject> Asura_ClientEntity_PhysicalObject::s_xList(5);


// True when the shape is flagged never to render (flag bit 2; Asura_Shape_Instance::Render returns on it too).
inline bool Asura_Shape_Instance::ShouldNeverBeRendered() const
{
    return m_pxTheShape && (m_pxTheShape->m_uFlags & 4);
}

inline void Asura_ClientEntity_PhysicalObject::InitialiseHealth(float fHealth)
{
    m_fHealth = fHealth;
}

inline void Asura_ClientEntity_PhysicalObject::UpdateHealth(float fHealth, float fServerTime)
{
    if (fServerTime < m_fLastHealthServerTimestamp)
        return;
    float fOldHealth = m_fHealth;
    m_fLastHealthServerTimestamp = fServerTime;
    if (fOldHealth != fHealth) {
        if (fOldHealth > 0.0f && fHealth <= 0.0f) {
            MakeDead();
            fHealth = 0.0f;
        } else {
            HealthChanged(fHealth);
        }
        m_fHealth = fHealth;
    }
}

inline void Asura_ClientEntity_PhysicalObject::SetSkinAndAnimID(unsigned int uSkinID, unsigned int uAnimID, int iAnimFlags,
                                                                float fInitialAnimTime, float fServerTime)
{
    if (fServerTime < m_fLastShapeIDServerTimestamp)
        return;
    m_fLastShapeIDServerTimestamp = fServerTime;
    m_xShapeInstance.SetSkinAndAnimID(uSkinID, uAnimID, iAnimFlags, fInitialAnimTime);
}

inline void Asura_ClientEntity_PhysicalObject::UpdateVisibilityWhileAttached()
{
    if (m_pxParentAttachment) {
        unsigned int uFlags = m_pxParentAttachment->GetRenderFlagsToAdd();
        m_pxParentAttachment->SetRenderFlagsToAdd(m_ucInvisibleFlags ? uFlags | 0x2000000 : uFlags & ~0x2000000);
    }
}

Asura_ClientEntity_PhysicalObject::Asura_ClientEntity_PhysicalObject()
    : m_fHealth(0.0f), m_fLastHealthServerTimestamp(0.0f), m_fLastShapeIDServerTimestamp(0.0f), m_uParentGuid(ASURA_GUID_UNREGISTERED),
      m_pxParentAttachment(0), m_fParentLinkServerTime(0.0f)
{
    m_bStaticDoneUpdate = false;
    m_bAnimChanged = false;
    m_bClientControlsShapeSkinAndAnim = false;
    m_bIgnoreForLOS = false;
    m_bAttachedWithPhysics = false;
    s_xList.AddToList(this);
}

Asura_ClientEntity_PhysicalObject::~Asura_ClientEntity_PhysicalObject()
{
    if (m_uParentGuid != ASURA_GUID_UNREGISTERED) {
        if (FindEntityIncludingDestroyed(m_uParentGuid))
            UnlinkFromParent(1.0e30f);
    }
    s_xList.RemoveFromList(this);
}

void Asura_ClientEntity_PhysicalObject::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    int iVersion;
    iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion == 16) {
        Asura_ServerEntity_PhysicalObject::ChunkData xData;
        xData = *(const Asura_ServerEntity_PhysicalObject::ChunkData *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_ServerEntity_PhysicalObject::ChunkData);
        InitialiseHealth(xData.m_fHealth);
        const Asura_ServerEntity_PhysicalObject::ChunkData &xConstData = xData;
        if (xData.m_uSkinID)
            m_xShapeInstance.SetSkinAndAnimID(xConstData.m_uSkinID, xConstData.m_uAnimID, xConstData.m_iAnimFlags, 0.0f);
        else
            m_xShapeInstance.SetShape(xData.m_uFileID);
        ProcessNewPositionAndOrientationData(xData.m_xPosition, xData.m_xOrientation, 0.01f);
    }
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation)
        pxAnimation->ParentEntityGuid = GetGuid();
}

bool Asura_ClientEntity_PhysicalObject::HandleMessage(const Asura_Message *pxMessage)
{
    Asura_Animation *pxAnimation;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_DESTRUCT:
            SetAsDestroyed();
            return true;
        case ASURA_MSG_CHANGE_ANIMATION: {
            const Asura_Message_PhysicalObject_ChangeAnimation *pxData =
                (const Asura_Message_PhysicalObject_ChangeAnimation *)pxMessage->m_pData;
            if (pxData->m_iFlags & 0x40000000) {
                int iFlags = pxData->m_iFlags;
                float fEndTime;
                if (iFlags & 0x80000000) {
                    fEndTime = pxData->m_fEndTime;
                    iFlags &= ~1;
                } else {
                    fEndTime = (iFlags & 4) ? 0.0f : 1.0f;
                }
                m_xShapeInstance.ChangeAnimation(pxData->m_uAnimID, iFlags, pxData->m_fTweenDuration,
                                                 pxData->m_fStartTime, fEndTime);
            } else if (pxData->m_iFlags & 0x80000000) {
                pxAnimation = m_xShapeInstance.m_pxAnimation;
                if (pxAnimation && pxData->m_uAnimID == pxAnimation->m_xPrimaryWrapper.GetPrimaryAnimHashID()) {
                    pxAnimation->m_xPrimaryWrapper.SetEndTime(pxData->m_fEndTime, 0);
                } else {
                    float fStart = (pxData->m_iFlags & 4) ? 1.0f : 0.0f;
                    m_xShapeInstance.ChangeAnimation(pxData->m_uAnimID, pxData->m_iFlags & ~1,
                                                     pxData->m_fTweenDuration, fStart, pxData->m_fEndTime);
                }
            } else {
                m_xShapeInstance.ChangeAnimation(pxData->m_uAnimID, pxData->m_iFlags, pxData->m_fTweenDuration);
            }
            m_bAnimChanged = true;
            return true;
        }
        case ASURA_MSG_TEXTUREANIMATION: {
            const Asura_Message_TextureAnimation *pxData = (const Asura_Message_TextureAnimation *)pxMessage->m_pData;
            if (m_xShapeInstance.m_pxAnimation) {
                if (pxData->m_bChangeSequence)
                    m_xShapeInstance.SetTextureAnimSequence(pxData->m_uSequence);
                if (pxData->m_bChangeSpeed)
                    m_xShapeInstance.SetTextureAnimSpeed(pxData->m_fSpeed);
            }
            return true;
        }
        case ASURA_MSG_HIDE:
            SetInvisibleByPhysicalFlag(true);
            return true;
        case ASURA_MSG_UNHIDE:
            SetInvisibleByPhysicalFlag(false);
            return true;
        case ASURA_MSG_HIDEFORCUTSCENE:
            SetInvisibleByCutscene(*(const unsigned char *)pxMessage->m_pData != 0);
            return true;
        case ASURA_MSG_LINK_TO_PARENT: {
            const Asura_Message_PhysicalObject_LinkToParent *pxData =
                (const Asura_Message_PhysicalObject_LinkToParent *)pxMessage->m_pData;
            LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), pxMessage->GetSentTime(), false);
            return true;
        }
        case ASURA_MSG_LINK_TO_PARENT_WITH_PHYSICS: {
            const Asura_Message_PhysicalObject_LinkToParent *pxData =
                (const Asura_Message_PhysicalObject_LinkToParent *)pxMessage->m_pData;
            LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), pxMessage->GetSentTime(), true);
            return true;
        }
        case ASURA_MSG_LINK_TO_PARENT_BONE_RELATIVE: {
            const Asura_Message_PhysicalObject_LinkToParentBoneRelative *pxData =
                (const Asura_Message_PhysicalObject_LinkToParentBoneRelative *)pxMessage->m_pData;
            LinkToParent(pxData->GetParentGuid(), pxData->GetPosition(), pxData->GetOrientation(), pxData->GetBoneID(),
                         pxMessage->GetSentTime());
            return true;
        }
        case ASURA_MSG_LINK_TO_PARENT_STICKY: {
            const Asura_Message_PhysicalObject_LinkToParentSticky *pxData =
                (const Asura_Message_PhysicalObject_LinkToParentSticky *)pxMessage->m_pData;
            LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), pxData->GetBoneID(), pxData->GetPosition(),
                         pxMessage->GetSentTime());
            return true;
        }
        case ASURA_MSG_UNLINK_FROM_PARENT:
            UnlinkFromParent(pxMessage->GetSentTime());
            return true;
        case ASURA_MSGID_TELEPORT: {
            const Asura_Message_Teleport *pxData = (const Asura_Message_Teleport *)pxMessage->m_pData;
            if (pxData) {
                Asura_Vector_3 xPosition;
                pxData->GetPosition(xPosition);
                Asura_Matrix_3x3 xOrientation;
                pxData->GetOrientation(xOrientation);
                TeleportTo(xPosition, xOrientation);
            }
            return true;
        }
        }
    }
    return Asura_Entity::HandleMessage(pxMessage);
}

void Asura_ClientEntity_PhysicalObject::ProcessClientUpdate(const Asura_Message_PhysicalObject_ClientUpdate *pxData,
                                                            float fServerTime, bool bProcessPosAndOri)
{
    UpdateHealth(pxData->m_fHealth, fServerTime);
    if (!m_bClientControlsShapeSkinAndAnim) {
        if (pxData->m_uPhysicalObjectFlags & 0x10) {
            SetShapeID(0, fServerTime);
        } else if (pxData->m_uPhysicalObjectFlags & 0x80) {
            SetShapeID(0, fServerTime);
        } else if (pxData->m_uAnimID || (pxData->m_uPhysicalObjectFlags & 0x400)) {
            SetSkinAndAnimID(pxData->m_uShapeFileID, pxData->m_uAnimID, pxData->m_iAnimFlags, pxData->m_fAnimTimer,
                             fServerTime);
            if (pxData->m_iAnimFlags & 0x80000000) {
                Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
                if (pxAnimation) {
                    float fEndTime = pxAnimation->m_xPrimaryWrapper.GetEndTime(0);
                    float fDiff = pxData->m_fAnimEndTime - fEndTime;
                    if (pxAnimation->m_xPrimaryWrapper.GetLooped(0) ||
                        Asura_Maths::Abs(fDiff - (float)RoundToInt(fDiff)) > 0.001f)
                        pxAnimation->m_xPrimaryWrapper.SetEndTime(pxData->m_fAnimEndTime, 0);
                }
            }
            Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
            if (pxAnimation)
                pxAnimation->ParentEntityGuid = GetGuid();
        } else {
            SetShapeID(pxData->m_uShapeFileID, fServerTime);
        }
        if (pxData->m_uPhysicalObjectFlags & 1)
            m_xShapeInstance.m_uFlags |= 2;
        else
            m_xShapeInstance.m_uFlags &= ~2;
        if (pxData->m_uPhysicalObjectFlags & 0x20)
            m_xShapeInstance.m_uFlags |= 0x40;
        else
            m_xShapeInstance.m_uFlags &= ~0x40;
        if (pxData->m_uPhysicalObjectFlags & 0x100)
            m_xShapeInstance.m_uFlags |= 0x80;
        else
            m_xShapeInstance.m_uFlags &= ~0x80;
        if (pxData->m_uPhysicalObjectFlags & 0x800)
            m_xShapeInstance.m_uFlags |= 0x200;
        else
            m_xShapeInstance.m_uFlags &= ~0x200;
    }
    m_bIgnoreForLOS = (pxData->m_uPhysicalObjectFlags & 0x1000) != 0;
    if (m_bIsEntityCurrentlyMoving) {
        Asura_Matrix_3x3 xMat;
        pxData->m_xOrientation.ToMatrix(xMat);
        m_xShapeInstance.SetNewPosAndOri(pxData->m_xPosition, xMat);
    }
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
        if (pxData->m_uPhysicalObjectFlags & 2) {
            if (!m_bStaticDoneUpdate || m_bAnimChanged) {
                ProcessNewPositionAndOrientationData(pxData->m_xPosition, pxData->m_xOrientation, fServerTime);
                Asura_Matrix_3x3 xOri;
                pxData->m_xOrientation.ToMatrix(xOri);
                if (m_xShapeInstance.m_pxTheShape || m_xShapeInstance.m_pxAnimation) {
                    m_xShapeInstance.SetNewPosAndOri(pxData->m_xPosition, xOri);
                    if (m_xShapeInstance.m_pxTheShape)
                        m_xShapeInstance.CalculateModuleList();
                }
                m_bStaticDoneUpdate = true;
                m_bAnimChanged = false;
            } else {
                m_bIsEntityCurrentlyMoving = false;
            }
        } else if (bProcessPosAndOri) {
            ProcessNewPositionAndOrientationData(pxData->m_xPosition, pxData->m_xOrientation, fServerTime);
        }
    }
    SetInvisibleByPhysicalFlag((pxData->m_uPhysicalObjectFlags & 0x40) != 0);
    if (m_xShapeInstance.m_pxAnimation) {
        m_xShapeInstance.SetTextureAnimSpeed((float)pxData->m_sTextureAnimSpeed / 100.0f);
        m_xShapeInstance.SetTextureAnimSequence(pxData->m_ucTextureAnimSequence);
    }
    if (fServerTime > m_fParentLinkServerTime) {
        if (m_uParentGuid != pxData->m_uParentGuid) {
            if (pxData->m_uParentGuid == ASURA_GUID_UNREGISTERED)
                UnlinkFromParent(fServerTime);
            else
                LinkToParent(pxData->m_uParentGuid, pxData->m_uParentMarkerHashID, fServerTime,
                             (pxData->m_uPhysicalObjectFlags & 0x4000) != 0);
        }
    }
}

void Asura_ClientEntity_PhysicalObject::MakeDead()
{
    unsigned int uShapeOrSkinHashID = m_xShapeInstance.GetShapeOrSkinHashID();
    if (uShapeOrSkinHashID)
        Asura_ShapeSound_System::s_xHandler.PlayDestroyedSound(uShapeOrSkinHashID, *GetCurrentPosition());
}

void Asura_ClientEntity_PhysicalObject::SetEntityCurrentlyMoving(bool bMoving)
{
    if (m_xShapeInstance.IsShape()) {
        if (m_bIsEntityCurrentlyMoving)
            m_xShapeInstance.CalculateModuleList();
        else
            m_xShapeInstance.InvalidateModuleList();
    }
    m_bIsEntityCurrentlyMoving = bMoving;
}

void Asura_ClientEntity_PhysicalObject::Render()
{
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
        if (!m_ucInvisibleFlags && !m_xShapeInstance.ShouldNeverBeRendered())
            m_xShapeInstance.Render(0);
    } else {
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        Asura_Matrix_3x3 xOrientation;
        pxAnimation->m_xOrient.ToMatrix(xOrientation);
        TeleportTo(pxAnimation->m_xPosition, xOrientation);
    }
}

void Asura_ClientEntity_PhysicalObject::RenderShadow()
{
    if (m_uParentGuid != ASURA_GUID_UNREGISTERED)
        return;
    if (m_ucInvisibleFlags)
        return;
    if (m_xShapeInstance.ShouldNeverBeRendered())
        return;
    if (m_xShapeInstance.m_uFlags & 2)
        return;
    m_xShapeInstance.RenderShadow(0);
}

bool Asura_ClientEntity_PhysicalObject::LOSTest(const Asura_LOS_InputData *pxInputData,
                                                Asura_LOS_OutputData *pxOutputData)
{
    if (m_ucInvisibleFlags)
        return false;
    if (m_bIgnoreForLOS)
        return false;
    if (!pxInputData || !pxOutputData)
        return false;
    if (pxInputData->m_uEntityToIgnore == GetGuid())
        return false;
    const Asura_Vector_3 &xPos = *GetCurrentPosition();
    const Asura_Matrix_3x3 &xOri = *GetCurrentOrientation();
    if (m_xShapeInstance.LOSTest(xPos, xOri, pxInputData, pxOutputData)) {
        pxOutputData->m_uHitEntity = GetGuid();
        return true;
    }
    return false;
}

void Asura_ClientEntity_PhysicalObject::SetShapeID(unsigned int uShapeID, float fServerTime)
{
    if (fServerTime < m_fLastShapeIDServerTimestamp)
        return;
    m_fLastShapeIDServerTimestamp = fServerTime;
    m_xShapeInstance.SetShape(uShapeID);
}

void Asura_ClientEntity_PhysicalObject::InitialiseShapePositionAndOrientation()
{
    m_xShapeInstance.SetNewPosAndOri(*GetCurrentPosition(), *GetCurrentOrientation());
    if (m_xShapeInstance.m_pxTheShape)
        m_xShapeInstance.CalculateModuleList();
}

void Asura_ClientEntity_PhysicalObject::HideForCutscene(bool bHide)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_HIDEFORCUTSCENE, 1, 0, 0);
    if (pxMessage) {
        unsigned char *pucHide = (unsigned char *)pxMessage->m_pData;
        *pucHide = bHide;
        pxMessage->To = GetGuid();
        pxMessage->From = GetGuid();
        Asura_Network::Send(pxMessage, true, true);
    }
    SetInvisibleByCutscene(bHide);
}

bool Asura_ClientEntity_PhysicalObject::LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash,
                                                     float fServerTime, const bool bWithPhysics)
{
    if (m_fParentLinkServerTime > fServerTime)
        return true;
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
        Asura_ClientEntity_PhysicalObject *pxParent = FindEntity(uParentGuid);
        if (!pxParent)
            return false;
        Asura_Animation *pxParentAnimation = pxParent->m_xShapeInstance.m_pxAnimation;
        if (!pxParentAnimation)
            return false;
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        if (!pxAnimation)
            return false;
        m_pxParentAttachment = new Asura_AnimationAttachment_Animation(pxAnimation, false);
        if (m_pxParentAttachment->LinkAttachment(pxParentAnimation, uMarkerHash, true)) {
            m_uParentGuid = uParentGuid;
            m_fParentLinkServerTime = fServerTime;
            m_bAttachedWithPhysics = bWithPhysics;
            UpdateVisibilityWhileAttached();
            return true;
        }
        m_pxParentAttachment = 0;
        return false;
    }
    return false;
}

bool Asura_ClientEntity_PhysicalObject::LinkToParent(const unsigned int uParentGuid, const Asura_Vector_3 &xPosition,
                                                     const Asura_Quat &xOrientation, const unsigned int uBoneID,
                                                     float fServerTime)
{
    if (m_fParentLinkServerTime > fServerTime)
        return true;
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
        Asura_ClientEntity_PhysicalObject *pxParent = FindEntity(uParentGuid);
        if (!pxParent)
            return false;
        Asura_Animation *pxParentAnimation = pxParent->m_xShapeInstance.m_pxAnimation;
        if (!pxParentAnimation)
            return false;
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        if (!pxAnimation)
            return false;
        if (pxParentAnimation->LinkAnimation_BoneRelativeObjectSpace(pxAnimation, xPosition, xOrientation, uBoneID,
                                                                     false, 0)) {
            m_uParentGuid = uParentGuid;
            m_fParentLinkServerTime = fServerTime;
            return true;
        }
        return false;
    }
    return false;
}

bool Asura_ClientEntity_PhysicalObject::LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash,
                                                     const unsigned int uBoneID, const Asura_Vector_3 &xPosition,
                                                     float fServerTime)
{
    if (m_fParentLinkServerTime > fServerTime)
        return true;
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED) {
        Asura_ClientEntity_PhysicalObject *pxParent = FindEntity(uParentGuid);
        if (!pxParent)
            return false;
        Asura_Animation *pxParentAnimation = pxParent->m_xShapeInstance.m_pxAnimation;
        if (!pxParentAnimation)
            return false;
        Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
        if (!pxAnimation)
            return false;
        m_pxParentAttachment = new Asura_AnimationAttachment_Sticky(pxAnimation, false, uBoneID, xPosition);
        if (m_pxParentAttachment->LinkAttachment(pxParentAnimation, uMarkerHash, true)) {
            m_uParentGuid = uParentGuid;
            m_fParentLinkServerTime = fServerTime;
            UpdateVisibilityWhileAttached();
            return true;
        }
        m_pxParentAttachment = 0;
        return false;
    }
    return false;
}

bool Asura_ClientEntity_PhysicalObject::UnlinkFromParent(float fServerTime)
{
    if (m_fParentLinkServerTime > fServerTime)
        return true;
    if (m_uParentGuid == ASURA_GUID_UNREGISTERED)
        return false;
    Asura_ClientEntity_PhysicalObject *pxParent = FindEntityIncludingDestroyed(m_uParentGuid);
    if (!pxParent) {
        m_uParentGuid = ASURA_GUID_UNREGISTERED;
        m_fParentLinkServerTime = fServerTime;
        return false;
    }
    Asura_Animation *pxParentAnimation = pxParent->m_xShapeInstance.m_pxAnimation;
    if (!pxParentAnimation)
        return false;
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (!pxAnimation)
        return false;
    if (pxParentAnimation->UnlinkAnimation(pxAnimation)) {
        const Asura_Vector_3 &xPosition = pxAnimation->m_xPosition;
        Asura_Matrix_3x3 xOrientation;
        pxAnimation->m_xOrient.ToMatrix(xOrientation);
        TeleportTo(xPosition, xOrientation);
        m_xShapeInstance.SetNewPosAndOri(xPosition, xOrientation);
        m_uParentGuid = ASURA_GUID_UNREGISTERED;
        m_pxParentAttachment = 0;
        m_fParentLinkServerTime = fServerTime;
        m_bAttachedWithPhysics = false;
        return true;
    }
    return false;
}

void Asura_ClientEntity_PhysicalObject::OnVisibilityChanged()
{
    if (m_pxParentAttachment)
        UpdateVisibilityWhileAttached();
}
