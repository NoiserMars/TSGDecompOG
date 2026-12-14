#ifndef AXON_PROJECT_TACTICAL_SYSTEM_H
#define AXON_PROJECT_TACTICAL_SYSTEM_H

#include "Asura_Vector_3.h"
class Asura_Euler_3;
class Asura_Matrix_3x3;
class Asura_Chunk_Stream;
class Axon_Project_Brain;
//-----------------------------------------------------------------------------
// Purpose: AI actor's tactical system. Steering around nearby actors, closest-guid cache, telling nearby allies
//          about a target, rotating the actor. Tracks which targets are under attack; holds the AI melee and
//          timing constants.
//-----------------------------------------------------------------------------
class Axon_Project_Tactical_System {
public:
    Axon_Project_Tactical_System(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Tactical_System();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    void PerFrameUpdate(const float fTimeslice);
    bool AddAvoidanceSteering(Asura_Vector_3 &xCurrentVelocity, const bool bAlwaysAvoidClosestActor);
    bool IsAvoidancePathOK(const Asura_Vector_3 &xCurrentVelocity, const bool bTurnDirClockwise, float fAngle);
    void CacheClosestGuids();
    void InformNearbyAlliesAboutTarget(const unsigned int uTargetGuid, const int iSenseType) const;
    static void RegisterTargetBeingAttacked(const unsigned int uTargetGuid, const float fTime);
    static void UnregisterTargetBeingAttacked(const unsigned int uTargetGuid);
    static bool IsTargetBeingAttacked(const unsigned int uTargetGuid);
    static void UpdateTargetBeingAttackedTimers();
    static void AllocateStaticArrays();
    static void DeleteStaticArrays();
    static const float s_fMeleeRange;
    static const float s_fMeleeHeight;
    static const float s_fMeleeAttackAngle;
    static const float s_fMeleeRangeSq;
    static const float s_fMobReaquireRangeSq;
    static const float s_fBlockingTime;
    static const float s_fMobMeleePauseTime;
    static const float s_fMobRangedPauseTime;
    static const float s_fMobBuildRepairPauseTime;
    static const float s_fRouteRefreshDistance;
    static const float s_fUnableToMoveDuration;
    static const float s_fTooFarFromWaypointsSq;
    static float s_fKnockdownDazedTimerNormal;
    static float s_fLadderPositionThreshold;
    static float s_fJumpPositionThreshold;
    static float s_fSwitchTargetTime;
    static float s_fRangeSqToInformAllies;
    static int s_iGruntMaxAttackers;
    static unsigned int *s_puTargetsBeingAttacked;
    static float *s_pfBeingAttackedTimers;
    static int s_iNumTargetGuids;
    static bool s_bGruntCheckNearbyThreats;
    static const float s_fPausePeriodFromSoundThreat;
    static const float s_fPausePeriodFromVisionThreat;
    static const float s_fDefaultReachedTargetRange;
    void RotateToDirection(const Asura_Vector_3 &xDirection, const float fTimeslice, const float fRotationsPerSec) const;
    void RotateToOrientation(const Asura_Matrix_3x3 &xFinalOri, const float fTimeslice, const float fRotationsPerSec) const;
    void RotateToOrientation(const Asura_Euler_3 &xFinalEuler, const float fTimeslice, const float fRotationsPerSec) const;

    Axon_Project_Brain *m_pxBrain;                          // 0x04
    union {
        unsigned int m_uFlags;                              // 0x08
        struct {
            unsigned int m_bUseCharAvoid:1, m_bLastLOSTestPassed:1, m_bLastWaypointSpaceTestPassed:1,
                m_bLastTurnDirClockwise:1, SpareBits_TacticalFlags:28;
        };
    };
    float m_fCacheUpdateTimer;                              // 0x0C
    unsigned int m_auCloseGuids[16];                        // 0x10
    int m_iNumCloseGuids;                                   // 0x50
    Asura_Vector_3 m_xLastLOSTestActorPos;                  // 0x54
    float m_fAvoidanceTestTimer;                            // 0x60
};

#endif
