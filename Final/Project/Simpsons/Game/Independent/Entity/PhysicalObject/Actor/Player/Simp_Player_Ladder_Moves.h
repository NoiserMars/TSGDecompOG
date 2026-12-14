#ifndef SIMP_PLAYER_LADDER_MOVES_H
#define SIMP_PLAYER_LADDER_MOVES_H

// Player ladder moves: mount from below / from a jump / from the top, rest, climb up, slide down and stop,
// dismount at the bottom or top.
#include "Simp_Moves.h"
#include "Asura_Maths.h"

class Asura_Attractor_Compiled;

// Shared ladder move. Starts on the ladder attractor in front of the player, holds the player's ladder marker
// against it, keeps the min/max heights allowed on it.
class Simp_Move_Ladder : public Simp_Move_Attractor {
public:
    Simp_Move_Ladder(Simp_Movement_System *pxParentSystem, unsigned int uHash);
    virtual ~Simp_Move_Ladder() {}
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    static bool AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor);
    // -1 with the stick pushed up, 1 pulled down, 0 otherwise.
    int GetStickDirection() const;
    // The owner as the player.
    Simp_ClientEntity_Player *GetPlayer() const;
    // Height of the nearest rung at or below the player's ladder marker, counted from the ladder's top.
    float GetRungHeight() const;
    // True if the buddy is in the way of a box below / above the player, or of getting onto the ladder.
    bool IsBuddyBelow() const;
    bool IsBuddyAbove() const;
    bool IsBuddyInTheWay() const;

    float m_fLowerHeightLimit;                  // 0xA8
    float m_fUpperHeightLimit;                  // 0xAC
};

// Getting onto a ladder from the ground.
class Simp_Move_LadderEnter : public Simp_Move_Ladder {
public:
    Simp_Move_LadderEnter(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Getting onto a ladder from a jump.
class Simp_Move_LadderEnterJump : public Simp_Move_Ladder {
public:
    Simp_Move_LadderEnterJump(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
};

// Resting on a ladder.
class Simp_Move_LadderRest : public Simp_Move_Ladder {
public:
    Simp_Move_LadderRest(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const { xVelocity = Asura_Maths::ZeroVector3; }
    virtual bool HasFinished() const;
    virtual unsigned int GetFidgetAnim() const;
};

// Climbing up a ladder, one anim loop at a time.
class Simp_Move_LadderClimbUp : public Simp_Move_Ladder {
public:
    Simp_Move_LadderClimbUp(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;

    float m_fDistanceMovedPerLoop;              // 0xB0
};

// Sliding down a ladder. Faster the longer the stick is held down.
class Simp_Move_LadderSlideDown : public Simp_Move_Ladder {
public:
    Simp_Move_LadderSlideDown(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool HasFinished() const;
    virtual void Finish();

    float m_fCurrentSpeedProportion;            // 0xB0
    int m_iSoundHandle;                         // 0xB4
};

// Stopping a slide down a ladder.
class Simp_Move_LadderSlideStop : public Simp_Move_Ladder {
public:
    Simp_Move_LadderSlideStop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Getting off a ladder at the bottom.
class Simp_Move_LadderExitBottom : public Simp_Move_Ladder {
public:
    Simp_Move_LadderExitBottom(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Getting off a ladder at the top.
class Simp_Move_LadderExitTop : public Simp_Move_Ladder {
public:
    Simp_Move_LadderExitTop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Getting onto a ladder from the top.
class Simp_Move_LadderEnterTop : public Simp_Move_Attractor {
public:
    Simp_Move_LadderEnterTop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    static bool AttractorCanBeUsed_Top(const Asura_Attractor_Compiled *const pxAttractor);
};

#endif
