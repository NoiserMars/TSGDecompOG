#ifndef SIMP_PLAYER_POLE_MOVES_H
#define SIMP_PLAYER_POLE_MOVES_H

// Player pole moves: mount from below or from a jump, rest, climb up, slide down and stop, turn round the pole
// either way, dismount at the bottom.
#include "Simp_Moves.h"
#include "Asura_Maths.h"

class Asura_Attractor_Compiled;
class Simp_ClientEntity_Player;

// Shared pole move. Starts on the pole attractor next to the player's pole marker and keeps the heights the
// player is allowed to be between on it.
class Simp_Move_Pole : public Simp_Move_Attractor {
public:
    Simp_Move_Pole(Simp_Movement_System *pxParentSystem, unsigned int uHash);
    virtual ~Simp_Move_Pole() {}
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    // True if the player can jump off the top of the pole.
    virtual bool CanJumpExitUp() const { return false; }
    static bool AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor);
    // True if the stick is pushed well up/down/left/right. False with no player or the stick barely moved.
    // The owner as the player.
    inline Simp_ClientEntity_Player *GetPlayer() const;
    inline bool IsStickPushedUp() const;
    inline bool IsBuddyInTheWay(float fHeight) const;
    // True if the buddy is in the way of the player climbing up.
    bool IsBuddyAbove() const;
    inline bool IsStickPushedDown() const;
    inline bool IsStickPushedLeft() const;
    inline bool IsStickPushedRight() const;

    float m_fLowerHeightLimit;                  // 0xA8
    float m_fUpperHeightLimit;                  // 0xAC
};

// Getting onto a pole from the ground.
class Simp_Move_Pole_EnterBottom : public Simp_Move_Pole {
public:
    Simp_Move_Pole_EnterBottom(Simp_Movement_System *pxParentSystem, unsigned int uHash);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
};

// Getting onto a pole from a jump.
class Simp_Move_Pole_EnterJump : public Simp_Move_Pole_EnterBottom {
public:
    Simp_Move_Pole_EnterJump(Simp_Movement_System *pxParentSystem);
};

// Resting on a pole.
class Simp_Move_Pole_Rest : public Simp_Move_Pole {
public:
    Simp_Move_Pole_Rest(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual unsigned int GetFidgetAnim() const;
};

// Climbing up a pole.
class Simp_Move_Pole_ClimbUp : public Simp_Move_Pole {
public:
    Simp_Move_Pole_ClimbUp(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
};

// Sliding down a pole.
class Simp_Move_Pole_SlideDown : public Simp_Move_Pole {
public:
    Simp_Move_Pole_SlideDown(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual bool HasFinished() const;
    virtual void Finish();

    int m_iSlideSoundID;                        // 0xB0 sliding sound, -1 when none is playing
};

// Stopping a slide down a pole.
class Simp_Move_Pole_SlideStop : public Simp_Move_Pole {
public:
    Simp_Move_Pole_SlideStop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Turning left round a pole.
class Simp_Move_Pole_TurnLeft : public Simp_Move_Pole {
public:
    Simp_Move_Pole_TurnLeft(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
};

// Turning right round a pole.
class Simp_Move_Pole_TurnRight : public Simp_Move_Pole {
public:
    Simp_Move_Pole_TurnRight(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
};

// Getting off a pole at the bottom.
class Simp_Move_Pole_ExitBottom : public Simp_Move_Pole {
public:
    Simp_Move_Pole_ExitBottom(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Layout checks
typedef char SimpMovePoleSize[sizeof(Simp_Move_Pole) == 0xB0 ? 1 : -1];

#endif
