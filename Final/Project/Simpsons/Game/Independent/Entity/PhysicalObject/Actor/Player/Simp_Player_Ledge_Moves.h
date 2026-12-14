#ifndef SIMP_PLAYER_LEDGE_MOVES_H
#define SIMP_PLAYER_LEDGE_MOVES_H

// Player ledge moves: grab from a jump, from the top or from a wall climb; hang, climb up, shuffle, turn
// corners.
#include "Simp_Moves.h"

class Asura_Attractor_Compiled;

// Shared ledge move. Starts on the nearest ledge attractor in front of the player whose edge the player faces,
// and hangs from it by the hand marker.
class Simp_Move_Ledge : public Simp_Move_Attractor {
public:
    Simp_Move_Ledge(Simp_Movement_System *pxParentSystem, unsigned int uHash)
        : Simp_Move_Attractor(pxParentSystem, uHash)
    {
        m_uOffsetMarkerID = 0xe827a5f5;   // "ledgegrab"
        m_bLockCameraBehindPlayer = true;
    }
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    // Player's movement stick.
    void GetMovementStick(Asura_Vector_2 &xInput) const;
    static bool AttractorCanBeUsed_Front(const Asura_Attractor_Compiled *const pxAttractor);
    static bool AttractorCanBeUsed_Top(const Asura_Attractor_Compiled *const pxAttractor);
    // Position and orientation that hang the player's hand marker from the attractor.
    void GetHangPositionAndOrientation(Asura_Vector_3 &xPosition, Asura_Matrix_3x3 &xOrientation);
};

// Grabbing a ledge while jumping or falling.
class Simp_Move_LedgeEnterJump : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeEnterJump(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);

    float m_fCheckNextMovesTimer;           // 0xA8
};

// Stepping down onto a ledge from above.
class Simp_Move_LedgeEnterTop : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeEnterTop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual void Finish();

    Asura_Vector_3 m_xPositionAdjustment;   // 0xA8
    Asura_Quat m_xOrientationAdjustment;    // 0xB4
};

// Grabbing a ledge at the top of a wall climb.
class Simp_Move_LedgeEnterWallClimb : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeEnterWallClimb(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Hanging from a ledge.
class Simp_Move_LedgeRest : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeRest(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual bool CanBeAborted() const { return true; }
    virtual unsigned int GetFidgetAnim() const;
    virtual void Finish();
};

// Climbing up from a ledge.
class Simp_Move_LedgeExitTop : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeExitTop(Simp_Movement_System *pxParentSystem);
    // True if the stick is pushed up.
    bool IsPushingUp() const;
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
};

// Shuffling left or right along a ledge.
class Simp_Move_LedgeMove : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeMove(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual bool CanBeAborted() const { return true; }
    // True if the stick asks to move along the ledge. Picks the direction and its animation.
    bool IsInputCorrect();
    bool CanMove(const Asura_Attractor_Compiled *pxAttractor) const;
    // True if the buddy is beside the player, on the side the offset points to.
    bool IsBuddyBeside(float fSide) const;

    bool m_bLeft;                           // 0xA8
    bool m_bShouldFinish;                   // 0xA9
};

// Turning a ledge corner onto the next ledge.
class Simp_Move_LedgeCorner : public Simp_Move_Ledge {
public:
    Simp_Move_LedgeCorner(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool CanBeAborted() const { return false; }
    // True if the stick asks to turn the corner. Picks the direction and its animation.
    bool IsInputCorrect();
    // True if the buddy is where the turn animation ends, or beside the player.
    bool IsTurnBlocked(unsigned int uAnimID, float fSide) const;
    static bool AttractorCanBeUsed_CornerLeft(const Asura_Attractor_Compiled *const pxAttractor);
    static bool AttractorCanBeUsed_CornerRight(const Asura_Attractor_Compiled *const pxAttractor);
    static bool AttractorCanBeUsed_Corner(const Asura_Attractor_Compiled *const pxAttractor, bool bLeft);

    bool m_bLeft;                           // 0xA8
};

#endif
