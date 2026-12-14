#ifndef SIMP_BART_GRAPPLE_MOVES_H
#define SIMP_BART_GRAPPLE_MOVES_H

// Bart's grapple moves. Shared grapple base, plus the throw, throw-fall and fly moves.
#include "Simp_Moves.h"
#include "Simp_ClientEntity_Bart.h"
// Base for Bart's grapple moves. Finds the grapple attractor and faces it. Gravity is ignored while grappling.
class Simp_Bart_Move_Grapple : public Simp_Move {
public:
    Simp_Bart_Move_Grapple(Simp_Movement_System *pxParentSystem, unsigned int uHash)
        : Simp_Move(pxParentSystem, uHash)
    {
        m_bIgnoreGravity = true;
    }
    virtual ~Simp_Bart_Move_Grapple() {}
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    bool GetGrappleAttractorPosition(Asura_Vector_3 &xPosition) const;
    bool GetGrappleAttractorPosition(const Simp_ClientEntity_Bart *pxBart, Asura_Vector_3 &xPosition) const;
    void FaceGrappleAttractor();
};
// Grapple throw.
class Simp_Bart_Move_GrappleThrow : public Simp_Bart_Move_Grapple {
public:
    Simp_Bart_Move_GrappleThrow(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};
// Fall after a grapple throw.
class Simp_Bart_Move_GrappleThrowFall : public Simp_Bart_Move_Grapple {
public:
    Simp_Bart_Move_GrappleThrowFall(Simp_Movement_System *pxParentSystem);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
};
// Grapple flight to the attractor, with Bartman's looping grapple sound. Notices if Bart gets stuck on the way.
class Simp_Bart_Move_GrappleFly : public Simp_Bart_Move_Grapple {
public:
    Simp_Bart_Move_GrappleFly(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxStartMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual bool HasFinished() const;
    virtual void Finish();
    float m_fStuckTimer;                                             // 0x94
    float m_fLastDistanceToAttractorSquared;                         // 0x98
    int m_iBartmanGrappleSoundLoopHandle;                            // 0x9C looping sound handle
};
// Layout checks
typedef char SimpBartMoveGrappleSize[sizeof(Simp_Bart_Move_Grapple) == 148 ? 1 : -1];
typedef char SimpBartMoveGrappleThrowSize[sizeof(Simp_Bart_Move_GrappleThrow) == 148 ? 1 : -1];
typedef char SimpBartMoveGrappleThrowFallSize[sizeof(Simp_Bart_Move_GrappleThrowFall) == 148 ? 1 : -1];
typedef char SimpBartMoveGrappleFlySize[sizeof(Simp_Bart_Move_GrappleFly) == 160 ? 1 : -1];
typedef char SimpBartMoveGrappleFlyStuck[(unsigned)&((Simp_Bart_Move_GrappleFly *)0)->m_fStuckTimer == 148 ? 1 : -1];

#endif
