// Damage system. Sends the damage message to a victim. Victim lists for an explosion (every object within a
// radius with LOS to it) and a fan attack (every object inside a cone of given range, height and angle, unless
// it's blocking the attack while facing it).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Damage_System.h"
#include "Simp_Msg_Damage.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_HashedList.h"
#include "Asura_Attractor_EntityViews.h"
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ClientEntity_Player.h"
#include "Asura_Physics_Object.h"
#include "Asura_Collision_Object.h"
#include "Asura_Bounding_Box.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Simp_LOS.h"
#include "Simp_Physics.h"
#include "Asura_Vector_2.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_PFX_Effect.h"
#include "Axon_Project_Brain.h"
#include "Simp_Dialogue_Manager.h"
#include "MSL_math.h"
#include "RVL_Mtx.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

const float Simp_Damage_System::s_fBallDamage = 100.0f;
const float Simp_Damage_System::s_fPunchDamage = 30.0f;

// Sends the damage message to the victim.
void Simp_Damage_System::DealDamage(const unsigned int uSourceEntity, const unsigned int uVictimEntity,
                                    const Asura_Vector_3 &xImpactDirection, const float fDamage,
                                    const SIMP_DAMAGETYPE eType, const int iHitLocation, unsigned int uHitAttachment,
                                    const Asura_Vector_3 &xImpactPosition, unsigned int uFlags)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_DAMAGE, sizeof(Simp_Msg_Damage), 0, 0);
    if (pxMessage)
    {
        Simp_Msg_Damage *pxData = (Simp_Msg_Damage *)pxMessage->m_pData;
        if (pxData)
        {
            pxData->m_xDirection = xImpactDirection;
            pxData->m_fDamage = fDamage;
            pxData->m_eType = eType;
            pxData->m_uSourceEntity = uSourceEntity;
            pxData->m_iHitLocation = iHitLocation;
            pxData->m_uFlags = uFlags;
            pxData->m_uHitAttachment = uHitAttachment;
            pxData->m_xPosition = xImpactPosition;
            pxMessage->To = uVictimEntity;
            Asura_Network::Send(pxMessage, true, true);
        }
    }
}

static inline float Min(float fA, float fB)
{
    return fA < fB ? fA : fB;
}

static inline float Max(float fA, float fB)
{
    return fA > fB ? fA : fB;
}

// Box to damage: a player's collision box, or the object's physics collision box if it has one.
static inline const Asura_Bounding_Box *GetTargetBoundingBox(const Simp_ServerEntity_PhysicalObject *pxObject,
                                                             unsigned int uGuid)
{
    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(uGuid);
    if (pxPlayer)
        return &pxPlayer->m_pxDynamicObject->GetCollisionObject()->GetBoundingBox();
    const Asura_Collision_Object *pxCollision =
        pxObject->GetPhysicsObject() ? pxObject->GetPhysicsObject()->GetCollisionObject() : 0;
    return pxCollision ? &pxCollision->GetBoundingBox() : 0;
}

// Damages every object in range of the location that the explosion can see. Less damage the further away it is.
void Simp_Damage_System::Explode(const unsigned int uSourceEntity, const Asura_Vector_3 &xLocation, const float fRange,
                                 const float fDamage, const SIMP_DAMAGETYPE eType, const bool bIgnoreSource,
                                 bool bFriendlyToPlayers, int iWeaponIndex, unsigned int uFlags)
{
    float fRangeSquared = fRange * fRange;
    Simp_ServerEntity_Actor *pxSourceActor = Simp_ServerEntity_Actor::FindEntity(uSourceEntity);
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicalObject> xIt(&Simp_ServerEntity_PhysicalObject::s_xList);
         !xIt.Done(); xIt.Next())
    {
        const Simp_ServerEntity_PhysicalObject *pxObject = xIt.GetCurrent();
        if (!pxObject)
            continue;
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxObject->Guid);
        if (pxActor)
        {
            if (!pxActor->IsActive())
                continue;
            if (pxActor->IsDazed() && !(uFlags & 0x200))
                continue;
        }
        if (bIgnoreSource)
        {
            if (uSourceEntity == pxObject->Guid)
                continue;
            if (pxSourceActor && pxActor &&
                pxSourceActor->m_aeAllegianceReaction[pxActor->m_eAllegiance] == SIMP_ALLEGIANCE_REACTION_PEACEFUL)
                continue;
        }

        const Asura_Bounding_Box *pxBox = GetTargetBoundingBox(pxObject, pxObject->Guid);
        if (!pxBox)
            continue;

        Asura_Vector_3 xLocalExpPos = xLocation - *pxObject->GetPosition();
        xLocalExpPos = pxObject->GetOrientation()->ApplyTranspose(xLocalExpPos);
        Asura_Vector_3 xDisp;
        pxBox->CalcMinVectorIntoBox(xLocalExpPos, xDisp);
        float fDist = xDisp.Normalise();
        if (fDist < fRange)
        {
            xDisp = xDisp * *pxObject->GetOrientation();

            Asura_LOS_InputData xInput;
            xInput.Initialise(xLocation, xDisp, pxObject->Guid, fDist, false, Simp_Physics::GetDefaultFlagsOfPolysToIgnore());
            if (Simp_LOS::TestAgainstEnvironmentAndStatics(&xInput)->m_fDistanceToIntersection < fDist)
                continue;

            float fScaledDamage = fDamage - fDamage * ((fDist * fDist) / fRangeSquared);
            Simp_ServerActor_NPC *pxSourceNPC = Simp_ServerActor_NPC::FindEntity(uSourceEntity);
            if (pxSourceNPC && pxSourceNPC->GetWeaponData(iWeaponIndex)->m_bWillKnockdown)
                uFlags |= 0x100;

            if (bFriendlyToPlayers && (Simp_ServerEntity_Player::FindEntity(pxObject->Guid) ||
                                       FindAttractorParent(Simp_ServerActor_NPC::s_xBuddies, pxObject->Guid)))
                DealDamage(uSourceEntity, pxObject->Guid, xDisp, fScaledDamage, (SIMP_DAMAGETYPE)13, 0, 0,
                           Asura_Maths::ZeroVector3, uFlags);
            else
                DealDamage(uSourceEntity, pxObject->Guid, xDisp, fScaledDamage, eType, 0, 0, Asura_Maths::ZeroVector3,
                           uFlags);
            if (pxActor && iWeaponIndex == 3)
                pxActor->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_PROJECTILE);
        }
    }
}

// Damages every object in the fan that hasn't been hit yet, adding each new victim to the hit list.
void Simp_Damage_System::Fan(const unsigned int uSourceEntity, const Asura_Vector_3 &xLocation, const float fRange,
                             const float fHeight, const float fAngle, const float fHalfWidthAngle, const float fDamage,
                             const SIMP_DAMAGETYPE eType, const unsigned int uFlags, const bool bIgnoreSource,
                             int *piNumHitEntities, unsigned int *puEntitiesHit, const int iMaxHitEntities,
                             bool bDoLOSTest, float fMinRange)
{
    float fRangeSquared = fRange * fRange;
    float fMinRangeSquared = fMinRange * fMinRange;
    float fHalfHeight = 0.5f * fHeight;
    Asura_Vector_2 xDirection;
    float fMinDp = cos(fHalfWidthAngle);
    xDirection.x = sin(fAngle);
    xDirection.y = cos(fAngle);
    const Simp_ServerEntity_Actor *pxSourceActor = Simp_ServerEntity_Actor::FindEntity(uSourceEntity);
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicalObject> xIt(&Simp_ServerEntity_PhysicalObject::s_xList);
         !xIt.Done(); xIt.Next())
    {
        const Simp_ServerEntity_PhysicalObject *pxObject = xIt.GetCurrent();
        if (!pxObject)
            continue;
        if (piNumHitEntities && puEntitiesHit)
        {
            int iNumHit = *piNumHitEntities < iMaxHitEntities ? *piNumHitEntities : iMaxHitEntities;
            bool bFound = false;
            for (int i = 0; i < iNumHit; i++)
                bFound |= pxObject->GetGuid() == puEntitiesHit[i];
            if (bFound)
                continue;
        }
        if (FanSingleTarget_Internal(pxObject, pxSourceActor, pxObject->Guid, uSourceEntity, xLocation, fRangeSquared,
                                     fHalfHeight, xDirection, fMinDp, fDamage, eType, uFlags, bIgnoreSource,
                                     bDoLOSTest, fMinRangeSquared) &&
            piNumHitEntities)
        {
            if (puEntitiesHit && *piNumHitEntities < iMaxHitEntities)
                puEntitiesHit[*piNumHitEntities] = pxObject->Guid;
            (*piNumHitEntities)++;
        }
    }
}

// Damages one target if it is inside the fan.
bool Simp_Damage_System::FanSingleTarget(const unsigned int uTargetEntity, const unsigned int uSourceEntity,
                                         const Asura_Vector_3 &xLocation, const float fRange, const float fHeight,
                                         const float fAngle, const float fHalfWidthAngle, const float fDamage,
                                         const SIMP_DAMAGETYPE eType, const unsigned int uFlags,
                                         const bool bIgnoreSource, const bool bDoLOSTest, float fMinRange)
{
    float fRangeSquared = fRange * fRange;
    float fMinRangeSquared = fMinRange * fMinRange;
    float fHalfHeight = 0.5f * fHeight;
    Asura_Vector_2 xDirection;
    float fMinDp = cos(fHalfWidthAngle);
    xDirection.x = sin(fAngle);
    xDirection.y = cos(fAngle);
    const Simp_ServerEntity_Actor *pxSourceActor = Simp_ServerEntity_Actor::FindEntity(uSourceEntity);
    return FanSingleTarget_Internal(Simp_ServerEntity_PhysicalObject::FindEntity(uTargetEntity), pxSourceActor,
                                    uTargetEntity, uSourceEntity, xLocation, fRangeSquared, fHalfHeight, xDirection, fMinDp, fDamage, eType,
                             uFlags, bIgnoreSource, bDoLOSTest, fMinRangeSquared);
}

// True if the target is inside the fan (and, if asked, in sight of its origin). If so it takes damage, unless it's
// an actor blocking while facing the attack. Can play an effect where the attack lands.
bool Simp_Damage_System::FanSingleTarget_Internal(const Simp_ServerEntity_PhysicalObject *pxTarget,
                                                  const Simp_ServerEntity_Actor *pxSourceActor,
                                                  const unsigned int uTargetEntity, const unsigned int uSourceEntity,
                                                  const Asura_Vector_3 &xLocation, const float fRangeSquared,
                                                  const float fHalfHeight, const Asura_Vector_2 &xDirection,
                                                  float fMinDp, const float fDamage, const SIMP_DAMAGETYPE eType,
                                                  const unsigned int uFlags, const bool bIgnoreSource,
                                                  const bool bDoLOSTest, float fMinRangeSquared)
{
    if (!pxTarget)
        return false;
    if (pxTarget->IsDead() || !pxTarget->IsDamageable())
        return false;
    if (bIgnoreSource && uTargetEntity == uSourceEntity)
        return false;
    Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(uTargetEntity);
    if (pxTargetActor && (!pxTargetActor->IsActive() || (pxTargetActor->IsDazed() && !(uFlags & 0x200))))
        return false;
    if (pxTargetActor && pxSourceActor)
    {
        if (!(uFlags & 4) &&
            pxSourceActor->m_aeAllegianceReaction[pxTargetActor->m_eAllegiance] == SIMP_ALLEGIANCE_REACTION_PEACEFUL)
            return false;
        if (!(uFlags & 8) &&
            pxSourceActor->m_aeAllegianceReaction[pxTargetActor->m_eAllegiance] == SIMP_ALLEGIANCE_REACTION_NEUTRAL)
            return false;
    }

    const Asura_Bounding_Box *pxBox = GetTargetBoundingBox(pxTarget, uTargetEntity);
    if (!pxBox)
        return false;

    Asura_Vector_3 xDisp;
    Asura_Vector_3 xLocalExpPos = xLocation - *pxTarget->GetPosition();
    Asura_Vector_2 xFlatDisp(xLocalExpPos.x, xLocalExpPos.z);
    if (xFlatDisp.MagnitudeSquared() < fMinRangeSquared)
        return false;

    if (pxTargetActor)
    {
        if (xLocalExpPos.y < pxBox->MinY)
            xDisp.y = pxBox->MinY - xLocalExpPos.y;
        else if (xLocalExpPos.y > pxBox->MaxY)
            xDisp.y = pxBox->MaxY - xLocalExpPos.y;
        else
            xDisp.y = 0.0f;
        Asura_Vector_3 xHorizontal(-xLocalExpPos.x, 0.0f, -xLocalExpPos.z);
        if (xHorizontal.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-6f))
        {
            xDisp.z = 0.0f;
            xDisp.x = 0.0f;
        }
        else
        {
            float fLength = xHorizontal.Normalise();
            xHorizontal *= Max(fLength - pxBox->MaxX, 0.0f);
            xDisp.x = xHorizontal.x;
            xDisp.z = xHorizontal.z;
        }
    }
    else
    {
        xLocalExpPos = pxTarget->GetOrientation()->ApplyTranspose(xLocalExpPos);
        pxBox->CalcMinVectorIntoBox(xLocalExpPos, xDisp);
        xDisp = xDisp * *pxTarget->GetOrientation();
        fMinDp = fMinRangeSquared > 0.01f ? fMinDp : Min(fMinDp, 0.5f);
    }

    Asura_Vector_2 xFlat(xDisp.x, xDisp.z);
    float fFlatSquared = xDisp.x * xDisp.x + xDisp.z * xDisp.z;
    if (fFlatSquared < fRangeSquared && Asura_Maths::Abs(xDisp.y) < fHalfHeight)
    {
        xFlat.Normalise();
        float fDP = xFlat.x * xDirection.x + xFlat.y * xDirection.y;
        if (fDP >= fMinDp)
        {
            if (bDoLOSTest && xDisp.MagnitudeSquared() > 0.01f)
            {
                float fDist = xDisp.Normalise();
                Asura_LOS_InputData xInput;
                xInput.Initialise(xLocation, xDisp, pxTarget->Guid, fDist, false,
                                  Simp_Physics::GetDefaultFlagsOfPolysToIgnore());
                const Asura_LOS_OutputData *pxOutput = Simp_LOS::TestAgainstEnvironmentAndStatics(&xInput);
                if (pxOutput->m_fDistanceToIntersection < fDist)
                    return false;
            }

            bool bDealDamage = true;
            if (!(uFlags & 2) && pxTargetActor && pxTargetActor->m_bIsBlocking)
            {
                Asura_Matrix_3x3 xActorOri = *pxTargetActor->GetOrientation();
                Asura_Vector_2 xActorFwd(xActorOri.e13, xActorOri.e33);
                xActorFwd.Normalise();
                float fFwdDot = xDirection.x * xActorFwd.x + xDirection.y * xActorFwd.y;
                if (fFwdDot <= -0.5f)
                    bDealDamage = false;
            }

            unsigned int uEffect;
            if (!bDealDamage)
            {
                pxTargetActor->m_pxBrain->m_uCodeAnimFlags |= 0x200;
                uEffect = 0x89adc744;   // "Gen_Block_E"
            }
            else
            {
                DealDamage(uSourceEntity, uTargetEntity, xDisp, fDamage, eType, 0, 0, Asura_Maths::ZeroVector3, uFlags);
                uEffect = 0xb9aeebbb;   // "Gen_impact_E"
                if (uFlags & 0x400)
                    uEffect = 0x49eebc8e;   // "Gen_Combo_attack_E"
            }
            if (uFlags & 0x80)
            {
                Asura_Vector_3 xEffectPosition = xLocation + xDisp;
                Asura_PFX_Entity_Effect::Create(xEffectPosition, Asura_Vector_3(0.0f, -1.0f, 0.0f), uEffect, 0, 15);
            }
            return true;
        }
    }
    return false;
}
