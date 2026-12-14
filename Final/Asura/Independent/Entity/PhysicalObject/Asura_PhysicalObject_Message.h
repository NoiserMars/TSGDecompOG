#ifndef ASURA_PHYSICALOBJECT_MESSAGE_H
#define ASURA_PHYSICALOBJECT_MESSAGE_H

// Fills a physical object's client update message.
#include "Simp_Player_Message.h"
#include "Asura_Attractor_EntityViews.h"   // Asura_ServerEntity_PhysicalObject
#include "Asura_Quat_FromMatrix.h"

// Object's file ID when no skin overrides it.
// NOTE: the skin is passed again to keep the game's second skin test inside the skin-less branch.
inline unsigned int AsuraPhysicalObjectFileID(unsigned int uSkinID, const Asura_ServerEntity_PhysicalObject *pxPhysicalObject)
{
    return uSkinID == 0 ? pxPhysicalObject->m_uFileID : 0;
}

// Fills the message from the object. Orientation as a quaternion, position, then health, flags, shape (skin, or the
// file ID without one), animation, parent link, texture animation.
inline void Asura_Message_PhysicalObject_ClientUpdate::FillPhysical(const Asura_ServerEntity_PhysicalObject *pxObject)
{
    m_xOrientation.FromMatrix(*pxObject->GetOrientation());
    m_xPosition = *pxObject->GetPosition();
    m_fHealth = pxObject->m_fHealth;
    m_uPhysicalObjectFlags = pxObject->m_uPhysicalObjectFlags;
    if (pxObject->m_uSkinID == 0)
        m_uShapeFileID = AsuraPhysicalObjectFileID(pxObject->m_uSkinID, pxObject);
    else
        m_uShapeFileID = pxObject->m_uSkinID;
    m_uAnimID = pxObject->m_uAnimID;
    m_iAnimFlags = pxObject->m_uAnimID ? pxObject->m_iAnimFlags : 0;
    m_fAnimTimer = pxObject->m_fAnimTimer;
    m_fAnimEndTime = pxObject->m_fAnimEndTime;
    m_uParentGuid = pxObject->m_uParentGuid;
    m_uParentMarkerHashID = pxObject->m_uParentMarkerHashID;
    m_sTextureAnimSpeed = pxObject->m_sTextureAnimationSpeed;
    m_ucTextureAnimSequence = pxObject->m_ucTextureAnimationSequence;
}

// Physics object client update is filled as a physical object's.
#include "Asura_ServerEntity_PhysicsObject.h"
inline void Asura_MsgData_PhysicsObject_ClientUpdate::FillPhysics(const Asura_ServerEntity_PhysicsObject *pxPhysicsObject)
{
    FillPhysical(pxPhysicsObject);
}

#endif
