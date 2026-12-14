// Server-side Selmatty Dragon boss: "selmatty" anim table, no gravity, fire breathing.
// Her behaviour calls Fire, which sends the actor itself a fire-projectile message with weapon 3's power if the
// brain has a ranged attack. Drops power orbs when killed (if the actor can die). Destructible objects query
// whether she's targeting an actor and how fast her fire does damage.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_Selmatty.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_ClientEntity_ActorViews.h"
#include "Simp_Msg_Damage.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Behaviour_Selmatty.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999). Then the
// classification, the "selmatty" animation table (0x4775c7cb), the physics object's axis constraint, gravity off,
// and NPC flag bit 17.
Simp_ServerActor_Selmatty::Simp_ServerActor_Selmatty(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999)
{
    Classification = SIMP_ENTITYCLASS_SELMATTY;
    m_uAnimTableHashID = 0x4775c7cb;    // "selmatty"
    SetPhysicsObjectAxisConstraint(0);
    GetPhysicsObject()->SetFeelsGravity(false);
    m_bKeepWeaponAway = true;
}

Simp_ServerActor_Selmatty::~Simp_ServerActor_Selmatty()
{
}

void Simp_ServerActor_Selmatty::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_Selmatty *pxSelmatty = new Simp_ServerActor_Selmatty(uGUID);
    if (pxSelmatty)
    {
        pxSelmatty->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

bool Simp_ServerActor_Selmatty::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ServerActor_NPC::HandleMessage(pxMsg);
}

void Simp_ServerActor_Selmatty::Update()
{
    Simp_ServerActor_NPC::Update();
}

// Fires a projectile at the destination from the given marker. The aim is lowered by 0.3 before normalising.
// A message with no payload gets destroyed.
void Simp_ServerActor_Selmatty::Fire(const Asura_Vector_3 xDestination, unsigned int uMarker)
{
    // NOTE: the payload pointer is declared first, as the original build needs.
    Simp_Msg_FireProjectile *pxData;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
    if (pxMessage)
    {
        pxData = (Simp_Msg_FireProjectile *)pxMessage->m_pData;
        if (pxData)
        {
            Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(GetGuid());
            if (pxClientActor)
            {
                Asura_Vector_3 xMarkerPosition;
                Asura_Matrix_3x3 xMarkerOrient;
                pxClientActor->m_xShapeInstance.GetMarkerLocationFromHash(uMarker, &xMarkerPosition, &xMarkerOrient, true,
                                                                          -1);
                pxData->m_xPosition = xMarkerPosition;
                pxData->m_xDirection = xDestination - pxData->m_xPosition;
                pxData->m_xDirection.y -= 0.3f;
                pxData->m_xDirection.Normalise();
                pxData->m_fSpeed = 15.0f;
                if (m_pxBrain->m_bHasRangedAttack)
                {
                    pxData->m_fPower = m_axWeaponData[3].m_fDamageDone;
                }
                else
                {
                    pxData->m_fPower = 20.0f;
                }
                pxData->m_eType = SIMP_PROJECTILE_SELMATTY_PROJECTILE;
                pxData->m_uTarget = 999;
                Send(pxMessage, GetGuid());
            }
        }
        else
        {
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}

// Uses the physical object's death handling, then drops power orbs if the actor can die.
void Simp_ServerActor_Selmatty::MakeDeadByMessage(const Simp_Msg_Damage *pxMsg)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMsg);
    if (m_bCanDie)
    {
        DropPowerOrb();
    }
}

// Damage from Gummi Homer flinches with the flying medium move while the brain's current behaviour is type 5, the
// hovering medium move otherwise. Homerball damage takes the hovering heavy move; any other damage, none.
// Move IDs are hashes of the move class names: 0xd48248cd "Simp_NPC_Move_FlyDamageMedium", 0x71582a96
// "Simp_NPC_Move_HoverDamageMedium", 0xb90eed86 "Simp_NPC_Move_HoverDamageHeavy".
unsigned int Simp_ServerActor_Selmatty::ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMsg)
{
    if (pxMsg->m_eType == SIMP_DT_GUMMI)
    {
        Axon_Project_Brain *pxBrain = m_pxBrain;
        if (pxBrain)
        {
            Axon_Behaviour *pxBehaviour = pxBrain->m_pxFirstBehaviour;
            if ((pxBehaviour ? pxBehaviour->GetType() : 0) == 5)
            {
                return 0xd48248cd;    // "Simp_NPC_Move_FlyDamageMedium"
            }
        }
        return 0x71582a96;    // "Simp_NPC_Move_HoverDamageMedium"
    }
    return pxMsg->m_eType == SIMP_DT_HOMERBALL ? 0xb90eed86 : 0;    // "Simp_NPC_Move_HoverDamageHeavy"
}

// True if the brain's current behaviour is the Selmatty behaviour (type 1018) with a forced target that's a live
// server actor.
bool Simp_ServerActor_Selmatty::IsTargettingAnActor() const
{
    if (!m_pxBrain)
    {
        return false;
    }
    Axon_Behaviour *pxBehaviour = m_pxBrain->m_pxFirstBehaviour;
    if (!pxBehaviour || pxBehaviour->GetType() != 1018)
    {
        return false;
    }
    Simp_ServerEntity_Actor *pxActor =
        Simp_ServerEntity_Actor::FindEntity(((Axon_Project_Behaviour_Selmatty *)pxBehaviour)->m_uForcedTargetGuid);
    return pxActor != 0;
}

// Weapon 3's fire delay if the brain has a ranged attack, else the same 20.0 Fire uses.
float Simp_ServerActor_Selmatty::GetFireDamageRate() const
{
    if (m_pxBrain && m_pxBrain->m_bHasRangedAttack)
    {
        return m_axWeaponData[3].m_fFireDelay;
    }
    return 20.0f;
}
