#ifndef SIMP_ENTITY_CLASSIFICATION_H
#define SIMP_ENTITY_CLASSIFICATION_H

// Project entity classifications, starting at the engine's ProjectSpecific value. Each entity class stores its
// value in Classification. The comments name the classes whose ctors store it.
enum SIMP_ENTITY_CLASSIFICATION {
    SIMP_ENTITYCLASS_ACTOR = 0x8001,         // Simp_ServerEntity_Actor, Simp_ClientEntity_Actor
    SIMP_ENTITYCLASS_PLAYER = 0x8002,        // Simp_ServerEntity_Player
    SIMP_ENTITYCLASS_NPC = 0x8003,           // Simp_ServerActor_NPC, Simp_ClientActor_NPC and the client buddies / Bender
    SIMP_ENTITYCLASS_USABLEOBJECT = 0x8004,  // Simp_ServerEntity_UsableObject, Simp_ClientEntity_UsableObject
    SIMP_ENTITYCLASS_PICKUPOBJECT = 0x8005,  // Simp_ServerEntity_PickupObject, Simp_ClientEntity_PickupObject
    SIMP_ENTITYCLASS_DESTRUCTIBLEOBJECT = 0x8006, // Simp_ServerEntity_DestructibleObject, Simp_ClientEntity_DestructibleObject
    SIMP_ENTITYCLASS_STARTPOINT = 0x8007,    // Simp_ServerEntity_StartPoint
    SIMP_ENTITYCLASS_BART = 0x8009,          // Simp_ServerEntity_Bart, Simp_ClientEntity_Bart
    SIMP_ENTITYCLASS_HOMER = 0x800a,         // Simp_ServerEntity_Homer, Simp_ClientEntity_Homer
    SIMP_ENTITYCLASS_LISA = 0x800b,          // Simp_ServerEntity_Lisa, Simp_ClientEntity_Lisa
    SIMP_ENTITYCLASS_MAGGIE = 0x800c,        // Simp_ServerEntity_Maggie, Simp_ClientEntity_Maggie
    SIMP_ENTITYCLASS_MARGE = 0x800d,         // Simp_ServerEntity_Marge, Simp_ClientEntity_Marge
    SIMP_ENTITYCLASS_SHOVER = 0x800e,        // Simp_ServerEntity_Shover
    SIMP_ENTITYCLASS_PROJECTILE = 0x800f,    // Simp_ServerEntity_Projectile, Simp_ClientEntity_Projectile
    SIMP_ENTITYCLASS_UPDRAFT = 0x8010,       // Simp_ServerEntity_Updraft
    SIMP_ENTITYCLASS_BUNNY = 0x8011,         // Simp_ServerActor_Bunny, Simp_ClientActor_Bunny
    SIMP_ENTITYCLASS_TRAMPOLINE = 0x8012,    // Simp_ServerEntity_Trampoline, Simp_ClientEntity_Trampoline
    SIMP_ENTITYCLASS_INTERACTIVE = 0x8013,   // Simp_ServerEntity_Interactive, Simp_ClientEntity_Interactive
    SIMP_ENTITYCLASS_HANDOFBUDDHA = 0x8014,  // Simp_ServerEntity_HandOfBuddha, Simp_ClientEntity_HandOfBuddha
    SIMP_ENTITYCLASS_RESPAWN = 0x8015,       // Simp_ServerEntity_Respawn
    SIMP_ENTITYCLASS_DEATHVOLUME = 0x8016,   // Simp_ServerEntity_DeathVolume
    SIMP_ENTITYCLASS_NPCSPAWNER = 0x8017,    // Simp_ServerEntity_NPCSpawner
    SIMP_ENTITYCLASS_HANDOFBUDDHAPORT = 0x8018, // Simp_ServerEntity_HandOfBuddhaPort
    SIMP_ENTITYCLASS_HANDOFBUDDHA_SNAPTOPOINT = 0x8019, // Simp_ServerEntity_HandOfBuddha_SnapToPoint
    SIMP_ENTITYCLASS_INTERACTIONTRIGGER = 0x801a, // Simp_ServerEntity_InteractionTrigger
    SIMP_ENTITYCLASS_SEESAW = 0x801b,        // Simp_ServerEntity_SeeSaw, Simp_ClientEntity_SeeSaw
    SIMP_ENTITYCLASS_ORIENTEDNODE = 0x801d,  // Simp_ServerNode_OrientedNode
    SIMP_ENTITYCLASS_GUARDZONE = 0x801e,     // Simp_ServerNode_GuardZone
    SIMP_ENTITYCLASS_DAMAGEROBJECT = 0x801f, // Simp_ServerEntity_DamagerObject, Simp_ClientEntity_DamagerObject
    SIMP_ENTITYCLASS_STUBBORNAPE = 0x8020,   // Simp_ServerActor_StubbornApe, Simp_ClientActor_StubbornApe
    SIMP_ENTITYCLASS_LARDLAD = 0x8021,       // Simp_ServerActor_LardLad, Simp_ClientActor_LardLad
    SIMP_ENTITYCLASS_OBJECTIVE = 0x8022,     // Simp_ServerEntity_Objective, Simp_ClientEntity_Objective
    SIMP_ENTITYCLASS_SELMATTY = 0x8023,      // Simp_ServerActor_Selmatty, Simp_ClientActor_Selmatty
    SIMP_ENTITYCLASS_TRANSITIONTRIGGER = 0x8024, // Simp_ServerEntity_TransitionTrigger
    SIMP_ENTITYCLASS_GROENING = 0x8025,      // Simp_ServerActor_Groening, Simp_ClientActor_Groening
    SIMP_ENTITYCLASS_SHAKESPEARE = 0x8026,   // Simp_ServerActor_Shakespeare, Simp_ClientActor_Shakespeare
    SIMP_ENTITYCLASS_BARTRING = 0x8027,      // Simp_ServerEntity_BartRing, Simp_ClientEntity_BartRing
    SIMP_ENTITYCLASS_LARDLADFLAP = 0x8028,   // Simp_ServerEntity_LardLadFlap
    SIMP_ENTITYCLASS_STATETRIGGER = 0x8029,  // Simp_ServerEntity_StateTrigger
    SIMP_ENTITYCLASS_PARACHUTE = 0x802a      // Simp_ServerActor_Parachute
};

#endif
