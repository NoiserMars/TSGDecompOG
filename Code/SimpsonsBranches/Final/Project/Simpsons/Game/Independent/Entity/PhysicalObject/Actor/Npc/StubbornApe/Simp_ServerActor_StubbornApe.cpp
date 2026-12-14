// Stubborn Ape boss, server side. Its behaviour grabs a barrel and launches it at the target. The barrel is a barrel
// projectile created on the ape's marker and carried by it (m_uCarryingBarrel). Message 0x801a forces a target for a
// time. Hurt while carrying -> barrel dropped, ape behaviour reset. Never flinches or gets knocked back. Drops power
// orbs when killed, if the actor can die.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_StubbornApe.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_Msg_Damage.h"
#include "Axon_Project_Brain.h"
#include "Axon_BehaviourViews.h"
#include "Axon_Messages.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "Asura_Mem.h"   // memcpy
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// 8-byte payload of message 0x801a: the target guid and how long to keep it.
struct Simp_Msg_SetSelectedTarget {
    unsigned int m_uTargetGuid;
    float m_fTime;
};

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999). Then no target,
// no timers, no barrel, the classification, the skin with no animation, and NPC flag bit 17.
Simp_ServerActor_StubbornApe::Simp_ServerActor_StubbornApe(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999),
      m_uCurrentSelectedTargetGuid(ASURA_GUID_UNREGISTERED), m_fCurrentSelectedTargetTime(0.0f), m_fPausedTimer(0.0f), m_uCarryingBarrel(999)
{
    Classification = SIMP_ENTITYCLASS_STUBBORNAPE;
    SetSkinAndAnimID(0x17a16, 0);
    m_bKeepWeaponAway = true;
}

Simp_ServerActor_StubbornApe::~Simp_ServerActor_StubbornApe()
{
}

void Simp_ServerActor_StubbornApe::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_StubbornApe *pxStubbornApe = new Simp_ServerActor_StubbornApe(uGUID);
    if (pxStubbornApe)
    {
        pxStubbornApe->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Message 0x801a sets the selected target and its time. Everything else goes to the NPC.
bool Simp_ServerActor_StubbornApe::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
    case SIMP_MSGID_SET_SELECTED_TARGET:
    {
        const Simp_Msg_SetSelectedTarget *pxData = (const Simp_Msg_SetSelectedTarget *)pxMsg->m_pData;
        if (pxData)
        {
            m_uCurrentSelectedTargetGuid = pxData->m_uTargetGuid;
            m_fCurrentSelectedTargetTime = pxData->m_fTime;
        }
        return true;
    }
    }
    return Simp_ServerActor_NPC::HandleMessage(pxMsg);
}

// Expires the selected target and runs the pause timer down; once it passes zero the brain is unpaused. Then the
// NPC's update.
void Simp_ServerActor_StubbornApe::Update()
{
    if (m_fCurrentSelectedTargetTime > 0.0f)
    {
        m_fCurrentSelectedTargetTime -= Asura_Timers::GetGameTimeSlice();
        if (m_fCurrentSelectedTargetTime <= 0.0f)
        {
            m_fCurrentSelectedTargetTime = 0.0f;
            m_uCurrentSelectedTargetGuid = ASURA_GUID_UNREGISTERED;
        }
    }

    if (m_fPausedTimer > 0.0f)
    {
        m_fPausedTimer -= Asura_Timers::GetGameTimeSlice();
        if (m_fPausedTimer < 0.0f)
        {
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(ASURA_MSG_AXON_SET_PAUSED, sizeof(Axon_Msg_Set_Paused), 0, 0);
            if (pxMessage)
            {
                Axon_Msg_Set_Paused *pxData = (Axon_Msg_Set_Paused *)pxMessage->m_pData;
                if (pxData)
                {
                    pxData->m_bPause = false;
                }
                m_pxBrain->DoHandleMessage(pxMessage);
                Asura_Network::DestroyMessage(pxMessage);
            }
        }
    }

    Simp_ServerActor_NPC::Update();
}

// Uses the physical object's death handling, then drops power orbs when the actor can die.
void Simp_ServerActor_StubbornApe::MakeDeadByMessage(const Simp_Msg_Damage *pxMsg)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMsg);
    if (m_bCanDie)
    {
        DropPowerOrb();
    }
}

// The NPC gets a copy of the damage with the amount zeroed for projectile damage (the ape's own barrels); no copy ->
// the original. If health dropped while a barrel is carried: barrel unlinked and destroyed, ape behaviour (type 1016)
// reset, whether it's the brain's current behaviour or its stack child.
// NOTE: the original is compiled with common-subexpression elimination off for this function.
#pragma opt_common_subs off
void Simp_ServerActor_StubbornApe::TakeDamageByMessage(const Simp_Msg_Damage *pxMsg)
{
    Asura_Message *pxPausedMessage = Asura_Network::CreateMessage(SIMP_MSGID_DAMAGE, sizeof(Simp_Msg_Damage), 0, 0);
    Simp_Msg_Damage *pxData = (Simp_Msg_Damage *)(pxPausedMessage ? pxPausedMessage->m_pData : 0);
    if (pxData)
    {
        memcpy(pxData, pxMsg, sizeof(Simp_Msg_Damage));
        if (pxMsg->m_eType == SIMP_DT_PROJECTILE)
        {
            pxData->m_fDamage = 0.0f;
        }
    }

    float fHealth = m_fHealth;
    if (pxData)
    {
        Simp_ServerActor_NPC::TakeDamageByMessage(pxData);
        Asura_Network::DestroyMessage(pxPausedMessage);
    }
    else
    {
        Simp_ServerActor_NPC::TakeDamageByMessage(pxMsg);
    }

    if (fHealth > m_fHealth)
    {
        if (m_uCarryingBarrel != 999)
        {
            Simp_ServerEntity_Projectile *pxBarrel = Simp_ServerEntity_Projectile::FindEntity(m_uCarryingBarrel);
            if (pxBarrel)
            {
                pxBarrel->UnlinkFromParent();
                m_uCarryingBarrel = 999;
                pxBarrel->SetThisAndClientsAsDestroyed();
            }

            Axon_Project_Brain *pxBrain = m_pxBrain;
            if ((pxBrain->m_pxFirstBehaviour ? pxBrain->m_pxFirstBehaviour->GetType() : 0) == 1016)
            {
                pxBrain->ResetBehaviourState();
            }
            else if (pxBrain->m_pxFirstBehaviour && pxBrain->m_pxFirstBehaviour->m_pxStackChild &&
                     pxBrain->m_pxFirstBehaviour->m_pxStackChild->GetType() == 1016)
            {
                ((Axon_Project_Behaviour *)pxBrain->m_pxFirstBehaviour->m_pxStackChild)->ResetState();
            }
        }
    }
}
#pragma opt_common_subs reset

// Sends the ape itself a barrel projectile placed 2 units below its position, pointing down, with no speed, power or
// target. A message without a payload is destroyed.
// NOTE: the payload pointer is declared first, as the original build needs.
void Simp_ServerActor_StubbornApe::GrabBarrel()
{
    Simp_Msg_FireProjectile *pxData;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
    if (pxMessage)
    {
        pxData = (Simp_Msg_FireProjectile *)pxMessage->m_pData;
        if (pxData)
        {
            pxData->m_xPosition = *GetPosition();
            pxData->m_xPosition.y -= 2.0f;
            pxData->m_xDirection = Asura_Vector_3(0.0f, -1.0f, 0.0f);
            pxData->m_fSpeed = 0.0f;
            pxData->m_fPower = 0.0f;
            pxData->m_eType = SIMP_PROJECTILE_BARREL;
            pxData->m_uTarget = 999;
            Send(pxMessage, GetGuid());
        }
        else
        {
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}

// Sends itself a barrel projectile from its lowered position towards the destination. Aim lowered by 2.0 beyond 25
// units, else by 1.0 if the destination is below, else by 0.5, then normalised. Speed 30, power = weapon 3's damage,
// no target. A message without a payload is destroyed.
void Simp_ServerActor_StubbornApe::LaunchBarrel(const Asura_Vector_3 xDestination)
{
    Simp_Msg_FireProjectile *pxData;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
    if (pxMessage)
    {
        pxData = (Simp_Msg_FireProjectile *)pxMessage->m_pData;
        if (pxData)
        {
            Asura_Vector_3 pxToTarget = xDestination - *GetPosition();
            pxData->m_xPosition = *GetPosition();
            pxData->m_xPosition.y -= 2.0f;
            pxData->m_xDirection = pxToTarget;
            if (pxToTarget.MagnitudeSquared() > 625.0f)
            {
                pxData->m_xDirection.y -= 2.0f;
            }
            else if (pxToTarget.y < 0.0f)
            {
                pxData->m_xDirection.y -= 1.0f;
            }
            else
            {
                pxData->m_xDirection.y -= 0.5f;
            }
            pxData->m_xDirection.Normalise();
            pxData->m_fSpeed = 30.0f;
            pxData->m_fPower = m_axWeaponData[3].m_fDamageDone;
            pxData->m_eType = SIMP_PROJECTILE_BARREL;
            pxData->m_uTarget = 999;
            Send(pxMessage, GetGuid());
        }
        else
        {
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}

// The ape never flinches.
unsigned int Simp_ServerActor_StubbornApe::ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMsg)
{
    return 0;
}

// The ape is never knocked back.
bool Simp_ServerActor_StubbornApe::CanKnockBack(const Simp_Msg_Damage *pxMsg) const
{
    return false;
}
