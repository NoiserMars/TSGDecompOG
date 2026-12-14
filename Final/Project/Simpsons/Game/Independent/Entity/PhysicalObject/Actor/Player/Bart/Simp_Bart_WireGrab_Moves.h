#ifndef SIMP_BART_WIREGRAB_MOVES_H
#define SIMP_BART_WIREGRAB_MOVES_H

// Bart wire grab moves (as Bartman, hanging by his wire grab marker): mount from a jump, idle, slide forward,
// stop, turn round, drop off.
#include "Simp_Moves.h"

class Asura_Attractor_Compiled;

// Shared wire grab move. Needs the Bartman upgrade; starts on the wire attractor, holding his wire grab marker.
// Keeps the Bartman costume and wire grab object out. Finishes at either end of the wire.
class Simp_Bart_Move_WireGrab : public Simp_Move_Attractor {
public:
    Simp_Bart_Move_WireGrab(Simp_Movement_System *pxParentSystem, unsigned int uHash);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    // True if the wire grab object sparks during the move.
    virtual bool MoveDisplaysSparks() { return false; }
    virtual bool HasFinished() const;
    // Sort for cached wire attractors. One containing the wire grab marker comes first, then whichever is nearer
    // its axis.
    static int WireGrabSortCallback(const void *pxA, const void *pxB);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual Simp_Move *Update();
    virtual void Abort();
    virtual void Finish();
    // Orientation along the wire, facing the way Bart faces.
    void GetTargetOrient(Asura_Matrix_3x3 &xOrient);
    // Stick tests: pushed forward, hard left, hard right, pushed at all.
    bool IsPushingForward() const;
    bool IsPushingLeft() const;
    bool IsPushingRight() const;
    bool IsPushingStick() const;

    Asura_Vector_3 m_xAttractorPos;                 // 0xA8 marker's point on the wire
    Asura_Vector_3 m_xAttractorDir;                 // 0xB4 wire direction Bart faces along
};
typedef char SimpBartMoveWireGrabSize[sizeof(Simp_Bart_Move_WireGrab) == 0xc0 ? 1 : -1];

// Catches the wire from a jump. Bart gets pulled onto it over the move's animation.
class Simp_Bart_Move_WireGrab_Mount : public Simp_Bart_Move_WireGrab {
public:
    Simp_Bart_Move_WireGrab_Mount(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual Simp_Move *Update();
    virtual bool HasFinished() const;
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const { Simp_Move_Attractor::GetVelocity(xVelocity); }

    float m_fCheckNextMovesTimer;                   // 0xC0
};
typedef char SimpBartMoveWireGrabMountSize[sizeof(Simp_Bart_Move_WireGrab_Mount) == 0xc4 ? 1 : -1];

// Hanging on the wire.
class Simp_Bart_Move_WireGrab_Idle : public Simp_Bart_Move_WireGrab {
public:
    Simp_Bart_Move_WireGrab_Idle(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool HasFinished() const;
    virtual unsigned int GetFidgetAnim() const;
};

// Slides forward along the wire (with its sound) while the stick is pushed and the way ahead is clear.
class Simp_Bart_Move_WireGrab_Forward : public Simp_Bart_Move_WireGrab {
public:
    Simp_Bart_Move_WireGrab_Forward(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void Finish();
    virtual Simp_Move *Update();
    virtual bool HasFinished() const;
    virtual bool MoveDisplaysSparks() { return true; }
    // True if Bart's box, moved ahead of him, hits nothing.
    bool IsForwardClear() const;

    int m_iMoveForwardSoundHandle;                  // 0xC0
};
typedef char SimpBartMoveWireGrabForwardSize[sizeof(Simp_Bart_Move_WireGrab_Forward) == 0xc4 ? 1 : -1];

// Stopping on the wire.
class Simp_Bart_Move_WireGrab_Stop : public Simp_Bart_Move_WireGrab {
public:
    Simp_Bart_Move_WireGrab_Stop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};

// Turn round on the wire, to the left.
class Simp_Bart_Move_WireGrab_Turn_Left : public Simp_Bart_Move_WireGrab {
public:
    Simp_Bart_Move_WireGrab_Turn_Left(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool MoveDisplaysSparks() { return true; }
};

// Turn round on the wire, to the right.
class Simp_Bart_Move_WireGrab_Turn_Right : public Simp_Bart_Move_WireGrab {
public:
    Simp_Bart_Move_WireGrab_Turn_Right(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool MoveDisplaysSparks() { return true; }
};

// Drops off the wire.
class Simp_Bart_Move_WireGrab_ExitDrop : public Simp_Move {
public:
    Simp_Bart_Move_WireGrab_ExitDrop(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    // True if the stick is pulled hard back.
    bool IsPullingBack() const;
};
typedef char SimpBartMoveWireGrabExitDropSize[sizeof(Simp_Bart_Move_WireGrab_ExitDrop) == 0x94 ? 1 : -1];

#endif
