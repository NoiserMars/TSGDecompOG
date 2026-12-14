#ifndef SIMP_PLAYER_JUMP_MOVES_H
#define SIMP_PLAYER_JUMP_MOVES_H

// Player jumping, landing and falling moves, plus the jump out of an attractor.
#include "Simp_Moves.h"

// Ground jump: impulse for the player's jump height, horizontal speed to cover the jump distance in the
// expected time, and a sound.
class Simp_Move_StartJump : public Simp_Move {
public:
    Simp_Move_StartJump(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool HasFinished() const;
    virtual bool CanBeAborted() const { return true; }
    // True once the jump has gone on long enough for a kick.
    bool IsKickAvailable() const;

    const Asura_Sound_Event *m_pxSoundEvent;                 // 0x94
    float m_fMaxHorizontalVelocity;                          // 0x98
    float m_fExpectedJumpTime;                               // 0x9C
    float m_fJumpTimer;                                      // 0xA0
};

// Landing after a jump or fall.
class Simp_Move_Land : public Simp_Move {
public:
    Simp_Move_Land(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
};

// Short fall. Keeps the horizontal velocity it started with, slowed down over the fall.
class Simp_Move_SmallFall : public Simp_Move {
public:
    Simp_Move_SmallFall(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool HasFinished() const;

    float m_fFallingTimer;                                   // 0x94
    Asura_Vector_3 m_xInitialVelocity;                       // 0x98
};

// Falling. Capped fall speed; turns towards the requested heading, steers with the air controls. Rumble on
// landing after a long enough fall.
class Simp_Move_Falling : public Simp_Move {
public:
    Simp_Move_Falling(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual void Finish();
    virtual void RumbleOnImpact();

    float m_fFallingTimer;                                   // 0x94
    float m_fEulerY;                                         // 0x98
    Asura_Vector_3 m_xCurrentVelocity;                       // 0x9C
};

// Second jump, in the air. An impulse for the double-jump height above where the first jump started.
class Simp_Move_InAirJump : public Simp_Move {
public:
    Simp_Move_InAirJump(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool HasFinished() const;
    virtual bool CanBeAborted() const { return true; }
    virtual void Finish();
    // True once the jump has gone on long enough for a kick.
    bool IsKickAvailable() const;

    const Asura_Sound_Event *m_pxSoundEvent;                 // 0x94
    float m_fMaxHorizontalVelocity;                          // 0x98
    float m_fJumpTimer;                                      // 0x9C
};

// Jumping off an attractor. Up over its top when pushing up at it, otherwise away from it.
class Simp_Move_Attractor_ExitJump : public Simp_Move {
public:
    Simp_Move_Attractor_ExitJump(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Layout checks
typedef char SimpMoveStartJumpSize[sizeof(Simp_Move_StartJump) == 164 ? 1 : -1];
typedef char SimpMoveLandSize[sizeof(Simp_Move_Land) == 148 ? 1 : -1];
typedef char SimpMoveSmallFallSize[sizeof(Simp_Move_SmallFall) == 164 ? 1 : -1];
typedef char SimpMoveFallingSize[sizeof(Simp_Move_Falling) == 168 ? 1 : -1];
typedef char SimpMoveInAirJumpSize[sizeof(Simp_Move_InAirJump) == 160 ? 1 : -1];
typedef char SimpMoveAttractorExitJumpSize[sizeof(Simp_Move_Attractor_ExitJump) == 148 ? 1 : -1];

#endif
