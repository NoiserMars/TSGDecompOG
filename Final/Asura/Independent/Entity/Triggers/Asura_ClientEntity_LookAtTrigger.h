#ifndef ASURA_CLIENTENTITY_LOOKATTRIGGER_H
#define ASURA_CLIENTENTITY_LOOKATTRIGGER_H

// The client look-at trigger: fires when a player looks at a position.
#include "Asura_Entity_Renderable.h"
#include "Asura_Vector_3.h"

// Fires while a player (or a specified player) looks at a pos within a distance range. Optional screen area,
// line-of-sight test and FOV-adjusted cone. Can fire on not looking instead.
class Asura_ClientEntity_LookAtTrigger : public Asura_Entity_Client {
public:
    Asura_ClientEntity_LookAtTrigger(unsigned int uGuid);
    virtual ~Asura_ClientEntity_LookAtTrigger();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    static Asura_ClientEntity_LookAtTrigger *Create(unsigned int uGuid);

    bool m_bActive;                             // 0x08
    float m_fMaxDistance;                       // 0x0C
    float m_fMinDistance;                       // 0x10
    bool m_bUseScreenArea;                      // 0x14
    float m_fFirstFloat;                        // 0x18
    float m_fSecondFloat;                       // 0x1C
    bool m_bUseLOS;                             // 0x20
    bool m_bTriggerOnNotLooking;                // 0x21
    float m_fInwardConeCosMaxAngle;             // 0x24
    bool m_bAdjustForFOV;                       // 0x28
    int m_iSpecifiedPlayer;                     // 0x2C
    Asura_Vector_3 m_xPosition;                 // 0x30
    Asura_Vector_3 m_xDirection;                // 0x3C
    int m_iNumberCurrentlyTriggering;           // 0x48
    float m_fUpdateTimer;                       // 0x4C
    bool m_bReceivedCreateMessage;              // 0x50
};
typedef char AsuraClientEntityLookAtTriggerSize[sizeof(Asura_ClientEntity_LookAtTrigger) == 100 ? 1 : -1];

#endif
