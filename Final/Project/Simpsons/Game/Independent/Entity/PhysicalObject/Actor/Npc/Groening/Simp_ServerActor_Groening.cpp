// Server-side Matt Groening boss: classification (same as the client's), anim table, sphere collision proxy, no
// gravity. Drops power orbs when killed (if the actor can die).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_Groening.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999).
Simp_ServerActor_Groening::Simp_ServerActor_Groening(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999)
{
    Classification = SIMP_ENTITYCLASS_GROENING;
    m_uAnimTableHashID = 0x22ccb979;   // "bumblebeeman"
    SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERE);
    GetPhysicsObject()->SetFeelsGravity(false);
}

Simp_ServerActor_Groening::~Simp_ServerActor_Groening()
{
}

void Simp_ServerActor_Groening::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_Groening *pxGroening = new Simp_ServerActor_Groening(uGUID);
    if (pxGroening)
    {
        pxGroening->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

bool Simp_ServerActor_Groening::HandleMessage(const Asura_Message *pxMsg)
{
    return Simp_ServerActor_NPC::HandleMessage(pxMsg);
}

void Simp_ServerActor_Groening::Update()
{
    Simp_ServerActor_NPC::Update();
}

// Uses the physical object's death handling, skipping the actor's and the NPC's, then adds the power-orb drop.
void Simp_ServerActor_Groening::MakeDeadByMessage(const Simp_Msg_Damage *pxMsg)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMsg);
    if (m_bCanDie)
    {
        DropPowerOrb();
    }
}
