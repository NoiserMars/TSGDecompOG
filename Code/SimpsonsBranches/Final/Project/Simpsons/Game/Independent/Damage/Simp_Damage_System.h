#ifndef SIMP_DAMAGE_SYSTEM_H
#define SIMP_DAMAGE_SYSTEM_H
#include "Simp_Message_Actor_BeginMeleeAttack.h"   // SIMP_DAMAGETYPE
class Asura_Vector_2;
class Asura_Vector_3;
class Simp_ServerEntity_PhysicalObject;
class Simp_ServerEntity_Actor;

// Damage dealing: entity -> entity, explosion -> everything in a radius, fan (cone: range, height, angle) ->
// everything inside it or one target.
class Simp_Damage_System {
public:
    // Damage done by a Homerball and by a punch.
    static const float s_fBallDamage;
    static const float s_fPunchDamage;

    static void DealDamage(const unsigned int uSourceEntity, const unsigned int uVictimEntity,
                           const Asura_Vector_3 &xImpactDirection, const float fDamage, const SIMP_DAMAGETYPE eType,
                           const int iHitLocation, unsigned int uHitAttachment, const Asura_Vector_3 &xImpactPosition,
                           unsigned int uFlags);
    static void Explode(const unsigned int uSourceEntity, const Asura_Vector_3 &xLocation, const float fRange,
                        const float fDamage, const SIMP_DAMAGETYPE eType, const bool bIgnoreSource,
                        bool bFriendlyToPlayers, int iWeaponIndex, unsigned int uFlags);
    static void Fan(const unsigned int uSourceEntity, const Asura_Vector_3 &xLocation, const float fRange,
                    const float fHeight, const float fAngle, const float fHalfWidthAngle, const float fDamage,
                    const SIMP_DAMAGETYPE eType, const unsigned int uFlags, const bool bIgnoreSource,
                    int *piNumHitEntities, unsigned int *puEntitiesHit, const int iMaxHitEntities, bool bDoLOSTest,
                    float fMinRange);
    static bool FanSingleTarget(const unsigned int uTargetEntity, const unsigned int uSourceEntity,
                                const Asura_Vector_3 &xLocation, const float fRange, const float fHeight,
                                const float fAngle, const float fHalfWidthAngle, const float fDamage,
                                const SIMP_DAMAGETYPE eType, const unsigned int uFlags, const bool bIgnoreSource,
                                const bool bDoLOSTest, float fMinRange);

private:
    static bool FanSingleTarget_Internal(const Simp_ServerEntity_PhysicalObject *pxTarget,
                                         const Simp_ServerEntity_Actor *pxSourceActor, const unsigned int uTargetEntity,
                                         const unsigned int uSourceEntity, const Asura_Vector_3 &xLocation,
                                         const float fRangeSquared, const float fHalfHeight,
                                         const Asura_Vector_2 &xDirection, float fMinDp, const float fDamage,
                                         const SIMP_DAMAGETYPE eType, const unsigned int uFlags,
                                         const bool bIgnoreSource, const bool bDoLOSTest, float fMinRangeSquared);
};

#endif
