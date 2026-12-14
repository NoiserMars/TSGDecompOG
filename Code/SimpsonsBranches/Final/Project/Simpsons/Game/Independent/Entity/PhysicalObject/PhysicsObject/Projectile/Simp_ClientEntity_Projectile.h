#ifndef SIMP_CLIENTENTITY_PROJECTILE_H
#define SIMP_CLIENTENTITY_PROJECTILE_H

// Client projectile, declared only as far as its users need.
#include "Simp_ClientEntity_PhysicsObject.h"
#include "Simp_Projectile_Enums.h"
#include "Simp_ServerEntity_PhysicsObject.h"
#include "Simp_Material_Enums.h"

class Asura_Message;
class Asura_Vector_3;

// Projectile client update: physics object update, impact sound volumes for this update (0 = none), surface
// hit, type and firer.
class Simp_MsgData_Projectile_ClientUpdate : public Simp_MsgData_PhysicsObject_ClientUpdate {
public:
    float m_fImpactPersonSoundVolume;                   // 0x50
    float m_fImpactMaterialSoundVolume;                 // 0x54
    SIMP_MATERIAL_TYPE m_eImpactSurface;                // 0x58
    SIMP_PROJECTILE m_eType;                            // 0x5C
    unsigned int m_uFirer;                              // 0x60
};
typedef char SimpMsgDataProjectileSize[sizeof(Simp_MsgData_Projectile_ClientUpdate) == 100 ? 1 : -1];

// Client-side projectile. A physics object with a projectile type.
class Simp_ClientEntity_Projectile : public Simp_ClientEntity_PhysicsObject {
public:
    Simp_ClientEntity_Projectile();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    static void Create(const Asura_Message *pxMsg);
    void ProcessProjectileUpdate(const Simp_MsgData_Projectile_ClientUpdate *pxMsgData, float fServerTime);
    void PlayProjectileImpactSound(const Simp_MsgData_Projectile_ClientUpdate *pxMsgData, bool bPerson);
    void PlayAlternateAmmoImpactSound(SIMP_PROJECTILE eType, float fVolume);
    inline void PlayEffect(unsigned int uPFXHash, const Asura_Vector_3 &xDirection);
    inline bool AttachEffect(unsigned int uPFXHash, unsigned int uMarkerHash);
    SIMP_PROJECTILE m_eType;                                            // 0x1C
};
typedef char SimpClientProjectileTypeOffset[(unsigned)&((Simp_ClientEntity_Projectile *)0)->m_eType == 28 ? 1 : -1];

#endif
