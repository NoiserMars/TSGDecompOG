// Project AI tactical system. Steers a brain's actor around the nearest other actors (avoidance path checked with
// a LOS test) and turns it towards a dir or orientation at a limited rate. Keeps up to 16 nearby actors (dazed ones
// skipped) plus a global list of targets under attack.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerEntity_Actor.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Maths.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_AI_Navigation_System.h"
#include "Asura_AI_Navigation.h"
#include "Simp_LOS.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "MSL_math.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Tuning constants and statics.
const float Axon_Project_Tactical_System::s_fMeleeAttackAngle = 0.7853982f;
const float Axon_Project_Tactical_System::s_fMeleeRange = 2.0f;
const float Axon_Project_Tactical_System::s_fMeleeRangeSq = 4.0f;
const float Axon_Project_Tactical_System::s_fMobReaquireRangeSq = 2.0f;
const float Axon_Project_Tactical_System::s_fMeleeHeight = 2.0f;
const float Axon_Project_Tactical_System::s_fBlockingTime = 3.0f;
const float Axon_Project_Tactical_System::s_fMobMeleePauseTime = 1.0f;
const float Axon_Project_Tactical_System::s_fMobRangedPauseTime = 1.0f;
const float Axon_Project_Tactical_System::s_fMobBuildRepairPauseTime = 0.0f;
const float Axon_Project_Tactical_System::s_fPausePeriodFromSoundThreat = 0.5f;
const float Axon_Project_Tactical_System::s_fPausePeriodFromVisionThreat = 0.5f;
const float Axon_Project_Tactical_System::s_fRouteRefreshDistance = 2.0f;
const float Axon_Project_Tactical_System::s_fUnableToMoveDuration = 2.5f;
const float Axon_Project_Tactical_System::s_fDefaultReachedTargetRange = 1.0f;
const float Axon_Project_Tactical_System::s_fTooFarFromWaypointsSq = 900.0f;
float Axon_Project_Tactical_System::s_fLadderPositionThreshold = 0.4f;
float Axon_Project_Tactical_System::s_fJumpPositionThreshold = 0.3f;
float Axon_Project_Tactical_System::s_fSwitchTargetTime = 8.0f;
float Axon_Project_Tactical_System::s_fKnockdownDazedTimerNormal = 1.0f;
float Axon_Project_Tactical_System::s_fRangeSqToInformAllies = 25.0f;
int Axon_Project_Tactical_System::s_iGruntMaxAttackers = 4;
unsigned int *Axon_Project_Tactical_System::s_puTargetsBeingAttacked;
float *Axon_Project_Tactical_System::s_pfBeingAttackedTimers;
int Axon_Project_Tactical_System::s_iNumTargetGuids;
bool Axon_Project_Tactical_System::s_bGruntCheckNearbyThreats;

Axon_Project_Tactical_System::Axon_Project_Tactical_System(Axon_Project_Brain *pxBrain)
    : m_pxBrain(pxBrain), m_uFlags(0), m_fCacheUpdateTimer(0.0f), m_iNumCloseGuids(0),
      m_xLastLOSTestActorPos(Asura_Maths::ZeroVector3), m_fAvoidanceTestTimer(2.0f)
{
    for (int i = 0; i < 16; i++) {
        m_auCloseGuids[i] = 999;
    }
}

Axon_Project_Tactical_System::~Axon_Project_Tactical_System()
{
}

void Axon_Project_Tactical_System::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
}

void Axon_Project_Tactical_System::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
}

void Axon_Project_Tactical_System::PerFrameUpdate(const float fTimeslice)
{
    if (m_fCacheUpdateTimer > 0.0f) {
        m_fCacheUpdateTimer -= fTimeslice;
    } else {
        m_fCacheUpdateTimer = 2.0f;
        CacheClosestGuids();
    }

    m_fAvoidanceTestTimer -= fTimeslice;
}

bool Axon_Project_Tactical_System::AddAvoidanceSteering(Asura_Vector_3 &xCurrentVelocity, const bool bAlwaysAvoidClosestActor)
{
    if (!m_bUseCharAvoid || xCurrentVelocity.ApproximatelyEquals(Asura_Maths::ZeroVector3, 0.5f)) {
        return false;
    }

    Simp_ServerEntity_Actor *pxMyActor = m_pxBrain->m_pxMyServerActor;
    Asura_Vector_3 xMyPos = *pxMyActor->GetPosition();
    Asura_Vector_3 xCurrVelNormalised = xCurrentVelocity;
    xCurrVelNormalised.Normalise();

    int i;
    Simp_ServerEntity_Actor *pxClosestActor = 0;
    float fClosestRange = 1.0e30f;
    Simp_ServerEntity_Actor *pxActor;

    for (i = 0; i < m_iNumCloseGuids; i++) {
        pxActor = Simp_ServerEntity_Actor::FindEntity(m_auCloseGuids[i]);

        if (pxActor && m_pxBrain->m_uCurrentTargetGuid != pxActor->GetGuid() && !pxActor->IsDead() &&
            pxActor->IsActive()) {
            Asura_Vector_3 xActorPos = *pxActor->GetPosition();
            Asura_Vector_3 xToActor = xActorPos - xMyPos;
            float fDistToActor = xToActor.Normalise();
            float fDistToActorSq = fDistToActor * fDistToActor;

            if (!bAlwaysAvoidClosestActor) {
                Asura_Vector_3 xActorVel = *pxActor->GetVelocity();
                xActorVel.Normalise();
                float fClosingRate = xToActor * xCurrVelNormalised - xToActor * xActorVel;
                if (fClosingRate < 0.5f) {
                    continue;
                }

                Asura_Vector_3 xToDest = m_pxBrain->m_xCurrentDestination - xMyPos;
                float fDistToDestSq = xToDest.MagnitudeSquared();
                if (fDistToDestSq <= fDistToActorSq) {
                    continue;
                }
            }

            if (fDistToActorSq > 25.0f) {
                continue;
            }

            if (fDistToActor < fClosestRange) {
                pxClosestActor = pxActor;
                fClosestRange = fDistToActor;
            }
        }
    }

    if (pxClosestActor) {
    float fDistToActorSq = fClosestRange * fClosestRange;
    float fAngle = 1.2566371f;
    if (fDistToActorSq != 0.0f) {
        fAngle = 1.2566371f * Asura_Maths::Min(1.0f / fDistToActorSq, 1.0f);
    }

    if (!xMyPos.ApproximatelyEquals(m_xLastLOSTestActorPos, 2.0f) || m_fAvoidanceTestTimer <= 0.0f) {
        Asura_Vector_3 xDelta = *pxClosestActor->GetPosition() - xMyPos;
        Asura_Vector_3 xTurnDir = xCurrVelNormalised ^ xDelta;
        bool bTurnDirClockwise = xTurnDir.y < 0.0f;

        if (!IsAvoidancePathOK(xCurrentVelocity, bTurnDirClockwise, fAngle)) {
            bTurnDirClockwise = !bTurnDirClockwise;
            if (!IsAvoidancePathOK(xCurrentVelocity, bTurnDirClockwise, fAngle)) {
                m_fAvoidanceTestTimer = 0.5f;
                return false;
            }
        }

        m_bLastTurnDirClockwise = bTurnDirClockwise;
        m_xLastLOSTestActorPos = xMyPos;
    }

    if (!m_bLastWaypointSpaceTestPassed || !m_bLastLOSTestPassed) {
        return false;
    }

    if (m_bLastTurnDirClockwise) {
        fAngle = -fAngle;
    }

    float fAngleSine = sinf(fAngle);
    float fAngleCosine = cosf(fAngle);

    Asura_Vector_3 xNewPathDir;
    xNewPathDir.x = xCurrentVelocity.x * fAngleCosine + xCurrentVelocity.z * -fAngleSine;
    xNewPathDir.y = xCurrentVelocity.y;
    xNewPathDir.z = xCurrentVelocity.x * fAngleSine + xCurrentVelocity.z * fAngleCosine;

    xCurrentVelocity = xNewPathDir;
    return true;
    }

    return false;
}

bool Axon_Project_Tactical_System::IsAvoidancePathOK(const Asura_Vector_3 &xCurrentVelocity, const bool bTurnDirClockwise,
                                                     float fAngle)
{
    if (bTurnDirClockwise) {
        fAngle = -fAngle;
    }

    float fAngleSine = sinf(fAngle);
    float fAngleCosine = cosf(fAngle);

    Asura_Vector_3 xNewPathDir;
    xNewPathDir.x = xCurrentVelocity.x * fAngleCosine + xCurrentVelocity.z * -fAngleSine;
    xNewPathDir.y = xCurrentVelocity.y;
    xNewPathDir.z = xCurrentVelocity.x * fAngleSine + xCurrentVelocity.z * fAngleCosine;

    xNewPathDir.Normalise();
    xNewPathDir *= 1.0f;

    Asura_Vector_3 xMyPos = *m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xTestPos = xMyPos + xNewPathDir;

    m_bLastWaypointSpaceTestPassed = Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(xTestPos);
    if (!m_bLastWaypointSpaceTestPassed) {
        return false;
    }

    xMyPos.y -= 0.5f;

    Asura_LOS_InputData xLOSInput;
    xLOSInput.Initialise(xMyPos, xNewPathDir, m_pxBrain->m_uOwnerGuid, 1.0f, true);

    const Asura_LOS_OutputData *pxLOSOutput = Simp_LOS::TestAgainstPhysicsObjectsLiftsSeeSawsAndActors(&xLOSInput);

    m_bLastLOSTestPassed = pxLOSOutput->m_uHitEntity == 0;

    if (m_bLastLOSTestPassed) {
        m_fAvoidanceTestTimer = 1.5f;
    }

    return m_bLastLOSTestPassed;
}

void Axon_Project_Tactical_System::CacheClosestGuids()
{
    m_iNumCloseGuids = 0;

    Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xActorIter(&Simp_ServerEntity_Actor::s_xList);
    while (!xActorIter.Done() && m_iNumCloseGuids < 16) {
        const Simp_ServerEntity_Actor *pxActor = xActorIter.GetCurrent();
        xActorIter.Next();

        if (pxActor && !pxActor->IsDead() && pxActor->IsActive() && !pxActor->m_bIsDazed &&
            pxActor->GetGuid() != m_pxBrain->GetOwnerGuid()) {
            if ((*pxActor->GetPosition() - *m_pxBrain->m_pxMyServerActor->GetPosition()).MagnitudeSquared() > 64.0f) {
                continue;
            }
            m_auCloseGuids[m_iNumCloseGuids++] = pxActor->GetGuid();
        }
    }
}

void Axon_Project_Tactical_System::InformNearbyAlliesAboutTarget(const unsigned int uTargetGuid, const int iSenseType) const
{
    if (uTargetGuid == ASURA_GUID_UNREGISTERED) {
        return;
    }

    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET, sizeof(Axon_Msg_Inform_Allies_About_Target), 0, 0);
    if (!pxMessage) {
        return;
    }

    Axon_Msg_Inform_Allies_About_Target *pxData = (Axon_Msg_Inform_Allies_About_Target *)pxMessage->m_pData;
    if (pxData) {
        pxData->m_uTargetGuid = uTargetGuid;
        pxData->m_iSenseType = iSenseType;
    }
    pxMessage->From = m_pxBrain->m_uOwnerGuid;

    for (int i = 0; i < m_iNumCloseGuids; i++) {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_auCloseGuids[i]);
        if (pxActor && !m_pxBrain->m_pxMyServerActor->IsHostileTowards(pxActor->m_eAllegiance)) {
            if ((*pxActor->GetPosition() - *m_pxBrain->m_pxMyServerActor->GetPosition()).MagnitudeSquared() <
                s_fRangeSqToInformAllies) {
                pxMessage->To = m_auCloseGuids[i];
                Asura_Network::Send(pxMessage, false, true);
            }
        }
    }

    Asura_Network::DestroyMessage(pxMessage);
}

void Axon_Project_Tactical_System::RotateToDirection(const Asura_Vector_3 &xDirection, const float fTimeslice,
                                                     const float fRotationsPerSec) const
{
    Asura_Matrix_3x3 xFinalOrient;
    Asura_Maths::OrientationFromDirection(xFinalOrient, xDirection);
    RotateToOrientation(xFinalOrient, fTimeslice, fRotationsPerSec);
}

void Axon_Project_Tactical_System::RotateToOrientation(const Asura_Matrix_3x3 &xFinalOri, const float fTimeslice,
                                                       const float fRotationsPerSec) const
{
    Asura_Euler_3 xFinalEuler;
    xFinalEuler.FromMatrix(xFinalOri);
    RotateToOrientation(xFinalEuler, fTimeslice, fRotationsPerSec);
}

void Axon_Project_Tactical_System::RotateToOrientation(const Asura_Euler_3 &xFinalEuler, const float fTimeslice,
                                                       const float fRotationsPerSec) const
{
    if (fRotationsPerSec < 0.0f) {
        m_pxBrain->SetOrientation(xFinalEuler);
        return;
    }

    Asura_Euler_3 xInitialEuler;
    xInitialEuler.FromMatrix(*m_pxBrain->m_pxMyServerActor->GetOrientation());

    Asura_Euler_3 xEulerDiff = xFinalEuler - xInitialEuler;
    xEulerDiff.x = Asura_Maths::RadiansToZeroCentredRange(xEulerDiff.x);
    xEulerDiff.y = Asura_Maths::RadiansToZeroCentredRange(xEulerDiff.y);
    xEulerDiff.z = Asura_Maths::RadiansToZeroCentredRange(xEulerDiff.z);

    float fMaxTurn = fTimeslice * (6.2831855f * fRotationsPerSec);
    xEulerDiff.x = Asura_Maths::ClampToRange(xEulerDiff.x, -fMaxTurn, fMaxTurn);
    xEulerDiff.y = Asura_Maths::ClampToRange(xEulerDiff.y, -fMaxTurn, fMaxTurn);

    Asura_Euler_3 xResultant;
    xResultant.y = xInitialEuler.y + xEulerDiff.y;
    xResultant.z = 0.0f;
    xResultant.x = 0.0f;

    m_pxBrain->SetOrientation(xResultant);
}

void Axon_Project_Tactical_System::RegisterTargetBeingAttacked(const unsigned int uTargetGuid, const float fTime)
{
    int iTargetIndex = -1;
    for (int i = 0; i < s_iNumTargetGuids && iTargetIndex == -1; i++) {
        if (s_puTargetsBeingAttacked[i] == uTargetGuid) {
            iTargetIndex = i;
        }
    }

    if (iTargetIndex == -1) {
        s_puTargetsBeingAttacked[s_iNumTargetGuids] = uTargetGuid;
        s_pfBeingAttackedTimers[s_iNumTargetGuids] = fTime;
        s_iNumTargetGuids++;
    } else {
        s_pfBeingAttackedTimers[iTargetIndex] = fTime;
    }
}

void Axon_Project_Tactical_System::UnregisterTargetBeingAttacked(const unsigned int uTargetGuid)
{
    int iTargetIndex = -1;
    for (int i = 0; i < s_iNumTargetGuids && iTargetIndex == -1; i++) {
        if (s_puTargetsBeingAttacked[i] == uTargetGuid) {
            iTargetIndex = i;
        }
    }

    s_iNumTargetGuids--;
    if (s_iNumTargetGuids == 0) {
        return;
    }

    for (int i = iTargetIndex; i < s_iNumTargetGuids; i++) {
        s_puTargetsBeingAttacked[i] = s_puTargetsBeingAttacked[i + 1];
        s_pfBeingAttackedTimers[i] = s_pfBeingAttackedTimers[i + 1];
    }
}

bool Axon_Project_Tactical_System::IsTargetBeingAttacked(const unsigned int uTargetGuid)
{
    for (int i = 0; i < s_iNumTargetGuids; i++) {
        if (s_puTargetsBeingAttacked[i] == uTargetGuid) {
            return true;
        }
    }

    return false;
}

void Axon_Project_Tactical_System::UpdateTargetBeingAttackedTimers()
{
    for (int i = 0; i < s_iNumTargetGuids; i++) {
        s_pfBeingAttackedTimers[i] -= Asura_Timers::GetGameTimeSlice();

        if (s_pfBeingAttackedTimers[i] < 0.0f) {
            UnregisterTargetBeingAttacked(s_puTargetsBeingAttacked[i]);
        }
    }
}

void Axon_Project_Tactical_System::AllocateStaticArrays()
{
    s_puTargetsBeingAttacked = new unsigned int[10];
    s_pfBeingAttackedTimers = new float[10];
}

void Axon_Project_Tactical_System::DeleteStaticArrays()
{
    delete[] s_puTargetsBeingAttacked;
    s_puTargetsBeingAttacked = 0;
    delete[] s_pfBeingAttackedTimers;
    s_pfBeingAttackedTimers = 0;
}
