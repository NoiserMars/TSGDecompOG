#ifndef SIMP_CLIENTENTITY_PICKUPOBJECT_H
#define SIMP_CLIENTENTITY_PICKUPOBJECT_H

#include "Simp_ClientEntity_UsableObject.h"
#include "Simp_Pickups.h"

class Asura_AnimationAttachment_BoneRelativePFX;
class Simp_MsgData_PickupObject_ClientUpdate;

// Client-side pickup (food, power-ups etc.). Usable object with a pickup type and an attached particle effect
// that bobs up and down. Every client pickup kept in a list.
class Simp_ClientEntity_PickupObject : public Simp_ClientEntity_UsableObject {
public:
    Simp_ClientEntity_PickupObject();
    virtual ~Simp_ClientEntity_PickupObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual unsigned int GetUseAnimID(const Simp_ClientEntity_Actor *pxUser) const;
    // The three food types are edible.
    virtual bool IsEdible() const
    {
        return m_eType == SIMP_PU_FOOD || m_eType == SIMP_PU_FOOD_GUMMI || m_eType == SIMP_PU_FOOD_HELIUM;
    }
    virtual void SetFirstFrame(bool bFirstFrame) { m_bFirstFrame = bFirstFrame; }
    void ProcessPickupObjectUpdate(const Simp_MsgData_PickupObject_ClientUpdate *pxMsgData, float fServerTime);

    static void Create(const Asura_Message *pxMsg);

    static Asura_Hashed_List<Simp_ClientEntity_PickupObject> s_xList;
    SIMP_PICKUPS m_eType;                                                // 0x20
    unsigned int m_uPFXID;                                               // 0x24
    bool m_bFirstFrame;                                                  // 0x28
    Asura_AnimationAttachment_BoneRelativePFX *m_pxPFXAttach;            // 0x2C attached effect
    float m_fBobPhase;                                     // 0x30 0..1, starts random. Bobs the effect
};
// Layout checks
#define SIMP_CLIENT_PICKUP_OFFSET(member, offset) \
    typedef char SimpClientPickup_##member##_offset[(unsigned)&((Simp_ClientEntity_PickupObject *)0)->member == offset ? 1 : -1]
SIMP_CLIENT_PICKUP_OFFSET(m_eType, 32);
SIMP_CLIENT_PICKUP_OFFSET(m_uPFXID, 36);
SIMP_CLIENT_PICKUP_OFFSET(m_bFirstFrame, 40);
SIMP_CLIENT_PICKUP_OFFSET(m_pxPFXAttach, 44);
SIMP_CLIENT_PICKUP_OFFSET(m_fBobPhase, 48);
#undef SIMP_CLIENT_PICKUP_OFFSET

#endif
