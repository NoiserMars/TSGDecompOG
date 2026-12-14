#ifndef SIMP_SERVERACTOR_LARDLAD_H
#define SIMP_SERVERACTOR_LARDLAD_H
#include "Axon_ActorViews.h"

class Asura_Physics_Object;
class Asura_Collision_Box;
class Simp_ServerEntity_Interactive;

// Lard Lad's physics objects and collision boxes.
enum Simp_LardLad_PhysicsObject {
    SIMP_LARDLAD_PHYSICSOBJECT_HEAD,
    SIMP_LARDLAD_PHYSICSOBJECT_BODY,
    SIMP_LARDLAD_NUM_PHYSICSOBJECTS
};
enum Simp_LardLad_CollisionObject {
    SIMP_LARDLAD_COLLISIONOBJECT_FLAP0,
    SIMP_LARDLAD_COLLISIONOBJECT_FLAP1,
    SIMP_LARDLAD_COLLISIONOBJECT_FLAP2,
    SIMP_LARDLAD_COLLISIONOBJECT_HEAD,
    SIMP_LARDLAD_COLLISIONOBJECT_BODY,
    SIMP_LARDLAD_NUM_COLLISIONOBJECTS
};
#define SIMP_LARDLAD_NUM_FLAPS 3

// What a hatch is doing.
enum Simp_LardLad_FlapState {
    SIMP_LARDLAD_FLAP_CLOSED,
    SIMP_LARDLAD_FLAP_OPENING,
    SIMP_LARDLAD_FLAP_OPEN,
    SIMP_LARDLAD_FLAP_CLOSING,
    SIMP_LARDLAD_FLAP_KILLED
};

// Server-side Lard Lad boss. Three Lard Lad hatches, each a lift entity linked to one of its markers, with its
// own collision object. Hit hatch opens and uncovers a switch; using the switch kills the hatch. Also head and
// body collision objects, pushes actors that touch it, fires its eye lasers.
class Simp_ServerActor_LardLad : public Simp_ServerActor_NPC {
public:
    Simp_ServerActor_LardLad(unsigned int uGuid);
    virtual ~Simp_ServerActor_LardLad();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    void CreateHeadAndBodyCollisionObjects();
    bool CreateCollisionObjectForFlap(unsigned int uGuid, int iFlap);
    void CreateFlapsAndCollisionObjects();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void PostLoadInitialise();
    void CheckCollisiontReport() const;
    virtual void Update();
    void MoveSwitchIntoPosition(Simp_ServerEntity_Interactive *pxSwitch, int iFlap);
    void ForcePlayerAwayFromFlap(int iFlap);
    void StartEyeGlow();
    void StopEyeGlow();
    void FireLaser(const Asura_Vector_3 xDestination);
    void SwitchOnShovers();
    void SwitchOffShovers();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMessage);
    unsigned int GetKilledFlapCount();
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage);
    void SetNextFlapAsTargetable();
    // Guid a hatch was saved with (999 for none).
    unsigned int GetFlapGuid(int iFlap) const { return m_auFlapGuids[iFlap]; }

    // One hatch: its entity, its collision object's physics object, hinge angle, state and a timer.
    struct Flap {
        unsigned int m_uGuid;                                   // 0x00
        Asura_Physics_Object *m_pxPhysicsObject;                // 0x04
        float m_fAngle;                                         // 0x08
        int m_iState;                                           // 0x0C
        float m_fTimer;                                         // 0x10
    };
    Flap m_xFlaps[SIMP_LARDLAD_NUM_FLAPS];                      // 0x1DC
    unsigned int m_uSwitchGuid;                                 // 0x218
    unsigned int m_uFlapOpenState;                              // 0x21C
    unsigned int m_uSwitchInUseState;                           // 0x220
    unsigned int m_uFlapHitCount;                               // 0x224
    Asura_Physics_Object *m_pxPhysicsObjects[SIMP_LARDLAD_NUM_PHYSICSOBJECTS];      // 0x228
    unsigned int m_uCurrentSelectedTargetGuid;                  // 0x230
    bool m_bDialogueHatch1Played;                               // 0x234
    Asura_Collision_Box *m_pxCollisionObjects[SIMP_LARDLAD_NUM_COLLISIONOBJECTS];   // 0x238
    unsigned int m_uDonutGuid;                                  // 0x24C
    unsigned int m_auFlapGuids[SIMP_LARDLAD_NUM_FLAPS];         // 0x250
    float m_fCollisionCheckTimer;                               // 0x25C
    bool m_bShoversOn;                                          // 0x260
    float m_fNextFlapTimer;                                     // 0x264
    unsigned int m_uUnused268;                                  // 0x268
    unsigned int m_uUnused26C;                                  // 0x26C
};
// Layout checks
typedef char SimpServerActorLardLadFlapsOffset[(unsigned)&((Simp_ServerActor_LardLad *)0)->m_xFlaps == 476 ? 1 : -1];
typedef char SimpServerActorLardLadSwitchOffset[
    (unsigned)&((Simp_ServerActor_LardLad *)0)->m_uSwitchGuid == 536 ? 1 : -1];
typedef char SimpServerActorLardLadTimerOffset[
    (unsigned)&((Simp_ServerActor_LardLad *)0)->m_fNextFlapTimer == 612 ? 1 : -1];
typedef char SimpServerActorLardLadSize[sizeof(Simp_ServerActor_LardLad) == 732 ? 1 : -1];

#endif
