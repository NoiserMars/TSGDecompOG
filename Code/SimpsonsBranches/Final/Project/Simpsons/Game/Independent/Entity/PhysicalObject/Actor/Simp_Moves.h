#ifndef SIMP_MOVES_H
#define SIMP_MOVES_H
#include "Asura_Chunk_Attractors.h"
#include "Simp_PlayerEntityViews.h"
#include "Asura_Entity_Player.h"
#include "Asura_Physics_Object.h"
#include "Asura_Message.h"
#include "Simp_Movement_System.h"
#include "Asura_AnimationController_Animation.h"
#include "Axon_ActorViews.h"                       // Simp_ServerEntity_Actor (FindEntity, GetPhysicsObject)
#include "Simp_Message_Actor_BeginMeleeAttack.h"
#include "Axon_Project_Tactical_System.h"

class Simp_Msg_Move_Start;
class Asura_Sound_Event;
class Simp_Move;
class Asura_AnimationController_Animation;
class Asura_Message;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;
class Asura_Animation;
#include "Asura_Network.h"
// Move messages. A move request, plus the start payloads for moves that need more than a direction and a target.
class Simp_Msg_Move {
public:
    union { unsigned m_uMsgFlags; struct { unsigned m_bFromPlayerSystem:1, unused:31; }; };
};
class Simp_Msg_Move_Start : public Simp_Msg_Move {
public:
    unsigned m_uID;
    union { unsigned m_uStartFlags; struct { unsigned m_bForceAbort:1, m_bJumpDown:1, unusedStart:30; }; };
    Asura_Vector_3 m_xDirection, m_xTargetPosition;
};
class Simp_Msg_Move_DeathVolume_Start : public Simp_Msg_Move_Start {
public:
    int m_eType;
    Asura_Vector_3 m_xRespawn;
    float m_fRespawnOri;
};
class Simp_Msg_Move_Attractor_Start : public Simp_Msg_Move_Start {
public:
    unsigned m_uAttractorHandlerHash, m_uAttractorID;
};
class Simp_Msg_Move_Flung_Start : public Simp_Msg_Move_Start {
public:
    union { unsigned m_uFlungStartFlags; struct { unsigned m_bTarget:1, m_bCanStartFalling:1, unusedFlung:30; }; };
    Asura_Vector_3 m_xTarget;
};
// Start payload for the use and revive moves: the object to use, and whether to stay in place.
class Simp_Msg_Move_Usable_Start : public Simp_Msg_Move_Start {
public:
    unsigned int m_uUsableGuid;
    bool m_bDontMove;
};
// Finds an entity of class T by GUID, skipping destroyed and deleted entries.
template <class T> static inline T *FindMoveEntity(unsigned guid)
{
    T *entity;
    Asura_Hashed_Node<T> *node;
    if (guid == 999) return 0;
    for (node = T::s_xList.m_ppxHeadOfList[guid & (T::s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
        entity = node->m_pxObject;
        if (guid == entity->Guid)
            if (!((entity->m_uClassificationAndFlags >> 15) & 1))
                if (!node->m_bDeleted)
                    return entity;
    }
    return 0;
}
// True if a health value means dead.
// NOTE: deliberately written as <= so the NaN case behaves like the original.
static inline bool IsMoveHealthDead(float health) { return health <= 0.0f; }

// One actor move (walk, jump, punch, flinch, use, etc). Decides whether to start, plays its anim, supplies the
// actor's vel/pos/orientation while running, and names the moves that can follow it.
class Simp_Move {
public:
    Simp_Move(Simp_Movement_System *pxParent, unsigned uHash);
    bool IsVelocityBased() const { return m_bUseVelocity; }
    bool GetUseOwnerOri() const { return m_bUseOwnerOri; }
    virtual ~Simp_Move();
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual bool Start(const Simp_Msg_Move_Start *);
    virtual void StartAnim();
    virtual void Abort();
    virtual void SendStartMsg();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;
    virtual bool CanBeAborted() const;
    virtual unsigned GetFidgetAnim() const;
    virtual bool IsMeleeMove() const;
    virtual void Finish();
    static bool RemoveMovementOffsetFlagAnimation_Traverse(unsigned, Asura_AnimationController_Animation **, void *);
    static bool IsConsideredOnFloorForJump(const Asura_Physics_Object *physics);
    void SetOwnerPolysToIgnore(unsigned short usFlags);
    Simp_Move *GetNextMove();
    unsigned int GetHash() const;
    void ChangeAnim(unsigned uAnimID);
    void FinishMoveState();
    // Sets the moves that can follow this one.
    void SetNextMoves(unsigned int, ...);
    bool IsAtTargetPosition(bool) const;
    bool IsAtTargetOrientation(bool bRoughApproximation) const;
    void SetTargetPosAndOri(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient);
    Simp_Movement_System *m_pxParentSystem;     // 0x04
    Asura_Vector_3 m_xInitialPosition;          // 0x08
    Asura_Quat m_xInitialOrient;                // 0x14
    unsigned m_uHash;                           // 0x24 the move's hash
    Asura_Vector_3 m_xTargetPosition;           // 0x28
    Asura_Quat m_xTargetOrient;                 // 0x34
    Simp_Move **m_ppxNextMoves;                 // 0x44 moves that can follow
    unsigned m_uNextMoveCount;                  // 0x48
    Simp_Move *m_pxPrevMove;                    // 0x4C
    float m_fLifetimeTimer;                     // 0x50
    unsigned m_uAnimID, m_uAnimFlags, m_uAnimPriority;                  // 0x54
    float m_fAnimTweenInDuration, m_fAnimTweenOutDuration, m_fAnimStartTime,
          m_fAnimEndTime, m_fAnimWeight, m_fAnimDuration;              // 0x60
    unsigned m_uControllerGroupHash, m_uControllerAnimationHash;        // 0x78
    float m_fMovementSpeed, m_fMovementTimer, m_fAbortTimer;            // 0x80
    union {                                                             // 0x8C
        unsigned m_uAllMoveFlags;
        struct {
            unsigned m_bIgnoreGravity:1, m_bUseVelocity:1, m_bAlwaysCheckNextMoves:1,
                m_bResetPosing:1, m_bAllowPosing:1, m_bAnimatedTween:1,
                m_bHoldAnimAtEnd:1, m_bWaitForAnim:1, m_bUseOwnerOri:1,
                m_bCanStartFalling:1, m_bSecondaryAnim:1, m_bLoopAnim:1,
                m_bUseAnimDuration:1, m_bUsingActualHashID:1, m_bPreventTarget:1,
                m_bPreventWeapon:1, m_bPreventFire:1, m_bFinished:1,
                m_bTargetPosAndOriSet:1, m_bReachedTargetPos:1, m_bReachedTargetOri:1,
                m_bChangedPolysToIgnore:1, m_bMirrorAnim:1,
                m_bUpdateControlDataFromVelocity:1, m_bSetYOrientOnFinish:1,
                m_bAllowReentry:1, m_bAllowMultipleInstances:1, m_uUnusedMoveFlags:5;
        };
    };
    unsigned short m_usInitialPolysToIgnore;    // 0x90
};

// Light-hit flinch.
class Simp_Move_LightFlinch : public Simp_Move {
public:
    Simp_Move_LightFlinch(Simp_Movement_System *parent);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void Finish();
    Asura_Sound_Event *m_pxSoundEvent;
};
// Medium-hit flinch.
class Simp_Move_MediumFlinch : public Simp_Move {
public:
    Simp_Move_MediumFlinch(Simp_Movement_System *parent);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void Finish();
    Asura_Sound_Event *m_pxSoundEvent;
};
// Entering a death volume. The actor then gets put back at the volume's respawn point.
class Simp_Move_DeathVolume : public Simp_Move {
public:
    Simp_Move_DeathVolume(Simp_Movement_System *parent);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *message);
    virtual void Abort();
    virtual void SendStartMsg();
    virtual bool HasFinished() const;
    virtual void Finish();
    int m_eType;
    Asura_Vector_3 m_xRespawn;
    float m_fRespawnOri;
    bool m_bHasDropped;                     // 0xA8
};
// Heavy-hit flinch. This one moves the actor.
class Simp_Move_HeavyFlinch : public Simp_Move {
public:
    // The move's hash.
    static unsigned int GetClassHash() { return 0xdf352b2fu; }   // "Simp_Move_HeavyFlinch"
    Simp_Move_HeavyFlinch(Simp_Movement_System *parent);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void GetVelocity(Asura_Vector_3 &velocity) const;
    virtual bool HasFinished() const;
    virtual void Finish();
    Asura_Vector_3 m_xCurrentPosition;  // 0x94
    Asura_Vector_3 m_xPreviousPosition;  // 0xA0
    Asura_Sound_Event *m_pxSoundEvent;             // 0xAC
};
// Landing after a knockdown.
class Simp_Move_KnockdownLand : public Simp_Move {
public:
    // The move's hash.
    static unsigned int GetClassHash() { return 0xc58789f9u; }   // "Simp_Move_KnockdownLand"
    Simp_Move_KnockdownLand(Simp_Movement_System *parent);
    virtual bool Start(const Simp_Msg_Move_Start *message);
    virtual void Finish();
};
// Lying dazed after a knockdown.
class Simp_Move_KnockdownDazed : public Simp_Move {
public:
    // The move's hash.
    static unsigned int GetClassHash() { return 0xeaf926aeu; }   // "Simp_Move_KnockdownDazed"
    Simp_Move_KnockdownDazed(Simp_Movement_System *parent);
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual Simp_Move *Update();
    virtual void Abort();
    virtual bool HasFinished() const;
    virtual void Finish();
    bool m_bNoHealthDaze, m_bMessageDaze;        // 0x92, in the base's tail padding
};
// Getting up after a knockdown.
class Simp_Move_KnockdownGetUp : public Simp_Move {
public:
    // The move's hash.
    static unsigned int GetClassHash() { return 0xeb252a23u; }
    Simp_Move_KnockdownGetUp(Simp_Movement_System *parent);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual bool Start(const Simp_Msg_Move_Start *data);
    virtual void Finish();
};
// Base for attractor-bound moves. Lines the actor up with the attractor and gives the movement along it.
class Simp_Move_Attractor : public Simp_Move {
public:
    Simp_Move_Attractor(Simp_Movement_System *parent, unsigned hash);
    virtual ~Simp_Move_Attractor() {}
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void SendStartMsg();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;
    virtual void Finish();
    virtual bool CanJumpExitUp() const;
    void SetPendingAttractor(unsigned id);
    Asura_Attractor_Compiled *GetPendingAttractor() const;
    Asura_Attractor_Compiled *GetAttractor() const;
    void ApplyAttractorVelocityCorrection(Asura_Vector_3 &xVelocity) const;
    void GetOrientOppositeAttractor(Asura_Matrix_3x3 &xOrient) const;
    void AlignMarkerWithAttractor(unsigned int marker, const Asura_Matrix_3x3 &orient, Asura_Vector_3 start, Asura_Vector_3 &position) const;
    unsigned m_uAttractorHandlerHash, m_uAttractorID, m_uPendingAttractorID,
             m_uOffsetMarkerID;
    union {                                 // 0xA4
        unsigned m_uAttractorMoveFlags;
        struct {
            unsigned m_bCorrectToAttractorLine:1, m_bOrientationOppositeAttractor:1, m_bLockCameraBehindPlayer:1,
                m_uUnusedAttractorMoveFlags:29;
        };
    };
};
// Using an object. Moves the actor to the object's use position, then plays the use animation.
class Simp_Move_Use : public Simp_Move {
public:
    Simp_Move_Use(Simp_Movement_System *parent);
    virtual ~Simp_Move_Use() {}
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void Abort();
    virtual void SendStartMsg();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetPosition(Asura_Vector_3 &xPosition) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;
    virtual void Finish();
    unsigned m_uUsable;
    float m_fTimeToOrigin;
    Asura_Vector_3 m_xPosAtStart;
    float m_fOriAtStart;
    bool m_bReachedOrigin, m_bDontMove;
};
// Reviving the buddy.
class Simp_Move_ReviveBuddy : public Simp_Move {
public:
    Simp_Move_ReviveBuddy(Simp_Movement_System *parent);
    virtual ~Simp_Move_ReviveBuddy() {}
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void SendStartMsg();
    virtual bool HasFinished() const;
    virtual void Finish();
    unsigned m_uBuddyGuid;
};
// Base for the melee attacks. Sends the begin and end melee messages with the attack's data.
class Simp_Move_Melee : public Simp_Move {
public:
    Simp_Move_Melee(Simp_Movement_System *parent, unsigned hash);
    virtual ~Simp_Move_Melee() {}
    virtual void Abort();
    virtual Simp_Move *Update();
    virtual bool IsMeleeMove() const { return true; }
    virtual void Finish();
    virtual void FillInBeginMeleeMessageData(Simp_Message_Actor_BeginMeleeAttack *data);
    void EndMoveMelee();
    bool m_bEndMeleeMessageNeeded;              // 0x92
};
// Flung through the air, optionally at a target.
class Simp_Move_Flung : public Simp_Move {
public:
    // The move's hash.
    static unsigned int GetClassHash() { return 0xe366da00u; }   // "Simp_Move_Flung"
    Simp_Move_Flung(Simp_Movement_System *parent);
    virtual bool ShouldStart(const Simp_Msg_Move_Start *);
    virtual Simp_Move *Update();
    virtual bool Start(const Simp_Msg_Move_Start *pxStartMsg);
    virtual void SendStartMsg();
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;
    bool m_bTarget;
    Asura_Vector_3 m_xTarget;
};
// Layout checks
typedef char MovesBaseSize[sizeof(Simp_Move)==148?1:-1];
typedef char MovesMeleeFlag[(unsigned long)&((Simp_Move_Melee*)0)->m_bEndMeleeMessageNeeded==146?1:-1];
typedef char MovesAttractorSize[sizeof(Simp_Move_Attractor)==168?1:-1];
typedef char MovesHeavySound[(unsigned long)&((Simp_Move_HeavyFlinch*)0)->m_pxSoundEvent==172?1:-1];
typedef char MovesUseReached[(unsigned long)&((Simp_Move_Use*)0)->m_bReachedOrigin==172?1:-1];
typedef char MovesHeavyFlinchVector[(unsigned long)&((Simp_Move_HeavyFlinch*)0)->m_xCurrentPosition==148?1:-1];
typedef char MovesHeavyFlinchSound[(unsigned long)&((Simp_Move_HeavyFlinch*)0)->m_pxSoundEvent==172?1:-1];
typedef char MovesDazedFlag[(unsigned long)&((Simp_Move_KnockdownDazed*)0)->m_bNoHealthDaze==146?1:-1];
typedef char MovesParentOffset[(unsigned long)&((Simp_Move*)0)->m_pxParentSystem==4?1:-1];
typedef char MovesFlagsOffset[(unsigned long)&((Simp_Move*)0)->m_uAllMoveFlags==140?1:-1];
typedef char MovesNextOffset[(unsigned long)&((Simp_Move*)0)->m_ppxNextMoves==68?1:-1];
typedef char MovesOwnerOffset[(unsigned long)&((Simp_Movement_System*)0)->m_pxOwner==48?1:-1];
typedef char MovesActorFlagsOffset[(unsigned long)&((Simp_ClientEntity_Actor*)0)->m_uFlags==96?1:-1];
typedef char MovesDeathFlag[(unsigned long)&((Simp_Move_DeathVolume*)0)->m_bHasDropped==168?1:-1];
typedef char MovesMessageSize[sizeof(Asura_Message)==32?1:-1];
typedef char MovesStartMessageSize[sizeof(Simp_Msg_Move_Start)==36?1:-1];
typedef char MovesFlungMessageSize[sizeof(Simp_Msg_Move_Flung_Start)==52?1:-1];
typedef char MovesPlayerTurnOffset[(unsigned long)&((Simp_ClientEntity_Player*)0)->m_fControlSpeed==404?1:-1];
#endif
