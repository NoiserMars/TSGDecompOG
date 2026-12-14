#ifndef SIMP_PLAYER_MESSAGE_H
#define SIMP_PLAYER_MESSAGE_H

// Network messages shared by every player character. Physical object, actor and player client updates, plus the
// player's command message.
#include "Asura_StreamValueViews.h"     // Asura_Vector_3, Asura_Quat
#include "Axon_Gamescene_AnimSequenceData.h"
#include "Simp_ActorEnums.h"

class Simp_ServerEntity_PhysicalObject;
class Simp_ClientEntity_PhysicalObject;
class Simp_ServerEntity_Actor;
class Simp_ClientEntity_Actor;
class Simp_ServerEntity_Player;
class Simp_ClientEntity_Player;

class Asura_ServerEntity_PhysicalObject;
// Engine client update for a physical object. Orientation, position, health, shape, animation, flags, parent and
// texture animation.
class Asura_Message_PhysicalObject_ClientUpdate {
public:
    void FillPhysical(const Asura_ServerEntity_PhysicalObject *pxObject);
    Asura_Quat m_xOrientation;                          // 0x00
    Asura_Vector_3 m_xPosition;                         // 0x10
    float m_fHealth;                                    // 0x1C
    unsigned int m_uShapeFileID;                        // 0x20
    unsigned int m_uAnimID;                             // 0x24
    int m_iAnimFlags;                                   // 0x28
    float m_fAnimTimer;                                 // 0x2C
    float m_fAnimEndTime;                               // 0x30
    unsigned int m_uPhysicalObjectFlags;                // 0x34
    unsigned int m_uParentGuid;                         // 0x38
    unsigned int m_uParentMarkerHashID;                 // 0x3C
    short m_sTextureAnimSpeed;                          // 0x40
    unsigned char m_ucTextureAnimSequence;              // 0x42
};
// Game client update for a physical object: the engine's plus resistance.
class Simp_Message_PhysicalObject_ClientUpdate : public Asura_Message_PhysicalObject_ClientUpdate {
public:
    void FillIn_PhysicalObject(const Simp_ServerEntity_PhysicalObject *pxPhysicalObject);
    void Extract_PhysicalObject(Simp_ClientEntity_PhysicalObject *, float) const;
    unsigned int m_uResistance;                         // 0x44
};
// Actor client update: physical object update + request/state flags (bit 8 = targetable), blueprint, anim,
// dialogue, health, skin, gamescene animation sequence, allegiance, character and bounding-box types, use
// target, stun timer.
class Simp_Message_Actor_ClientUpdate : public Simp_Message_PhysicalObject_ClientUpdate {
public:
    void FillIn_Actor(const Simp_ServerEntity_Actor *pxActor);
    void Extract_Actor(Simp_ClientEntity_Actor *pxActor, float fTime) const;

    union {
        unsigned int m_uActorFlags;                     // 0x48
        struct {
            unsigned int m_bUseRequested:1, m_bPunchRequested:1, m_bCanDie:1, m_bRangedFireRequested:1,
                m_bIsInMob:1, m_bIsDazed:1, m_bIsActive:1, m_bIsMobable:1, m_bIsTargetable:1,
                SpareBits_ActorFlags:23;
        };
    };
    unsigned int m_uActorBlueprintHashID;               // 0x4C
    unsigned int m_uCodeAnimFlags;                      // 0x50
    int m_iCurrentDialogueNameIndex;                    // 0x54
    float m_fInitialHealth;                             // 0x58
    unsigned int m_uSkinID;                             // 0x5C
    Axon_Gamescene_AnimSequenceData m_xAnimSequenceData;   // 0x60
    SIMP_ALLEGIANCE m_eAllegiance;                      // 0x78
    SIMP_CHARACTER_TYPE m_eCharacterType;               // 0x7C
    SIMP_BB_TYPE m_eBBType;                             // 0x80
    unsigned int m_uUseGuid;                            // 0x84
    float m_fStunTimer;                                 // 0x88
};
// Layout checks
typedef char ActorClientUpdateSize[sizeof(Simp_Message_Actor_ClientUpdate) == 0x8c ? 1 : -1];
typedef char ActorClientUpdateFlags[(unsigned)&((Simp_Message_Actor_ClientUpdate *)0)->m_uActorFlags == 72 ? 1 : -1];

// Client update for a player character: the actor's plus power. The character messages add their own fields
// after it.
class Simp_Message_Player_ClientUpdate : public Simp_Message_Actor_ClientUpdate {
public:
    void FillIn_Player(const Simp_ServerEntity_Player *pxPlayer);
    void Extract_Player(Simp_ClientEntity_Player *pxPlayer, float fServerTime) const;

    float m_fPower;                                     // 0x8C
};
typedef char PlayerClientUpdateSize[sizeof(Simp_Message_Player_ClientUpdate) == 0x90 ? 1 : -1];

// Per-frame player client -> server command: orientation, pos, movement input, actor to use, switch / punch /
// berserk requests.
class Simp_ClientEntity_Player_CommandMessage {
public:
    void FillIn_Command(const Simp_ClientEntity_Player *pxPlayer);

    float m_fOrientY;                                   // 0x00
    Asura_Vector_3 m_xPosition;                         // 0x04
    Asura_Vector_3 m_xMovementInput;                    // 0x10
    unsigned int m_uUseTargetGuid;                      // 0x1C 999 if none
    union {
        unsigned int m_uFlags;                          // 0x20
        struct {
            unsigned int m_bPlayerSwitch : 1;
            unsigned int m_bPunchRequested : 1;     // any punch
            unsigned int m_bBerserkRequested : 1;
            unsigned int SpareBits_Flags : 29;
        };
    };
};
typedef char PlayerCommandMessageSize[sizeof(Simp_ClientEntity_Player_CommandMessage) == 36 ? 1 : -1];

// Ownership message. The new owner (999 for the AI) and whether the player takes its buddy's place.
struct Simp_Msg_PlayerOwnership {
    unsigned int m_uOwnerGUID;
    bool m_bMatchToBuddy;
};

// Sent by the player to its client: which Simpson a nearby usable object needs, and the icon to show.
struct Simp_Msg_UsableSimpsonNeeded {
    bool m_bNeeded;
    unsigned int m_uIconID;
};

#endif
