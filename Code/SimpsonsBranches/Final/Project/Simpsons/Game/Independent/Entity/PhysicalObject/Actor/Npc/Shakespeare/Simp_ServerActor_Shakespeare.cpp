// Server-side Shakespeare boss. His boss behaviour calls Fire with the target's pos; Fire sends the actor itself a
// fire-projectile message from a marker on the client actor's shape towards that pos, with weapon 3's power.
// Drops power orbs when killed (if the actor can die).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_Shakespeare.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_ClientEntity_ActorViews.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999).
Simp_ServerActor_Shakespeare::Simp_ServerActor_Shakespeare(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999),
      m_bFiringQuill(false)
{
    Classification = SIMP_ENTITYCLASS_SHAKESPEARE;
}

Simp_ServerActor_Shakespeare::~Simp_ServerActor_Shakespeare()
{
}

void Simp_ServerActor_Shakespeare::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_Shakespeare *pxShakespeare = new Simp_ServerActor_Shakespeare(uGUID);
    if (pxShakespeare)
    {
        pxShakespeare->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

bool Simp_ServerActor_Shakespeare::HandleMessage(const Asura_Message *pxMessage)
{
    return Simp_ServerActor_NPC::HandleMessage(pxMessage);
}

void Simp_ServerActor_Shakespeare::Update()
{
    Simp_ServerActor_NPC::Update();
}

// Fires a projectile at the destination from the given marker. The aim is lowered by 0.3 before normalising.
// A message with no payload gets destroyed.
void Simp_ServerActor_Shakespeare::Fire(const Asura_Vector_3 xDestination, unsigned int uMarker)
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
                pxData->m_eType = SIMP_PROJECTILE_SKULL;
                pxData->m_fPower = m_axWeaponData[3].m_fDamageDone;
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
void Simp_ServerActor_Shakespeare::MakeDeadByMessage(const Simp_Msg_Damage *pxMsg)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMsg);
    if (m_bCanDie)
    {
        DropPowerOrb();
    }
}
