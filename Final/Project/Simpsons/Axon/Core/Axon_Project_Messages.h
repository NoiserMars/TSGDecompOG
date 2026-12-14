#ifndef AXON_PROJECT_MESSAGES_H
#define AXON_PROJECT_MESSAGES_H
// Payloads for the game's AI messages.
#include "Asura_Vector_3.h"

// Movement behaviour request: destination, how close to get, target, how to move. Flags cover stopping at the
// end, walk vs run, ending within a followed actor's range, etc. Senders clear them all via m_uAllFlags.
class Axon_Msg_Create_Movement_Behaviour {
public:
    Asura_Vector_3 m_xPosition;     // 0x00
    float m_fRange;                 // 0x0C
    unsigned int m_uTargetGuid;     // 0x10 999 when none
    float m_fFollowActorRequiredRangeSq;   // 0x14 used when m_bFollowActorRange is set
    union {
        unsigned int m_uAllFlags;   // 0x18
        struct {
            unsigned int m_bStopAtEnd:1, m_bWalkDontRun:1, m_bFollowActorRange:1, m_bStrafe:1,
                m_bRetryOldDestination:1, m_bUseWaypointWeights:1, m_uUnusedFlags:26;
        };
    };
};
// Requests a behaviour by type, with a guid (e.g. the actor to follow) and a time.
class Axon_Msg_Create_Behaviour_WithGuid {
public:
    unsigned int m_uVersion;        // 0x00
    unsigned int m_uBehaviourType;  // 0x04
    unsigned int m_uGuid;           // 0x08
    float m_fTime;                  // 0x0C
};
typedef char AxonMsgCreateBehaviourWithGuidSize[sizeof(Axon_Msg_Create_Behaviour_WithGuid) == 16 ? 1 : -1];
// Requests an investigate behaviour. Carries the sense and knowledge that reported the threat, plus its source.
class Axon_Msg_Create_Investigate_Behaviour {
public:
    unsigned int m_uVersion;        // 0x00
    int m_iSenseID;                 // 0x04
    unsigned int m_uKnowledgeID;    // 0x08
    unsigned int m_uSourceGuid;     // 0x0C
};
// Tells a guard to move on to a new guard point.
class Axon_Msg_Create_GetToNewGP {
public:
    unsigned int m_uCurrentGuardPoint;    // 0x00
    unsigned int m_uPreviousGuardPoint;   // 0x04
};
// Dodge request, with a direction.
class Axon_Msg_Dodge {
public:
    Asura_Vector_3 m_xDirection;    // 0x00
    bool m_bFlag;                   // 0x0C
};
// Teleports an AI actor to a gamescene node.
class Axon_Msg_Gamescene_Pathfind_To_Node {
public:
    unsigned int m_uVersion;                 // 0x00
    unsigned int m_uNodeGuid;                // 0x04
};
class Axon_Msg_Gamescene_Leave_Node_If_There {
public:
    unsigned int m_uVersion;                 // 0x00
    unsigned int m_uNodeGuid;                // 0x04
};
class Axon_Msg_Gamescene_Actor_Attract_To_Node {
public:
    unsigned int m_uVersion;                 // 0x00
    unsigned int m_uNodeGuid;                // 0x04
    float m_fSpeed;                          // 0x08
};
class Axon_Msg_Gamescene_Teleport_To_Node {
public:
    unsigned int m_uVersion;                 // 0x00
    unsigned int m_uNodeGuid;                // 0x04
};
// Attracts an AI actor to a gamescene attractor node at the given speed.
class Axon_Msg_Gamescene_Attract_To_Node {
public:
    void Initialise();

    unsigned int m_uVersion;                 // 0x00
    unsigned int m_uAttractorGuid;           // 0x04
    float m_fSpeed;                          // 0x08
};
// Tells nearby allies about a target. A sense only acts on it if the sense type is its own.
class Axon_Msg_Inform_Allies_About_Target {
public:
    unsigned int m_uTargetGuid;     // 0x00
    int m_iSenseType;               // 0x04 an Axon_Sense_Type
};
typedef char AxonMsgInformAlliesAboutTargetSize[sizeof(Axon_Msg_Inform_Allies_About_Target) == 8 ? 1 : -1];
// Says whether the actor may move, and whether it may fire while standing still.
class Axon_Msg_Set_Moveable {
public:
    union {
        unsigned int m_uMoveableFlags;   // 0x00
        struct {
            unsigned int m_bCanMove:1, m_bCanStationaryFire:1, m_uMoveableFlagsUnusedBits:30;
        };
    };
};
// Sets one brain flag. The flag is the top bit of the data word.
class Axon_Msg_Set_Brain_Flag {
public:
    union {
        unsigned int m_uFlags;   // 0x00
        struct {
            unsigned int m_bFlag:1, m_uUnusedBits:31;
        };
    };
};
// Sent to every AI actor at cutscene start and end. Carries starting/ending, whether the actor is hidden for the
// cutscene, and whether the brain is paused.
class Axon_Msg_Cutscene {
public:
    union {
        unsigned int m_uAllFlags;   // 0x00
        struct {
            unsigned int m_bCutsceneStarting:1, m_bInvisibleByCutscene:1, m_bPauseBrain:1, m_uUnusedFlags:29;
        };
    };
};
// Layout checks
typedef char AxonMsgCutsceneSize[sizeof(Axon_Msg_Cutscene) == 4 ? 1 : -1];
typedef char AxonMsgSetMoveableSize[sizeof(Axon_Msg_Set_Moveable) == 4 ? 1 : -1];
typedef char AxonMsgSetBrainFlagSize[sizeof(Axon_Msg_Set_Brain_Flag) == 4 ? 1 : -1];
typedef char AxonMsgGamesceneTeleportToNodeSize[sizeof(Axon_Msg_Gamescene_Teleport_To_Node) == 8 ? 1 : -1];
typedef char AxonMsgGamesceneAttractToNodeSize[sizeof(Axon_Msg_Gamescene_Attract_To_Node) == 12 ? 1 : -1];
typedef char AxonMsgCreateGetToNewGPSize[sizeof(Axon_Msg_Create_GetToNewGP) == 8 ? 1 : -1];
typedef char AxonMsgCreateInvestigateBehaviourSize[sizeof(Axon_Msg_Create_Investigate_Behaviour) == 16 ? 1 : -1];
typedef char AxonMsgCreateMovementBehaviourSize[sizeof(Axon_Msg_Create_Movement_Behaviour) == 28 ? 1 : -1];

#endif
