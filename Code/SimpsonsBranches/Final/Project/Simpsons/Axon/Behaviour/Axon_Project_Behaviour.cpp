// Base project behaviour, holds its brain. Creates a child of a given type through the brain (activated and
// linked, else destroyed); destroys a linked child of a given type.
// CheckForPlayerSwitch: target player character went inactive in a player switch -> retarget to the active entity
// of the same character type (the human player for an AI-controlled target, else the buddy NPC).
// RequestDodgeBehaviour creates a dodge child (type 1025) with the dodge dir.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour.h"
#include "Axon_BehaviourViews.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Messages.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientEntity_Actor.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_HashedList.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Behaviour::Axon_Project_Behaviour(Axon_Project_Brain *pxBrain, const unsigned int uType)
    : Axon_Behaviour(uType), m_pxBrain(pxBrain)
{
}

Axon_Project_Behaviour::~Axon_Project_Behaviour()
{
}

// Creates, activates and links a child behaviour. A child that fails to activate is destroyed.
bool Axon_Project_Behaviour::CreateChildWithType(const unsigned int uType, const Asura_Message *pxMessage)
{
    Axon_Behaviour *pxNewBehaviour = m_pxBrain->CreateBehaviour(uType, pxMessage);
    if (pxNewBehaviour)
    {
        if (pxNewBehaviour->DoActivate())
        {
            LinkChild(pxNewBehaviour);
            return true;
        }
        else
        {
            m_pxBrain->DestroyBehaviour(pxNewBehaviour);
        }
    }

    return false;
}

// Unlinks, deactivates and destroys the first child of the given type.
void Axon_Project_Behaviour::DestroyChildWithType(const unsigned int uType)
{
    Axon_Behaviour *pxBehaviour = UnlinkChildWithType(this, uType, false);

    if (pxBehaviour)
    {
        pxBehaviour->DoDeactivate();
        m_pxBrain->DestroyBehaviour(pxBehaviour);
    }
}

// The base behaviour has nothing to reset.
void Axon_Project_Behaviour::ResetState()
{
}

// NOTE: the two iterators are declared in branch order, as the original build needs.
bool Axon_Project_Behaviour::CheckForPlayerSwitch(unsigned int &uTargetGuid) const
{
    Simp_ServerEntity_Actor *pxTarget = Simp_ServerEntity_Actor::FindEntity(uTargetGuid);
    if (pxTarget && Simp_ClientEntity_Actor::IsPlayerCharacter(pxTarget->m_eCharacterType))
    {
        if (pxTarget->m_pxBrain)
        {
            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done();
                 xIt.Next())
            {
                const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
                if (pxPlayer->m_eCharacterType == pxTarget->m_eCharacterType)
                {
                    m_pxBrain->m_uCurrentTargetGuid = uTargetGuid = pxPlayer->Guid;
                    return true;
                }
            }
        }
        else
        {
            for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done();
                 xIt.Next())
            {
                const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                if (pxBuddy->m_eCharacterType == pxTarget->m_eCharacterType)
                {
                    m_pxBrain->m_uCurrentTargetGuid = uTargetGuid = pxBuddy->Guid;
                    return true;
                }
            }
        }
    }

    return false;
}

// The bool parameter is never read.
bool Axon_Project_Behaviour::RequestDodgeBehaviour(const Asura_Vector_3 &xDodgeDirection, bool bUnusedFlag)
{
    bool bResult = false;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_DODGE, sizeof(Axon_Msg_Dodge), 0, 0);
    if (pxMessage)
    {
        Axon_Msg_Dodge *pxData = (Axon_Msg_Dodge *)pxMessage->m_pData;
        if (pxData)
        {
            pxData->m_xDirection = xDodgeDirection;
            pxData->m_bFlag = true;
        }
        if (CreateChildWithType(1025, pxMessage))
            bResult = true;
        Asura_Network::DestroyMessage(pxMessage);
    }
    return bResult;
}
