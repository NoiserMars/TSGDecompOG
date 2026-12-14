// Project entity chunk. Creates the level's game entities by classification. Server entities go through their
// class's static CreateFromChunkBuffer (the players also take the classification). Client entities are created
// directly or through their factory.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: it is defined before the HUD tables of Simp_Platform_HUD_IDs.h so that it is constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Asura_Chunk_Entity.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Entity_System.h"
#include "Axon_PickupViews.h"
#include "Simp_ServerEntity_DestructibleLight.h"
#include "Simp_ServerEntity_AdvancedLight.h"
#include "Simp_ServerEntity_Lift.h"
#include "Simp_ServerEntity_LardLadFlap.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_CameraVolume.h"
#include "Simp_ServerActor_Bunny.h"
#include "Simp_ServerActor_StubbornApe.h"
#include "Simp_ServerActor_LardLad.h"
#include "Simp_ServerActor_Selmatty.h"
#include "Simp_ServerActor_Groening.h"
#include "Simp_ServerActor_Shakespeare.h"
#include "Simp_ServerActor_Parachute.h"
#include "Simp_ServerEntity_NPCSpawner.h"
#include "Simp_ServerEntity_AdvancedVolumeTrigger.h"
#include "Simp_ServerEntity_DamageVolume.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_ServerEntity_StateTrigger.h"
#include "Simp_ServerEntity_Interactive.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Simp_ServerEntity_Respawn.h"
#include "Simp_ServerEntity_DeathVolume.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ServerEntity_Shover.h"
#include "Simp_ServerEntity_Updraft.h"
#include "Simp_ServerEntity_Trampoline.h"
#include "Simp_ServerEntity_DamagerObject.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ServerEntity_HandOfBuddhaPort.h"
#include "Simp_ServerEntity_HandOfBuddha_SnapToPoint.h"
#include "Simp_ServerEntity_SeeSaw.h"
#include "Simp_ServerNode_OrientedNode.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ServerEntity_Objective.h"
#include "Simp_ServerEntity_TransitionTrigger.h"
#include "Simp_ServerEntity_BartRing.h"
#include "Simp_ClientEntity_CameraVolume.h"
#include "Simp_ClientEntity_PFX_Effect.h"
#include "Simp_ClientEntity_Objective.h"
#include "Simp_ClientEntity_BartRing.h"
#include "Simp_Entity_Classification.h"

bool Asura_Chunk_Entity::Project_Process(const char *pcChunkBfr) const
{
    void (*pfnCreate)(unsigned int, const char *&) = 0;
    void (*pfnCreateWithClassification)(unsigned int, unsigned short, const char *&) = 0;

    switch (Classification) {
    case AsuraEntityClass_PhysicsObject:
        pfnCreate = Simp_ServerEntity_PhysicsObject::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_DestructibleLight:
        pfnCreate = Simp_ServerEntity_DestructibleLight::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_AdvancedLight:
        pfnCreate = Simp_ServerEntity_AdvancedLight::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_Lift:
        pfnCreate = Simp_ServerEntity_Lift::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_ACTOR:
        pfnCreate = Simp_ServerEntity_Actor::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_BART:
    case SIMP_ENTITYCLASS_HOMER:
    case SIMP_ENTITYCLASS_LISA:
    case SIMP_ENTITYCLASS_MARGE:
        pfnCreateWithClassification = Simp_ServerEntity_Player::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_CameraVolume:
        pfnCreate = Simp_ServerEntity_CameraVolume::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_NPC:
        pfnCreate = Simp_ServerActor_NPC::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_BUNNY:
        pfnCreate = Simp_ServerActor_Bunny::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_STUBBORNAPE:
        pfnCreate = Simp_ServerActor_StubbornApe::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_LARDLAD:
        pfnCreate = Simp_ServerActor_LardLad::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_SELMATTY:
        pfnCreate = Simp_ServerActor_Selmatty::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_GROENING:
        pfnCreate = Simp_ServerActor_Groening::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_SHAKESPEARE:
        pfnCreate = Simp_ServerActor_Shakespeare::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_PARACHUTE:
        pfnCreate = Simp_ServerActor_Parachute::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_NPCSPAWNER:
        pfnCreate = Simp_ServerEntity_NPCSpawner::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_AdvancedVolumeTrigger:
        pfnCreate = Simp_ServerEntity_AdvancedVolumeTrigger::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_DamageVolume:
        pfnCreate = Simp_ServerEntity_DamageVolume::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_INTERACTIONTRIGGER:
        pfnCreate = Simp_ServerEntity_InteractionTrigger::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_STATETRIGGER:
        pfnCreate = Simp_ServerEntity_StateTrigger::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_USABLEOBJECT:
        pfnCreate = Simp_ServerEntity_UsableObject::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_PICKUPOBJECT:
        pfnCreate = Simp_ServerEntity_PickupObject::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_INTERACTIVE:
        pfnCreate = Simp_ServerEntity_Interactive::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_STARTPOINT:
        pfnCreate = Simp_ServerEntity_StartPoint::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_RESPAWN:
        pfnCreate = Simp_ServerEntity_Respawn::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_DEATHVOLUME:
        pfnCreate = Simp_ServerEntity_DeathVolume::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_DESTRUCTIBLEOBJECT:
        pfnCreate = Simp_ServerEntity_DestructibleObject::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_SHOVER:
        pfnCreate = Simp_ServerEntity_Shover::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_UPDRAFT:
        pfnCreate = Simp_ServerEntity_Updraft::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_TRAMPOLINE:
        pfnCreate = Simp_ServerEntity_Trampoline::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_DAMAGEROBJECT:
        pfnCreate = Simp_ServerEntity_DamagerObject::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_HANDOFBUDDHA:
        pfnCreate = Simp_ServerEntity_HandOfBuddha::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_HANDOFBUDDHAPORT:
        pfnCreate = Simp_ServerEntity_HandOfBuddhaPort::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_HANDOFBUDDHA_SNAPTOPOINT:
        pfnCreate = Simp_ServerEntity_HandOfBuddha_SnapToPoint::CreateFromChunkBuffer;
        break;
    case 0x8008:   // these classifications create nothing here
    case SIMP_ENTITYCLASS_MAGGIE:
    case SIMP_ENTITYCLASS_PROJECTILE:
        break;
    case SIMP_ENTITYCLASS_SEESAW:
        pfnCreate = Simp_ServerEntity_SeeSaw::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_OrientedNode:
    case SIMP_ENTITYCLASS_ORIENTEDNODE:
        pfnCreate = Simp_ServerNode_OrientedNode::CreateFromChunkBuffer;
        break;
    case AsuraEntityClass_GuardZone:
    case SIMP_ENTITYCLASS_GUARDZONE:
        pfnCreate = Simp_ServerNode_GuardZone::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_OBJECTIVE:
        pfnCreate = Simp_ServerEntity_Objective::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_TRANSITIONTRIGGER:
        pfnCreate = Simp_ServerEntity_TransitionTrigger::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_BARTRING:
        pfnCreate = Simp_ServerEntity_BartRing::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_LARDLADFLAP:
        pfnCreate = Simp_ServerEntity_LardLadFlap::CreateFromChunkBuffer;
        break;
    }

    if (pfnCreate) {
        pfnCreate(Guid, pcChunkBfr);
        return true;
    } else if (pfnCreateWithClassification) {
        pfnCreateWithClassification(Guid, Classification, pcChunkBfr);
        return true;
    }
    return false;
}

bool Asura_Chunk_Entity::Project_ProcessClientEntities(const char *pcChunkBfr) const
{
    void (*pfnCreate)(unsigned int, const char *&) = 0;

    switch (Classification) {
    case AsuraEntityClass_CameraVolume:
        new Simp_ClientEntity_CameraVolume(Guid, pcChunkBfr);
        return true;
    case AsuraEntityClass_PFX_Effect:
        Asura_Entity_System::SetNextClientGuid(Guid);
        new Simp_ClientEntity_PFX_Effect(pcChunkBfr);
        return true;
    case SIMP_ENTITYCLASS_OBJECTIVE:
        pfnCreate = Simp_ClientEntity_Objective::CreateFromChunkBuffer;
        break;
    case SIMP_ENTITYCLASS_BARTRING:
        pfnCreate = Simp_ClientEntity_BartRing::CreateFromChunkBuffer;
        break;
    }

    if (pfnCreate) {
        pfnCreate(Guid, pcChunkBfr);
        return true;
    }
    return false;
}
