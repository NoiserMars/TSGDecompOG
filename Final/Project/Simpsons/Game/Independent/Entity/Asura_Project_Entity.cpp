// Project entity hooks. Simp_Core::EarlyInitialise installs the three Simp_Entity_System members that take a meta
// guid. 2010..2013 = a player and its buddy, 2020..2023 = a player, 2030 = every buddy, 2040 = the mob. For message
// delivery, 1000 / 1001 = the player that controller controls (else the other one).
// The engine's client creation asks Project_ClientCreateEntity about project messages. Client updates create the
// client entity through its class's Create; message 109 creates an advanced light.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Asura_Entity_System.h"
#include "Asura_Project_Entity.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_HashedList.h"
#include "Asura_Entity_Classification.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Matrix_3x3.h"
#include "RVL_Mtx.h"
#include "Asura_ServerNode_GamesceneAttractor.h"
#include "Asura_Attractor_EntityViews.h"
#include "Axon_Project_Brain.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientEntity_AdvancedLight.h"
#include "Simp_ClientEntity_PhysicsObject.h"
#include "Simp_ClientEntity_Lift.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_ClientActor_Bunny.h"
#include "Simp_ClientActor_StubbornApe.h"
#include "Simp_ClientActor_LardLad.h"
#include "Simp_ClientActor_Selmatty.h"
#include "Simp_ClientActor_Groening.h"
#include "Simp_ClientActor_Shakespeare.h"
#include "Simp_ClientActor_Parachute.h"
#include "Simp_ClientEntity_UsableObject.h"
#include "Simp_ClientEntity_PickupObject.h"
#include "Simp_ClientEntity_Interactive.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Simp_ClientEntity_Trampoline.h"
#include "Simp_ClientEntity_DamagerObject.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_ClientEntity_Homer.h"
#include "Simp_ClientEntity_Lisa.h"
#include "Simp_ClientEntity_Maggie.h"
#include "Simp_ClientEntity_Marge.h"
#include "Simp_ClientEntity_Projectile.h"
#include "Simp_ClientEntity_HandOfBuddha.h"
#include "Simp_ClientEntity_SeeSaw.h"
#include "Simp_ClientEntity_LardLadFlap.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// Accessors this file needs from their class headers. A brain counts as on a gamescene while its first behaviour
// is the gamescene behaviour (type 5).
inline bool Axon_Brain::IsOnGamescene() const
{
    Axon_Behaviour *pxBehaviour = m_pxFirstBehaviour;
    return (pxBehaviour ? pxBehaviour->GetType() : 0) == 5;
}
inline unsigned int Asura_ServerNode_GamesceneAttractor::GetTargetCondition() const
{
    return m_uTargetCondition;
}
inline float Asura_ServerNode_GamesceneAttractor::GetTargetRange() const
{
    return m_fTargetRange;
}

static bool HandleClientEntityCreationFromUpdate(const Asura_Message *pxMsg);

// Messages the client accepts without creating anything return true. A client update creates the entity by its
// classification. Message 109 creates a client advanced light.
bool Asura_Entity_System::Project_ClientCreateEntity(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
    case ASURA_MSG_DEACTIVATE:
        return true;
    case ASURA_MSGID_TELEPORT:
        return true;
    case ASURA_MSG_HIDE:
    case ASURA_MSG_UNHIDE:
        return true;
    case ASURA_MSG_AXON_GAMESCENE_ANIM_SEQUENCE:
    case SIMP_MSGID_MOVE:
        return true;
    case ASURA_MSG_CLIENTUPDATE:
        return HandleClientEntityCreationFromUpdate(pxMsg);
    case 109:                                           // the server advanced light's create message
        Simp_ClientEntity_AdvancedLight::Create(pxMsg);
        return true;
    case SIMP_MSGID_PLAY_DIALOGUE_EVENT:                                        // the dialogue-event message
        return true;
    }

    return false;
}

// Delivers a message addressed to a meta guid.
bool Simp_Entity_System::DeliverMessageToMetaGUID(const Asura_Message *pxMsg)
{
    switch (pxMsg->To) {
    case SIMP_GUID_HOMER:
    case SIMP_GUID_BART:
    case SIMP_GUID_LISA:
    case SIMP_GUID_MARGE: {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(pxMsg->To);
        if (pxPlayer)
            pxPlayer->HandleMessage(pxMsg);

        Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindBuddyForMetaGUID(pxMsg->To);
        if (pxNPC)
            pxNPC->HandleMessage(pxMsg);

        return pxPlayer || pxNPC;
    }
    case SIMP_GUID_HOMER_PLAYER:
    case SIMP_GUID_BART_PLAYER:
    case SIMP_GUID_LISA_PLAYER:
    case SIMP_GUID_MARGE_PLAYER: {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(pxMsg->To);
        if (pxPlayer) {
            pxPlayer->HandleMessage(pxMsg);
            return true;
        }
        break;
    }
    case SIMP_GUID_ALL_BUDDIES: {
        Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies);
        while (!xIt.Done()) {
            xIt.GetCurrent()->HandleMessage(pxMsg);
            xIt.Next();
        }
        return true;
    }
    case SIMP_GUID_MOB: {
        Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xMob);
        while (!xIt.Done()) {
            xIt.GetCurrent()->HandleMessage(pxMsg);
            xIt.Next();
        }
        return true;
    }
    case 1000:
    case 1001:
        // Message 0x8028 goes to the player that controller controls, else to the other controller's player.
        if (pxMsg->m_usMsgID == SIMP_MSGID_START_DDR_MODE) {
            unsigned int uOtherController = pxMsg->To == 1001 ? 1000 : 1001;
            Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerControlledBy(pxMsg->To);
            Simp_ServerEntity_Player *pxOtherPlayer = Simp_ServerEntity_Player::FindPlayerControlledBy(uOtherController);
            if (pxPlayer)
                pxPlayer->HandleMessage(pxMsg);
            else if (pxOtherPlayer)
                pxOtherPlayer->HandleMessage(pxMsg);
            return true;
        }
        break;
    }

    return false;
}

// Teleports the entities a meta guid names. A buddy standing in a gamescene gets told to leave it.
bool Simp_Entity_System::TeleportServerEntity(const unsigned int uGuidToTeleport, const Asura_Vector_3 &xPosition,
                                              const Asura_Quat &xOrientation)
{
    Asura_Matrix_3x3 xOrientationMatrix;
    xOrientation.ToMatrix(xOrientationMatrix);

    switch (uGuidToTeleport) {
    case SIMP_GUID_HOMER:
    case SIMP_GUID_BART:
    case SIMP_GUID_LISA:
    case SIMP_GUID_MARGE: {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(uGuidToTeleport);
        if (pxPlayer)
            pxPlayer->TeleportTo(xPosition, xOrientationMatrix, true);

        Simp_ServerActor_NPC *pxActor = Simp_ServerActor_NPC::FindBuddyForMetaGUID(uGuidToTeleport);
        if (pxActor) {
            pxActor->TeleportTo(xPosition, xOrientationMatrix, true);

            Axon_Project_Brain *pxBrain = pxActor->m_pxBrain;
            if (pxBrain && pxBrain->IsOnGamescene()) {
                Asura_Message *pxLeaveGamesceneMessage =
                    Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI, 0, 0, 0);
                if (pxLeaveGamesceneMessage) {
                    pxLeaveGamesceneMessage->To = pxActor->GetGuid();
                    pxLeaveGamesceneMessage->From = ASURA_GUID_SERVER;
                    Asura_Network::Send(pxLeaveGamesceneMessage, true, true);
                }
            }
        }
        return true;
    }
    case SIMP_GUID_HOMER_PLAYER:
    case SIMP_GUID_BART_PLAYER:
    case SIMP_GUID_LISA_PLAYER:
    case SIMP_GUID_MARGE_PLAYER: {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(uGuidToTeleport);
        if (pxPlayer)
            pxPlayer->TeleportTo(xPosition, xOrientationMatrix, true);
        return true;
    }
    case SIMP_GUID_ALL_BUDDIES: {
        Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies);
        while (!xIt.Done()) {
            Simp_ServerActor_NPC *pxActor = xIt.GetCurrent();
            if (pxActor) {
                pxActor->TeleportTo(xPosition, xOrientationMatrix, true);

                Axon_Project_Brain *pxBrain = pxActor->m_pxBrain;
                if (pxBrain && pxBrain->IsOnGamescene()) {
                    Asura_Message *pxLeaveGamesceneMessage =
                        Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI, 0, 0, 0);
                    if (pxLeaveGamesceneMessage) {
                        pxLeaveGamesceneMessage->To = pxActor->GetGuid();
                        pxLeaveGamesceneMessage->From = ASURA_GUID_SERVER;
                        Asura_Network::Send(pxLeaveGamesceneMessage, true, true);
                    }
                }
            }
            xIt.Next();
        }
        return true;
    }
    case SIMP_GUID_MOB:
        return true;
    }

    return false;
}

// Sends an attractor's pulse to one physical object. Living objects only, and only within the attractor's range
// unless its target condition is set.
void Simp_Entity_System::AttractServerEntity(const Asura_ServerEntity_PhysicalObject *pxPhysicalObject,
                                             const Asura_ServerNode_GamesceneAttractor *pxAttractor)
{
    if (!pxPhysicalObject)
        return;

    if (pxPhysicalObject->IsDead())
        return;

    if (pxAttractor->GetTargetCondition() == 0) {
        if ((*pxPhysicalObject->GetPosition() - pxAttractor->m_xPosition).MagnitudeSquared() >
            pxAttractor->GetTargetRange() * pxAttractor->GetTargetRange())
            return;
    }

    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE,
                                                            sizeof(Axon_Msg_Gamescene_Attractor_Node_Pulse), 0, 0);
    if (pxMessage) {
        Axon_Msg_Gamescene_Attractor_Node_Pulse *pxData = (Axon_Msg_Gamescene_Attractor_Node_Pulse *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uAttractorGuid = pxAttractor->GetGuid();
            pxData->m_xAttractorPosition = pxAttractor->m_xPosition;
            pxData->m_uAttractorCondition = pxAttractor->GetTargetCondition();

            pxMessage->To = pxPhysicalObject->GetGuid();
            pxMessage->From = pxAttractor->GetGuid();

            Asura_Network::Send(pxMessage, true, true);
        }
    }
}

// Attractor's project hook. Sends its pulse to the entities a meta guid names.
bool Simp_Entity_System::SendAttractionPulseToMetaGUID(const unsigned int uGuidToAttract,
                                                       const Asura_ServerNode_GamesceneAttractor *pxAttractor)
{
    switch (uGuidToAttract) {
    case SIMP_GUID_HOMER:
    case SIMP_GUID_BART:
    case SIMP_GUID_LISA:
    case SIMP_GUID_MARGE: {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(uGuidToAttract);
        if (pxPlayer)
            AttractServerEntity(pxPlayer, pxAttractor);

        Simp_ServerActor_NPC *pxActor = Simp_ServerActor_NPC::FindBuddyForMetaGUID(uGuidToAttract);
        if (pxActor)
            AttractServerEntity(pxActor, pxAttractor);

        return true;
    }
    case SIMP_GUID_HOMER_PLAYER:
    case SIMP_GUID_BART_PLAYER:
    case SIMP_GUID_LISA_PLAYER:
    case SIMP_GUID_MARGE_PLAYER: {
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForMetaGUID(uGuidToAttract);
        if (pxPlayer)
            AttractServerEntity(pxPlayer, pxAttractor);
        return true;
    }
    case SIMP_GUID_ALL_BUDDIES: {
        Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies);
        while (!xIt.Done()) {
            const Simp_ServerActor_NPC *pxActor = xIt.GetCurrent();
            if (pxActor)
                AttractServerEntity(pxActor, pxAttractor);
            xIt.Next();
        }
        return true;
    }
    case SIMP_GUID_MOB: {
        Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xMob);
        while (!xIt.Done()) {
            const Simp_ServerActor_NPC *pxActor = xIt.GetCurrent();
            if (pxActor)
                AttractServerEntity(pxActor, pxAttractor);
            xIt.Next();
        }
        return true;
    }
    }

    return false;
}

// Creates the client entity a client-update message names, by the message's entity classification. 0x800e / 0x8010 /
// 0x801a are server-only classes. 17 (advanced light) and 19 ask the server for the entity's create message instead.
static bool HandleClientEntityCreationFromUpdate(const Asura_Message *pxMsg)
{
    bool bHandled = false;
    void (*pfnCreate)(const Asura_Message *) = 0;

    switch (pxMsg->m_usEntityClassification) {
    case AsuraEntityClass_PhysicsObject: pfnCreate = Simp_ClientEntity_PhysicsObject::Create; break;
    case AsuraEntityClass_DestructibleLight: pfnCreate = Simp_ClientEntity_PhysicsObject::Create; break;
    case AsuraEntityClass_Lift: pfnCreate = Simp_ClientEntity_Lift::Create; break;

    case SIMP_ENTITYCLASS_NPC:
        pfnCreate = Simp_ClientActor_NPC::Create;
        break;
    case SIMP_ENTITYCLASS_BUNNY:
        pfnCreate = Simp_ClientActor_Bunny::Create;
        break;
    case SIMP_ENTITYCLASS_STUBBORNAPE:
        pfnCreate = Simp_ClientActor_StubbornApe::Create;
        break;
    case SIMP_ENTITYCLASS_LARDLAD:
        pfnCreate = Simp_ClientActor_LardLad::Create;
        break;
    case SIMP_ENTITYCLASS_SELMATTY:
        pfnCreate = Simp_ClientActor_Selmatty::Create;
        break;
    case SIMP_ENTITYCLASS_GROENING:
        pfnCreate = Simp_ClientActor_Groening::Create;
        break;
    case SIMP_ENTITYCLASS_SHAKESPEARE:
        pfnCreate = Simp_ClientActor_Shakespeare::Create;
        break;
    case SIMP_ENTITYCLASS_PARACHUTE:
        pfnCreate = Simp_ClientActor_Parachute::Create;
        break;
    case SIMP_ENTITYCLASS_USABLEOBJECT:
        pfnCreate = Simp_ClientEntity_UsableObject::Create;
        break;
    case SIMP_ENTITYCLASS_PICKUPOBJECT:
        pfnCreate = Simp_ClientEntity_PickupObject::Create;
        break;
    case SIMP_ENTITYCLASS_INTERACTIVE:
        pfnCreate = Simp_ClientEntity_Interactive::Create;
        break;
    case SIMP_ENTITYCLASS_DESTRUCTIBLEOBJECT:
        pfnCreate = Simp_ClientEntity_DestructibleObject::Create;
        break;
    case SIMP_ENTITYCLASS_TRAMPOLINE:
        pfnCreate = Simp_ClientEntity_Trampoline::Create;
        break;
    case SIMP_ENTITYCLASS_DAMAGEROBJECT:
        pfnCreate = Simp_ClientEntity_DamagerObject::Create;
        break;

    case SIMP_ENTITYCLASS_SHOVER:
    case SIMP_ENTITYCLASS_UPDRAFT:
    case SIMP_ENTITYCLASS_INTERACTIONTRIGGER:
        return true;

    case SIMP_ENTITYCLASS_BART:
        pfnCreate = Simp_ClientEntity_Bart::Create;
        break;
    case SIMP_ENTITYCLASS_HOMER:
        pfnCreate = Simp_ClientEntity_Homer::Create;
        break;
    case SIMP_ENTITYCLASS_LISA:
        pfnCreate = Simp_ClientEntity_Lisa::Create;
        break;
    case SIMP_ENTITYCLASS_MAGGIE:
        pfnCreate = Simp_ClientEntity_Maggie::Create;
        break;
    case SIMP_ENTITYCLASS_MARGE:
        pfnCreate = Simp_ClientEntity_Marge::Create;
        break;
    case SIMP_ENTITYCLASS_PROJECTILE:
        pfnCreate = Simp_ClientEntity_Projectile::Create;
        break;
    case SIMP_ENTITYCLASS_HANDOFBUDDHA:
        pfnCreate = Simp_ClientEntity_HandOfBuddha::Create;
        break;
    case SIMP_ENTITYCLASS_HANDOFBUDDHAPORT:
        pfnCreate = Simp_ClientEntity_Interactive::Create;
        break;
    case SIMP_ENTITYCLASS_SEESAW:
        pfnCreate = Simp_ClientEntity_SeeSaw::Create;
        break;
    case SIMP_ENTITYCLASS_LARDLADFLAP:
        pfnCreate = Simp_ClientEntity_LardLadFlap::Create;
        break;

    case AsuraEntityClass_AdvancedLight:
    case 19: {
        // The request carries the classification.
        Asura_Message *pxRequestMessage = Asura_Network::CreateMessage(ASURA_MSG_CLIENT_REQUESTCREATEMSG, 0,
                                                                       pxMsg->m_usEntityClassification, 0);
        if (pxRequestMessage) {
            pxRequestMessage->To = pxMsg->From;
            pxRequestMessage->From = Asura_Network::GetClientID();
            Asura_Network::Send(pxRequestMessage, true, true);
        }
        bHandled = true;
        break;
    }
    }

    if (pfnCreate) {
        pfnCreate(pxMsg);
        bHandled = true;
    }

    return bHandled;
}
