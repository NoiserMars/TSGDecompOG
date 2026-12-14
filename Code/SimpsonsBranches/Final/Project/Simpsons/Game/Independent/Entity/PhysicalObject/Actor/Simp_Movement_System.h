#ifndef SIMP_MOVEMENT_SYSTEM_H
#define SIMP_MOVEMENT_SYSTEM_H
#include "Asura_List.h"
#include "Asura_TemplateHashTree.h"
class Simp_ClientEntity_Actor;
class Simp_Move;
class Simp_Msg_Move_Start;
class Asura_Message;
class Asura_Attractor_Compiled;

//-----------------------------------------------------------------------------
// Purpose: An actor's moves. Every move it can make (by hash), runs the current one. Keeps the resulting
// movement, a pending move message and a cache of up to sixteen nearby attractors.
//-----------------------------------------------------------------------------
class Simp_Movement_System {
public:
    Simp_Movement_System(Simp_ClientEntity_Actor *pxOwner);
    virtual ~Simp_Movement_System();
    bool HandleMessage(const Asura_Message *pxMessage);
    void Reset();
    void GetAnimEndPosition(Asura_Vector_3 &xEndPos, unsigned int uAnimID, const Asura_Vector_3 &xPosition,
                            const Asura_Matrix_3x3 &xOrientation, float fEndTime);
    static void _AttractorMove_CacheCallback(void *pData, const Asura_Attractor_Compiled *const pxAttractor);
    bool GetCachedAttractors(unsigned int uTypeHash, bool (*pfnFilterCallback)(const Asura_Attractor_Compiled *const),
                             int (*pfnCompareCallback)(const void *, const void *),
                             const Asura_Attractor_Compiled ***pppxAttractors, unsigned int *puAttractorCount) const;
    const Asura_Attractor_Compiled *GetBestCachedAttractor(unsigned int uTypeHash,
                                                           bool (*pfnFilterCallback)(const Asura_Attractor_Compiled *const),
                                                           int (*pfnCompareCallback)(const void *, const void *)) const;
    static Simp_ClientEntity_Actor *GetCallbackActor();
    Asura_List<Simp_Move> m_xInitialMoveList;                   // 0x04
    Asura_TemplateHashTree<Simp_Move *> m_xMasterMoveTree;      // 0x18 every move, by hash
    Simp_ClientEntity_Actor *m_pxOwner;                         // 0x30
    Simp_Move *m_pxCurrentMove;                                 // 0x34
    Asura_Vector_3 m_xMovePosition;                             // 0x38
    Asura_Vector_3 m_xMoveVelocity;                             // 0x44
    Asura_Matrix_3x3 m_xMoveOrientation;                        // 0x50
    bool m_bUpdatingCurrentMove;                                // 0x74
    Asura_Message *m_pxPendingMoveMessage;                      // 0x78
    unsigned int m_uNumCachedAttractors;                        // 0x7C
    mutable Asura_Attractor_Compiled *m_apxCachedAttractors[16]; // 0x80
    Simp_ClientEntity_Actor *GetOwner() const { return m_pxOwner; }
    void AddInitialMove(Simp_Move *pxMove);
    void Update();
    // Adds a move to the master tree. Every move's ctor calls it.
    void AddMove(Simp_Move *pxMove);
    Simp_Move *GetMove(unsigned int uHash);
    Simp_Move *GetCurrentMove();
    bool IsMoveInProgress() const { return m_pxCurrentMove != 0; }
    // Position, velocity and orientation the current move produced.
    const Asura_Vector_3 &GetMovePosition() const { return m_xMovePosition; }
    const Asura_Vector_3 &GetMoveVelocity() const { return m_xMoveVelocity; }
    const Asura_Matrix_3x3 &GetMoveOrientation() const { return m_xMoveOrientation; }
    unsigned GetOwnerGuid() const;
    // Stops the current move. Returns true if one was running.
    bool AbortCurrentMove(bool bForce);
private:
    void StartMove(Simp_Move *pxMove, const Simp_Msg_Move_Start *pxStartMsg);
};
// Layout checks
typedef char SimpMovementSystemSize[sizeof(Simp_Movement_System) == 192 ? 1 : -1];
#define MOVE_SYSTEM_OFFSET(field, offset) \
    typedef char MovementOffset_##field[(unsigned)&((Simp_Movement_System *)0)->field == offset ? 1 : -1]
MOVE_SYSTEM_OFFSET(m_xInitialMoveList, 4);
MOVE_SYSTEM_OFFSET(m_xMasterMoveTree, 24);
MOVE_SYSTEM_OFFSET(m_pxOwner, 48);
MOVE_SYSTEM_OFFSET(m_pxCurrentMove, 52);
MOVE_SYSTEM_OFFSET(m_xMovePosition, 56);
MOVE_SYSTEM_OFFSET(m_xMoveVelocity, 68);
MOVE_SYSTEM_OFFSET(m_xMoveOrientation, 80);
MOVE_SYSTEM_OFFSET(m_bUpdatingCurrentMove, 116);
MOVE_SYSTEM_OFFSET(m_pxPendingMoveMessage, 120);
MOVE_SYSTEM_OFFSET(m_uNumCachedAttractors, 124);
MOVE_SYSTEM_OFFSET(m_apxCachedAttractors, 128);
#undef MOVE_SYSTEM_OFFSET
#endif
