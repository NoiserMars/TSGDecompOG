// Actor client update message. Carries the actor's requests, state flags, blueprint, health, skin, animation
// sequence, allegiance, character type, bounding box, use target, stun timer, dialogue name and targetable flag.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Player_Message.h"
#include "Axon_ActorViews.h"
#include "Axon_Project_Brain.h"
#include "Simp_ClientEntity_ActorViews.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Melee damage value meaning "use the weapon data's damage".
const float Simp_Message_Actor_BeginMeleeAttack::fMELEE_DAMAGE_USE_WEAPON_DATA = -1.0e30f;

void Simp_Message_Actor_ClientUpdate::FillIn_Actor(const Simp_ServerEntity_Actor *pxActor)
{
    FillIn_PhysicalObject(pxActor);

    m_bUseRequested = pxActor->m_bUseRequested;
    m_bPunchRequested = pxActor->m_bPunchRequested;
    m_bCanDie = pxActor->m_bCanDie;
    m_bRangedFireRequested = pxActor->m_bRangedFireRequested;
    m_bIsInMob = pxActor->m_bIsInMob;
    m_bIsMobable = pxActor->m_bIsMobable;
    m_bIsDazed = pxActor->m_bIsDazed;
    m_bIsActive = pxActor->m_bIsActive;
    m_uActorBlueprintHashID = pxActor->m_uActorBlueprintHashID;
    m_uCodeAnimFlags = 0;
    m_fInitialHealth = pxActor->m_fInitialHealth;
    m_uSkinID = pxActor->m_uSkinID;
    m_xAnimSequenceData = pxActor->m_xAnimSequenceData;
    m_eAllegiance = pxActor->m_eAllegiance;
    m_eCharacterType = pxActor->m_eCharacterType;
    m_eBBType = pxActor->m_eBoundingBoxType;
    m_uUseGuid = pxActor->m_uUseGuid;
    m_fStunTimer = pxActor->m_fStunTimer;
    m_iCurrentDialogueNameIndex = pxActor->m_iCurrentDialogueNameIndex;
    m_bIsTargetable = pxActor->GetIsTargetable();

    if (pxActor->m_pxBrain)
    {
        m_uCodeAnimFlags = pxActor->m_pxBrain->m_uCodeAnimFlags;
    }
}

void Simp_Message_Actor_ClientUpdate::Extract_Actor(Simp_ClientEntity_Actor *pxActor, float fTime) const
{
    Extract_PhysicalObject(pxActor, fTime);

    pxActor->m_bUseRequested = m_bUseRequested;
    pxActor->RequestPunch(m_bPunchRequested);
    pxActor->m_bCanDie = m_bCanDie;
    pxActor->m_bRangedFireRequested = m_bRangedFireRequested;
    pxActor->m_bIsInMob = m_bIsInMob;
    pxActor->m_bIsMobable = m_bIsMobable;
    pxActor->m_bIsDazed = m_bIsDazed;
    pxActor->m_uCodeAnimFlags = m_uCodeAnimFlags;
    pxActor->SetSkin(m_uSkinID);

    if (m_uActorBlueprintHashID && m_uActorBlueprintHashID != pxActor->m_uActorBlueprintHashID)
    {
        pxActor->InitialiseFromBlueprint(m_uActorBlueprintHashID);
    }

    pxActor->m_fInitialHealth = m_fInitialHealth;
    pxActor->HandleGamesceneAnimSequenceData(m_xAnimSequenceData);
    pxActor->m_eAllegiance = m_eAllegiance;
    pxActor->m_eCharacterType = m_eCharacterType;
    pxActor->SetBBType(m_eBBType);
    pxActor->m_uUseGuid = m_uUseGuid;
    pxActor->m_fStunTimer = m_fStunTimer;
    pxActor->SetCurrentDialogueNameIndex(m_iCurrentDialogueNameIndex);
    pxActor->SetTargetable(m_bIsTargetable);
}
