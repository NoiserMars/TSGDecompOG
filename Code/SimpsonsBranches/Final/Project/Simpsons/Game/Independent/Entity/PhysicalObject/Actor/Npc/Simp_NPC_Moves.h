#ifndef SIMP_NPC_MOVES_H
#define SIMP_NPC_MOVES_H

// NPC moves: punch, stunned, jump/land, ladder moves, Chocolate Bunny attack, play server anim, mob attack and
// build, hover/fly damage reactions, dash attack.
#include "Simp_Moves.h"

class Asura_Physics_Object;

// NPC punch. Its first initial move.
class Simp_NPC_Move_Punch : public Simp_Move_Melee {
public:
    Simp_NPC_Move_Punch(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Stunned NPC. Loops the stunned animation while the stun timer runs.
class Simp_NPC_Move_Stunned : public Simp_Move {
public:
    Simp_NPC_Move_Stunned(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
};

// NPC jump to the target pos with a horizontal velocity. Reserves the landing spot with a physics object; plays
// a sound event the actor sets.
class Simp_NPC_Move_Jump : public Simp_Move {
public:
    Simp_NPC_Move_Jump(Simp_Movement_System *pxParentSystem);
    virtual ~Simp_NPC_Move_Jump();
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;
    virtual void Finish();
    // Puts a solid object on the landing spot so nothing else stands there.
    void ReserveJumpPosition() const;
    // Removes the landing spot's object.
    void ReleaseJumpPosition() const;

    Asura_Vector_3 m_xHorizontalVelocity;                          // 0x94
    mutable Asura_Physics_Object *m_pxReservedPositionObject;      // 0xA0 the object on the landing spot
    Asura_Sound_Event *m_pxSoundEvent;                             // 0xA4
};

// Landing for the NPC jump.
class Simp_NPC_Move_Land : public Simp_Move {
public:
    Simp_NPC_Move_Land(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void Finish();
};

// Shared NPC ladder move. The NPC ignores gravity while on the ladder.
class Simp_NPC_Move_Ladder : public Simp_Move_Attractor {
public:
    Simp_NPC_Move_Ladder(Simp_Movement_System *pxParentSystem, unsigned int uHash)
        : Simp_Move_Attractor(pxParentSystem, uHash)
    {
    }
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void Finish();
};

// Getting onto a ladder at the bottom or top.
class Simp_NPC_Move_LadderEnter : public Simp_NPC_Move_Ladder {
public:
    Simp_NPC_Move_LadderEnter(Simp_Movement_System *pxParentSystem);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);

    bool m_bClimbingUp;                                            // 0xA8
};

// Climbing up a ladder, one anim loop at a time. Stops below a player in the way.
class Simp_NPC_Move_LadderClimbUp : public Simp_NPC_Move_Ladder {
public:
    Simp_NPC_Move_LadderClimbUp(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual bool HasFinished() const;

    float m_fLowerHeightLimit;                                     // 0xA8
    float m_fUpperHeightLimit;                                     // 0xAC
    float m_fDistanceMovedPerLoop;                                 // 0xB0
    bool m_bJustStarted;                                           // 0xB4
};

// Climbing down a ladder, one anim loop at a time. Stops above a player in the way.
class Simp_NPC_Move_LadderClimbDown : public Simp_NPC_Move_Ladder {
public:
    Simp_NPC_Move_LadderClimbDown(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual bool HasFinished() const;

    float m_fLowerHeightLimit;                                     // 0xA8
    float m_fUpperHeightLimit;                                     // 0xAC
    float m_fDistanceMovedPerLoop;                                 // 0xB0
    bool m_bJustStarted;                                           // 0xB4
};

// Getting off a ladder at the bottom or top.
class Simp_NPC_Move_LadderExit : public Simp_NPC_Move_Ladder {
public:
    Simp_NPC_Move_LadderExit(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;

    bool m_bJustStarted;                                           // 0xA8
};

// Waiting on a ladder while a player is in the way.
class Simp_NPC_Move_LadderIdle : public Simp_NPC_Move_Ladder {
public:
    Simp_NPC_Move_LadderIdle(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;

    bool m_bClimbingUp;                                          // 0xA8
};

// Stopping level with a rung after climbing down.
class Simp_NPC_Move_LadderSlideStop : public Simp_NPC_Move_Ladder {
public:
    Simp_NPC_Move_LadderSlideStop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Chocolate Bunny attack, the bunny's initial move.
class Simp_NPC_Move_BunnyAttack : public Simp_Move_Melee {
public:
    Simp_NPC_Move_BunnyAttack(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
};

// Plays whatever animation the server asks for.
class Simp_NPC_Move_Play_Anim : public Simp_Move {
public:
    Simp_NPC_Move_Play_Anim(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual void Finish();
};

// Mob member attacking.
class Simp_NPC_Move_MobAttack : public Simp_Move {
public:
    Simp_NPC_Move_MobAttack(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual bool CanBeAborted() const { return true; }
};

// Mob member building.
class Simp_NPC_Move_MobBuild : public Simp_Move {
public:
    Simp_NPC_Move_MobBuild(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Hovering NPC's reaction to heavy damage.
class Simp_NPC_Move_HoverDamageHeavy : public Simp_Move {
public:
    Simp_NPC_Move_HoverDamageHeavy(Simp_Movement_System *pxParentSystem);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Hovering NPC's recovery after damage.
class Simp_NPC_Move_HoverDamageRecover : public Simp_Move {
public:
    Simp_NPC_Move_HoverDamageRecover(Simp_Movement_System *pxParentSystem);
    virtual void Finish();
};

// Flying NPC's reaction to medium damage.
class Simp_NPC_Move_FlyDamageMedium : public Simp_Move {
public:
    Simp_NPC_Move_FlyDamageMedium(Simp_Movement_System *pxParentSystem);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Finish();
};

// Hovering NPC's reaction to medium damage.
class Simp_NPC_Move_HoverDamageMedium : public Simp_Move {
public:
    Simp_NPC_Move_HoverDamageMedium(Simp_Movement_System *pxParentSystem);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Finish();
};

// Move start message with a target. The dash moves charge at the target's Guid.
class Simp_Msg_Move_Target_Start : public Simp_Msg_Move_Start {
public:
    unsigned int m_uTargetGuid;                                     // 0x24
};
typedef char SimpMsgMoveTargetStartSize[sizeof(Simp_Msg_Move_Target_Start) == 40 ? 1 : -1];

// Dash attack charge. Turns to intercept the target.
class Simp_NPC_Move_DashAttackCharge : public Simp_Move {
public:
    Simp_NPC_Move_DashAttackCharge(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    // Direction to run at fSpeed from xPosition to meet a target at xTargetPosition moving at xTargetVelocity.
    // False if there's no such direction.
    bool CalculateInterceptDirection(const Asura_Vector_3 &xPosition, Asura_Vector_3 &xDirection, const float &fSpeed,
                                     const Asura_Vector_3 &xTargetPosition,
                                     const Asura_Vector_3 &xTargetVelocity) const;

    unsigned int m_uTargetGuid;                                     // 0x94
};

// Dash attack run.
class Simp_NPC_Move_DashAttackRun : public Simp_Move {
public:
    Simp_NPC_Move_DashAttackRun(Simp_Movement_System *pxParentSystem);
};

// Dash attack that hits.
class Simp_NPC_Move_DashAttackHit : public Simp_Move {
public:
    Simp_NPC_Move_DashAttackHit(Simp_Movement_System *pxParentSystem);
};

// Dash attack that misses.
class Simp_NPC_Move_DashAttackMiss : public Simp_Move {
public:
    Simp_NPC_Move_DashAttackMiss(Simp_Movement_System *pxParentSystem);
};

// Layout checks
typedef char SimpNPCMoveSize[sizeof(Simp_NPC_Move_HoverDamageHeavy) == 0x94 ? 1 : -1];
typedef char SimpNPCMoveBunnyAttackSize[sizeof(Simp_NPC_Move_BunnyAttack) == 0x94 ? 1 : -1];
typedef char SimpNPCMoveJumpVelocity[(unsigned long)&((Simp_NPC_Move_Jump *)0)->m_xHorizontalVelocity == 148 ? 1 : -1];
typedef char SimpNPCMoveJumpSound[(unsigned long)&((Simp_NPC_Move_Jump *)0)->m_pxSoundEvent == 164 ? 1 : -1];
typedef char SimpNPCMoveClimbUpSize[sizeof(Simp_NPC_Move_LadderClimbUp) == 0xB8 ? 1 : -1];
typedef char SimpNPCMoveLadderEnterSize[sizeof(Simp_NPC_Move_LadderEnter) == 0xAC ? 1 : -1];
typedef char SimpNPCMoveDashChargeSize[sizeof(Simp_NPC_Move_DashAttackCharge) == 0x98 ? 1 : -1];

#endif
