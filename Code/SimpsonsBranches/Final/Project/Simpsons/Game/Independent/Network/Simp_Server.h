#ifndef SIMP_SERVER_H
#define SIMP_SERVER_H

// Server message handler, called by the network system per received message. Also the payloads (bigger than
// one word) of the messages it reads; these come from level data.
class Asura_Message;

// Checkpoint-save message payload: where each of the two players respawns.
class Simp_MsgData_CheckpointSave {
public:
    unsigned int m_uPlayer0RespawnGuid;       // 0x00
    unsigned int m_uPlayer1RespawnGuid;       // 0x04
};

// Homerball-controls message payload, passed on to every Homer.
class Simp_MsgData_HomerballControls {
public:
    int m_iToggleControl;                     // 0x00
    int m_iSpeedControl;                      // 0x04
    int m_iCalorieControl;                    // 0x08
};

// Add-helium message payload, for every Homer. Both values are percentages.
class Simp_MsgData_AddHelium {
public:
    float m_fIncrease;                        // 0x00
    float m_fMaximum;                         // 0x04
};

// Player-upgrades message payload: the upgrade flags and levels.
class Simp_MsgData_PlayerUpgrades {
public:
    unsigned int m_uAllFlags;                 // 0x00
    unsigned int m_uMargeMobLevel;            // 0x04
    unsigned int m_uBartSlingshotLevel;       // 0x08
    unsigned int m_uBartGlideLevel;           // 0x0C
    unsigned int m_uLisaSaxaphoneStunLevel;   // 0x10
};

// Layout checks
#define SIMP_SERVER_MSGDATA_OFFSET(type, member, offset) \
    typedef char type##_##member##_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_SERVER_MSGDATA_OFFSET(Simp_MsgData_CheckpointSave, m_uPlayer1RespawnGuid, 4);
SIMP_SERVER_MSGDATA_OFFSET(Simp_MsgData_HomerballControls, m_iCalorieControl, 8);
SIMP_SERVER_MSGDATA_OFFSET(Simp_MsgData_AddHelium, m_fMaximum, 4);
SIMP_SERVER_MSGDATA_OFFSET(Simp_MsgData_PlayerUpgrades, m_uLisaSaxaphoneStunLevel, 16);
#undef SIMP_SERVER_MSGDATA_OFFSET

//-----------------------------------------------------------------------------
// Purpose: Game server side. Handles the game-specific messages the server receives.
//-----------------------------------------------------------------------------
class Simp_Server {
public:
    static void MessageHandler(const Asura_Message *pxMessage);
};

#endif
