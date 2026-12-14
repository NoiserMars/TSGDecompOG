#ifndef ASURA_CLIENTENTITY_PHYSICALOBJECT_H
#define ASURA_CLIENTENTITY_PHYSICALOBJECT_H

// Client physical object, the client side of a model in the world: shape instance, health, parent link, visibility.
#include "Asura_Entity_Renderable.h"           // Asura_Entity, Asura_Entity_Client, Asura_Entity_Renderable
#include "Asura_Shape_Instance.h"
#include "Asura_HashedList.h"
#include "Asura_Guid.h"
class Asura_AnimationAttachment;
class Asura_Message_PhysicalObject_ClientUpdate;

class Asura_Quat;

//-----------------------------------------------------------------------------
// Purpose: Client side of a physical object.
//-----------------------------------------------------------------------------
// Owns the shape instance; tracks health and shape changes by server time. Can be linked to a parent (at a marker,
// bone or position, with or without physics) and hidden for cutscenes.
class Asura_ClientEntity_PhysicalObject : public Asura_Entity_Renderable {
public:
    static Asura_Hashed_List<Asura_ClientEntity_PhysicalObject> s_xList;
    Asura_ClientEntity_PhysicalObject();
    void InitialiseShapePositionAndOrientation();
    void SetShapeID(unsigned int uShapeID, float fServerTime);
    // Dead once the health reaches zero.
    bool IsDead() const { return m_fHealth <= 0.0f; }
    float GetHealth() const { return m_fHealth; }
protected:
    virtual ~Asura_ClientEntity_PhysicalObject();
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
public:
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void MakeDead();
    virtual bool LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash, float fServerTime,
                              const bool bWithPhysics);
    virtual bool LinkToParent(const unsigned int uParentGuid, const Asura_Vector_3 &xPosition,
                              const Asura_Quat &xOrientation, const unsigned int uBoneID, float fServerTime);
    virtual bool LinkToParent(const unsigned int uParentGuid, const unsigned int uMarkerHash, const unsigned int uBoneID,
                              const Asura_Vector_3 &xPosition, float fServerTime);
    virtual bool UnlinkFromParent(float fServerTime);
    // NOTE: overrides declared in the original's order, which sets the order of the derived classes' virtual-base
    // thunks.
    virtual void OnVisibilityChanged();
    virtual void RenderShadow();
protected:
    virtual void Render();
    virtual bool LOSTest(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData);
    virtual void SetEntityCurrentlyMoving(bool bMoving);
    virtual void HealthChanged(float fOldHealth);
    void ProcessClientUpdate(const Asura_Message_PhysicalObject_ClientUpdate *pxData, float fServerTime,
                             bool bProcessPosAndOri);
public:
    void HideForCutscene(bool bHide);
    static Asura_ClientEntity_PhysicalObject *FindEntity(unsigned int uGuid);
    static Asura_ClientEntity_PhysicalObject *FindEntityIncludingDestroyed(unsigned int uGuid);
protected:
    void InitialiseHealth(float fHealth);
    void UpdateHealth(float fHealth, float fServerTime);
public:
    void SetSkinAndAnimID(unsigned int uSkinID, unsigned int uAnimID, int iAnimFlags, float fInitialAnimTime,
                          float fServerTime);
protected:
    void UpdateVisibilityWhileAttached();

public:
    float m_fHealth;                                 // 0x58
    float m_fLastHealthServerTimestamp;              // 0x5C
    // The shape instance, and a marker's location looked up through it.
    const Asura_Shape_Instance *GetShapeInstance() const;
    Asura_Shape_Instance *GetShapeInstance() { return &m_xShapeInstance; }
    bool GetMarkerLocationFromHash(unsigned int uHash, Asura_Vector_3 *pxPosition, Asura_Matrix_3x3 *pxOrientation,
                                   bool bWorld, int iFrame) const;
    Asura_Shape_Instance m_xShapeInstance;           // 0x60
    float m_fLastShapeIDServerTimestamp;             // 0xF8
    bool m_bStaticDoneUpdate;                        // 0xFC
    bool m_bAnimChanged;                             // 0xFD
    bool m_bClientControlsShapeSkinAndAnim;          // 0xFE
    bool m_bIgnoreForLOS;                            // 0xFF
    bool m_bAttachedWithPhysics;                     // 0x100
    unsigned int m_uParentGuid;                      // 0x104
    Asura_AnimationAttachment *m_pxParentAttachment; // 0x108
    float m_fParentLinkServerTime;                   // 0x10C
};
// Layout checks
#define ASURA_CLIENT_PHYSICAL_OFFSET(member, offset) \
    typedef char AsuraClientPhysical_##member##_offset[(unsigned)&((Asura_ClientEntity_PhysicalObject *)0)->member == offset ? 1 : -1]
ASURA_CLIENT_PHYSICAL_OFFSET(m_fHealth, 88);
ASURA_CLIENT_PHYSICAL_OFFSET(m_fLastHealthServerTimestamp, 92);
ASURA_CLIENT_PHYSICAL_OFFSET(m_xShapeInstance, 96);
ASURA_CLIENT_PHYSICAL_OFFSET(m_fLastShapeIDServerTimestamp, 248);
ASURA_CLIENT_PHYSICAL_OFFSET(m_bStaticDoneUpdate, 252);
ASURA_CLIENT_PHYSICAL_OFFSET(m_bAnimChanged, 253);
ASURA_CLIENT_PHYSICAL_OFFSET(m_bClientControlsShapeSkinAndAnim, 254);
ASURA_CLIENT_PHYSICAL_OFFSET(m_bIgnoreForLOS, 255);
ASURA_CLIENT_PHYSICAL_OFFSET(m_bAttachedWithPhysics, 256);
ASURA_CLIENT_PHYSICAL_OFFSET(m_uParentGuid, 260);
ASURA_CLIENT_PHYSICAL_OFFSET(m_pxParentAttachment, 264);
ASURA_CLIENT_PHYSICAL_OFFSET(m_fParentLinkServerTime, 268);
#undef ASURA_CLIENT_PHYSICAL_OFFSET

// Finds a live physical object by GUID (999 is no entity).
inline Asura_ClientEntity_PhysicalObject *Asura_ClientEntity_PhysicalObject::FindEntity(unsigned int uGuid)
{
    Asura_ClientEntity_PhysicalObject *pxEntity;
    Asura_Hashed_Node<Asura_ClientEntity_PhysicalObject> *pxNode;
    if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
    for (pxNode = s_xList.m_ppxHeadOfList[uGuid & (s_xList.m_uHashSize - 1)]; pxNode; pxNode = pxNode->m_pxNext) {
        pxEntity = pxNode->m_pxObject;
        if (uGuid == pxEntity->GetGuid() && !pxEntity->IsDestroyed() && !pxNode->m_bDeleted)
            return pxEntity;
    }
    return 0;
}

// Same, but also finds destroyed objects.
inline Asura_ClientEntity_PhysicalObject *Asura_ClientEntity_PhysicalObject::FindEntityIncludingDestroyed(unsigned int uGuid)
{
    if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
    Asura_Hashed_Node<Asura_ClientEntity_PhysicalObject> *pxNode = s_xList.m_ppxHeadOfList[uGuid & (s_xList.m_uHashSize - 1)];
    while (pxNode) {
        if (uGuid == pxNode->m_pxObject->GetGuid() && !pxNode->m_bDeleted)
            return pxNode->m_pxObject;
        pxNode = pxNode->m_pxNext;
    }
    return 0;
}

#endif
