#ifndef ASURA_SERVERENTITY_LOOKATTRIGGER_H
#define ASURA_SERVERENTITY_LOOKATTRIGGER_H
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_Vector_3.h"

// Look-at trigger. Fires when enough players (or a given one) look at a position for a set time, within distance and
// angle limits, optionally inside a screen area and with clear line of sight. Can fire on not looking instead.
// Clients count the players looking and report it.
class Asura_ServerEntity_LookAtTrigger : public Asura_ServerEntity_Trigger {
public:
    // The saved settings.
    class ChunkData {
    public:
        float fMaxDistance;                     // 0x0
        float fMinDistance;                     // 0x4
        float fCosMaxAngle;                     // 0x8
        float fCosMinAngle;                     // 0xC
        float fScreenEdgeDeadzone;              // 0x10
        float fScreenCentreDeadzone;            // 0x14
        float fTime;                            // 0x18
        float fInwardConeCosMaxAngle;           // 0x1C
        unsigned int uTriggeringTypes;          // 0x20
        int iSpecifiedPlayer;                   // 0x24
        int iNumberRequired;                    // 0x28
        Asura_Vector_3 xPosition;               // 0x2C
        Asura_Vector_3 xDirection;              // 0x38
        union {                                 // 0x44
            unsigned int uFlags;
            struct {
                unsigned int bUseScreenArea : 1;
                unsigned int bUseLOS : 1;
                unsigned int bResetTimeOnEarlyLookAway : 1;
                unsigned int bAdjustForFOV : 1;
                unsigned int bTriggered : 1;
                unsigned int bTriggerOnNotLooking : 1;
                unsigned int Unused : 26;
            };
        };
    };

    Asura_ServerEntity_LookAtTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    // NOTE: unused by the game; the linker strips it.
    Asura_ServerEntity_LookAtTrigger(unsigned int uGuid);
    virtual ~Asura_ServerEntity_LookAtTrigger() {}
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void MakeClientUpdateMessage();
    virtual bool IsTriggered();
    virtual bool IsUnTriggered();

    float m_fMaxDistance;                       // 0x20
    float m_fMinDistance;                       // 0x24
    bool m_bUseScreenArea;                      // 0x28
    float m_fCosMaxAngle;                       // 0x2C
    float m_fCosMinAngle;                       // 0x30
    float m_fScreenEdgeDeadzone;                // 0x34
    float m_fScreenCentreDeadzone;              // 0x38
    bool m_bUseLOS;                             // 0x3C
    bool m_bTriggerOnNotLooking;                // 0x3D
    float m_fTime;                              // 0x40
    bool m_bResetTimeOnEarlyLookAway;           // 0x44
    float m_fInwardConeCosMaxAngle;             // 0x48
    bool m_bAdjustForFOV;                       // 0x4C
    unsigned int m_uTriggeringTypes;            // 0x50
    int m_iSpecifiedPlayer;                     // 0x54
    int m_iNumberRequired;                      // 0x58
    Asura_Vector_3 m_xPosition;                 // 0x5C
    Asura_Vector_3 m_xDirection;                // 0x68
    float m_fTimeRemaining;                     // 0x74
    int m_iNumberCurrentlyTriggering;           // 0x78
    float m_fUpdateTimer;                       // 0x7C
    bool m_bTriggered;                          // 0x80
    int m_iClientNumberCurrentlyTriggering;     // 0x84
};
typedef char AsuraServerLookAtTriggerSize[sizeof(Asura_ServerEntity_LookAtTrigger) == 136 ? 1 : -1];
typedef char AsuraServerLookAtTriggerChunkDataSize[sizeof(Asura_ServerEntity_LookAtTrigger::ChunkData) == 72 ? 1 : -1];

#endif
