#ifndef SIMP_BART_WALLCLIMB_MOVES_H
#define SIMP_BART_WALLCLIMB_MOVES_H

// Bart wall climb moves: mount from below or from a jump, hang, climb around with the stick, get off at the
// bottom, mount from the top.
#include "Simp_Moves.h"

class Asura_Attractor_Compiled;
class Simp_ClientEntity_Player;

// Shared wall climb move. Needs the Bartman upgrade; starts on the wall attractor in front of Bart. Holds his
// wall climb marker against the wall, keeps the Bartman costume on.
class Simp_Bart_Move_WallClimb : public Simp_Move_Attractor {
public:
    Simp_Bart_Move_WallClimb(Simp_Movement_System *pxParentSystem, unsigned int uHash);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    static bool AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor);
    // Step along the wall the stick asks for, turned by the player's orientation. False if the stick is idle.
    static bool GetPlayerMovementOffset(Asura_Vector_3 &xOffset, const Simp_ClientEntity_Player *pxPlayer);
    // True if the stick is pushed at all.
    bool IsPushingStick() const;
    // Whether the stick is pulled down.
    bool IsPullingDown() const;
    // True if the stick is pulled down more than it's pushed sideways.
    bool IsPullingStraightDown() const;
};

// Mount a wall from the ground. Over the anim Bart is pulled from where he stands onto the wall, turned to face
// it.
class Simp_Bart_Move_WallClimb_EnterBottom : public Simp_Bart_Move_WallClimb {
public:
    Simp_Bart_Move_WallClimb_EnterBottom(Simp_Movement_System *pxParentSystem, unsigned int uHash);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    // True if the stick pushes Bart into the wall from in front of it.
    bool IsInputCorrect() const;
};

// Gets onto a wall from a jump.
class Simp_Bart_Move_WallClimb_EnterJump : public Simp_Bart_Move_WallClimb_EnterBottom {
public:
    Simp_Bart_Move_WallClimb_EnterJump(Simp_Movement_System *pxParentSystem);
};

// Hanging on a wall.
class Simp_Bart_Move_WallClimb_Rest : public Simp_Bart_Move_WallClimb {
public:
    Simp_Bart_Move_WallClimb_Rest(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual unsigned int GetFidgetAnim() const;
};

// Climbs around a wall with the stick, from one wall attractor to the next.
class Simp_Bart_Move_WallClimb_Climb : public Simp_Bart_Move_WallClimb {
public:
    Simp_Bart_Move_WallClimb_Climb(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool HasFinished() const;
};

// Gets off a wall at the bottom.
class Simp_Bart_Move_WallClimb_ExitBottom : public Simp_Bart_Move_WallClimb {
public:
    Simp_Bart_Move_WallClimb_ExitBottom(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Gets onto a wall from the top.
class Simp_Bart_Move_WallClimb_EnterTop : public Simp_Bart_Move_WallClimb {
public:
    Simp_Bart_Move_WallClimb_EnterTop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

#endif
