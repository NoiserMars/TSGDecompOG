#ifndef SIMP_CLIENTENTITY_DESTRUCTIBLEOBJECT_H
#define SIMP_CLIENTENTITY_DESTRUCTIBLEOBJECT_H

// Client destructible object and its client update.
#include "Simp_ClientEntity_PhysicsObject.h"
#include "Simp_ServerEntity_PhysicsObject.h"

class Asura_Message;

// Destructible object client update: the physics object's update plus targetable, mob target type, initial
// health, and flags for on fire, show health bar, targeted while hidden.
class Simp_MsgData_Destructible_ClientUpdate : public Simp_MsgData_PhysicsObject_ClientUpdate {
public:
    bool m_bIsTargetable;                                                           // 0x50
    unsigned int m_uMobTargetType;                                                  // 0x54
    float m_fInitialHealth;                                                         // 0x58
    bool m_bIsOnFire;                                                               // 0x5C
    bool m_bShowHealthBar;                                                          // 0x5D
    bool m_bTargetIfHidden;                                                         // 0x5E
};
typedef char SimpMsgDataDestructibleSize[sizeof(Simp_MsgData_Destructible_ClientUpdate) == 96 ? 1 : -1];

// Client-side destructible object: physics object with health, targetable, can catch fire, shows a health bar.
// Keeps every destructible in a list and draws their health bars.
class Simp_ClientEntity_DestructibleObject : public Simp_ClientEntity_PhysicsObject {
public:
    // Health bar queued for one camera. The object, and whether it's a mob target.
    struct HealthBar {
        unsigned int m_uGuid;                                                       // 0x00
        bool m_bMobTarget;                                                          // 0x04
    };

    Simp_ClientEntity_DestructibleObject();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual bool GetIsTargetable() const { return m_bIsTargetable; }
    virtual ~Simp_ClientEntity_DestructibleObject();
    virtual void Update();
    virtual void Render();
    static void Create(const Asura_Message *pxMsg);
    void ProcessDestructibleUpdate(const Simp_MsgData_Destructible_ClientUpdate *pxMsgData, float fTime);
    void PreRenderHealthBar();
    static void RenderHealthBars();

    static HealthBar s_xHealthBar[2][8];
    static unsigned int s_uNumberOfHealthBars[2];
    static Asura_Hashed_List<Simp_ClientEntity_DestructibleObject> s_xList;

    bool m_bIsTargetable;                                                           // 0x1C
    unsigned int m_uMobTargetType;                                                  // 0x20 999 by default
    float m_fInitialHealth;                                                         // 0x24
    bool m_bIsOnFire;                                                               // 0x28
    bool m_bShowHealthBar;                                                          // 0x29
    bool m_bTargetIfHidden;                                                         // 0x2A
    float m_fHealthBarTimeout;                                                      // 0x2C when the bar hides again
    float m_fHealthBarHealth;                                                       // 0x30 health the bar last showed
    unsigned int m_uFireEffectID;                                                   // 0x34
};
// Layout checks
typedef char SimpClientDestructibleTargetableOffset[
    (unsigned int)&((Simp_ClientEntity_DestructibleObject *)0)->m_bIsTargetable == 28 ? 1 : -1];
typedef char SimpClientDestructibleMobTargetTypeOffset[
    (unsigned int)&((Simp_ClientEntity_DestructibleObject *)0)->m_uMobTargetType == 32 ? 1 : -1];
typedef char SimpClientDestructibleInitialHealthOffset[
    (unsigned int)&((Simp_ClientEntity_DestructibleObject *)0)->m_fInitialHealth == 36 ? 1 : -1];
typedef char SimpClientDestructibleOnFireOffset[
    (unsigned int)&((Simp_ClientEntity_DestructibleObject *)0)->m_bIsOnFire == 40 ? 1 : -1];
typedef char SimpClientDestructibleFireEffectOffset[
    (unsigned int)&((Simp_ClientEntity_DestructibleObject *)0)->m_uFireEffectID == 52 ? 1 : -1];

#endif
