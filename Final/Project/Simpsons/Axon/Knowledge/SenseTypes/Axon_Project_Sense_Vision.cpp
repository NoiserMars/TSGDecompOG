// Project vision sense. Each update: entries age out after s_fVisionDuration, then every hostile, active, undazed
// actor in range and FOV (and inside the brain's guard zone, if it has one) with clear LOS from the eye gets its
// entry refreshed or added. Newly seen player character -> the NPC's "PC sighted" line, once. Player inside the
// taunt range -> one taunt, re-armed beyond the reset range.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Messages.h"
#include "Axon_Behaviour.h"
#include "Axon_Sense_Types.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Dialogue_Manager.h"
#include "Simp_LOS.h"
#include "Asura_Physics_Object.h"
#include "Asura_Collision_Object.h"
#include "Asura_Blueprint.h"
#include "Asura_CommandConsole.h"
#include "Asura_Message.h"
#include "Asura_HashedList.h"
#include "Asura_mempool.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Vector_3.h"
#include "Asura_Maths.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

float Axon_Project_Sense_Vision::s_fVisionDuration = 2.0f;
float Axon_Project_Sense_Vision::s_fDialogueTauntRange = 1.0f;
float Axon_Project_Sense_Vision::s_fDialogueTauntResetRange = 2.0f;

// Keyed insert/remove for the vision list. The bucket is the entry's source guid.
template <> inline void Asura_Hashed_List<Axon_Knowledge>::AddToList(Axon_Knowledge *object)
{
    unsigned int index = object->m_uSourceGuid & (m_uHashSize - 1);
    Asura_Hashed_Node<Axon_Knowledge> *node = new Asura_Hashed_Node<Axon_Knowledge>;
    node->m_pxObject = object;
    node->m_pxNext = m_ppxHeadOfList[index];
    node->m_bDeleted = false;
    m_ppxHeadOfList[index] = node;
}
template <> inline void Asura_Hashed_List<Axon_Knowledge>::RemoveFromList(Axon_Knowledge *object)
{
    unsigned int index = object->m_uSourceGuid & (m_uHashSize - 1);
    Asura_Hashed_Node<Axon_Knowledge> *previous = 0;
    for (Asura_Hashed_Node<Axon_Knowledge> *node = m_ppxHeadOfList[index]; node; previous = node, node = node->m_pxNext) {
        if (node->m_pxObject == object) {
            if (m_uNumIterationsInProgress) {
                node->m_bDeleted = true;
            } else {
                if (previous)
                    previous->m_pxNext = node->m_pxNext;
                else
                    m_ppxHeadOfList[index] = node->m_pxNext;
                delete node;
            }
            return;
        }
    }
}

// Type of the brain's current (first) behaviour, or 0 if there isn't one.
static inline unsigned int GetCurrentBehaviourType(const Axon_Brain *pxBrain)
{
    return pxBrain->m_pxFirstBehaviour ? pxBrain->m_pxFirstBehaviour->GetType() : 0;
}

// Live (not deleted) vision entry from a source, if there is one. No source (999) has none.
static inline Axon_Knowledge *FindVisionKnowledge(const Asura_Hashed_List<Axon_Knowledge> &xList, unsigned int uSourceGuid)
{
    Axon_Knowledge *pxKnowledge;
    Asura_Hashed_Node<Axon_Knowledge> *node;
    if (uSourceGuid == ASURA_GUID_UNREGISTERED) return 0;
    for (node = xList.m_ppxHeadOfList[uSourceGuid & (xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
        pxKnowledge = node->m_pxObject;
        if (uSourceGuid == pxKnowledge->m_uSourceGuid && !node->m_bDeleted)
            return pxKnowledge;
    }
    return 0;
}

// Eye position: this sense's actor's position, lowered by 0.9 of its collision box height (at most 2.0).
static inline void GetHeadPosition(const Axon_Project_Sense_Vision *pxSense, Asura_Vector_3 &xPosition)
{
    xPosition = *pxSense->m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition();
    const Asura_Collision_Object *pxCollisionObject =
        pxSense->m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->m_pxDynamicObject
            ? pxSense->m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->m_pxDynamicObject->GetCollisionObject()
            : 0;
    if (pxCollisionObject) {
        float fOffset = 0.9f * (pxCollisionObject->m_xBoundingBox.MaxY - pxCollisionObject->m_xBoundingBox.MinY);
        xPosition.y -= (fOffset < 2.0f) ? fOffset : 2.0f;
    }
}

Axon_Project_Sense_Vision::Axon_Project_Sense_Vision(Axon_Project_Knowledge_System *pxKnowledgeSystem)
    : Axon_Sense_Vision(pxKnowledgeSystem), m_pxKnowledgeSystem(pxKnowledgeSystem)
{
    m_fRange = 60.0f;
}

Axon_Project_Sense_Vision::~Axon_Project_Sense_Vision()
{
}

// The console ranges are FLT_MIN / FLT_MAX.
void Axon_Project_Sense_Vision::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Dialogue.TauntRange", &s_fDialogueTauntRange, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Dialogue.TauntResetRange", &s_fDialogueTauntResetRange, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

void Axon_Project_Sense_Vision::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    Asura_Value xValue;
    if (xBlueprint.GetParameterValue(0x2d5e1b05, xValue))    // "Vision Range"
        m_fRange = xValue.GetFloatValue();
}

void Axon_Project_Sense_Vision::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;

    Axon_Sense_Vision::ReadFromChunkStream(xStream);
}

void Axon_Project_Sense_Vision::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;

    Axon_Sense_Vision::WriteToChunkStream(xStream);
}

void Axon_Project_Sense_Vision::Update(const float fTimeslice)
{
    Simp_ServerActor_NPC *pxNPC;
    Axon_Knowledge *pxKnowledge;
    for (Asura_Hashed_List_UncountedIt<Axon_Knowledge> it(&m_xVisionList); !it.Done();) {
        pxKnowledge = it.GetCurrent();
        pxKnowledge->m_fAge += fTimeslice;
        if (pxKnowledge->m_fAge >= s_fVisionDuration) {
            Asura_Hashed_List_UncountedIt<Axon_Knowledge> itCurrent = it;
            it.Next();
            m_xVisionList.RemoveFromList(itCurrent.GetCurrent());
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        } else {
            it.Next();
        }
    }

    Axon_Project_Brain *pxBrain = m_pxKnowledgeSystem->m_pxBrain;
    Simp_ServerEntity_Actor *pxMyActor = pxBrain->m_pxMyServerActor;

    const Asura_Vector_3 &xMyOwnerPosition = *pxMyActor->GetPosition();
    Asura_Vector_3 xEyePosition = Asura_Maths::ZeroVector3;
    GetHeadPosition(this, xEyePosition);

    Simp_ServerNode_GuardZone *pxGuardZone = 0;
    const unsigned int &uGuardZone = pxBrain->m_uCurrentGuardZone;
    if (uGuardZone != 999)
        pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(uGuardZone);

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done(); xIt.Next()) {
        const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
        if (!pxActor || !pxActor->IsActive() || pxActor->m_bIsDazed)
            continue;
        if (pxMyActor->GetGuid() == pxActor->GetGuid())
            continue;
        if (!pxMyActor->IsHostileTowards(pxActor->m_eAllegiance))
            continue;

        Asura_Vector_3 xActorPos = *pxActor->GetPosition();
        Asura_Vector_3 xDirection = xActorPos - xMyOwnerPosition;
        float fDistance = xDirection.Magnitude();

        if (ShouldCullOnRange(fDistance, xDirection) || ShouldCullOnFOV(fDistance, xDirection))
            continue;
        if (pxGuardZone && !pxGuardZone->IsPointInsideGuardZone(xActorPos))
            continue;

        xDirection.Normalise();
        Asura_LOS_InputData xInputData;
        xInputData.Initialise(xEyePosition, xDirection, pxMyActor->GetGuid(), fDistance, true);
        const Asura_LOS_OutputData *pxOutputData = Simp_LOS::TestAgainstEnvironmentAndStatics(&xInputData);
        if (pxOutputData->m_fDistanceToIntersection < fDistance)
            continue;
        if (pxActor->IsTooFarOutsideWaypoints() || pxActor->TooManyAttackersRejection(pxMyActor))
            continue;

        pxKnowledge = FindVisionKnowledge(m_xVisionList, pxActor->GetGuid());
        if (pxKnowledge) {
            pxKnowledge->m_uTypeInformation = 0;
            pxKnowledge->m_fAge = 0.0f;
            pxKnowledge->m_xDirection = xDirection;
            pxKnowledge->m_xPosition = xActorPos;
            pxKnowledge->m_fDistance = fDistance;
        } else {
            pxKnowledge = m_pxKnowledgeSystem->CreateKnowledge();
            if (pxKnowledge) {
                pxKnowledge->m_uKnowledgeID = ++Axon_Knowledge_System<Axon_Knowledge>::s_uCurrentKnowledgeID;
                pxKnowledge->m_uSourceGuid = pxActor->GetGuid();
                pxKnowledge->m_uSourceClassification = pxActor->GetClassification();
                pxKnowledge->m_iSenseID = AXON_SENSE_TYPE_VISION;
                pxKnowledge->m_uTypeInformation = 0;
                pxKnowledge->m_fAge = 0.0f;
                pxKnowledge->m_xPosition = xActorPos;
                pxKnowledge->m_xDirection = xDirection;
                pxKnowledge->m_fDistance = fDistance;
                m_xVisionList.AddToList(pxKnowledge);

                if (Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType) && pxActor->IsActive() &&
                    !pxActor->IsDead()) {
                    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)pxMyActor;
                    if (pxNPC && !pxNPC->m_bPCSightedDialoguePlayed && pxNPC->IsActive() && !pxNPC->m_bIsDazed) {
                        pxNPC->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_PC_SIGHTED);
                        pxNPC->m_bPCSightedDialoguePlayed = true;
                    }
                }
            }
        }

        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindEntity(pxActor->GetGuid());
        if (pxPlayer && pxPlayer->IsActive()) {
            pxNPC = (Simp_ServerActor_NPC *)pxMyActor;
            if (fDistance <= s_fDialogueTauntRange) {
                if (!pxNPC->m_bTauntDialoguePlayed && pxNPC->IsActive() && !pxNPC->m_bIsDazed &&
                    (GetCurrentBehaviourType(pxBrain) | 1023) != 0) {
                    pxNPC->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_TAUNT);
                    pxNPC->m_bTauntDialoguePlayed = true;
                    Simp_Dialogue_Manager::s_uTauntedPlayerGuid = pxActor->GetGuid();
                }
            } else if (fDistance >= s_fDialogueTauntResetRange) {
                pxNPC->m_bTauntDialoguePlayed = false;
            }
        }
    }
}

bool Axon_Project_Sense_Vision::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID)
    {
    case SIMP_MSGID_ALERT_TO_PLAYERS:
        AddKnowledge(Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_HOMER));
        AddKnowledge(Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_BART));
        AddKnowledge(Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_LISA));
        AddKnowledge(Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_MARGE));
        AddKnowledge(Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_HOMER));
        AddKnowledge(Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_BART));
        AddKnowledge(Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_LISA));
        AddKnowledge(Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_MARGE));
        return true;
    case SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET:
        {
            const Axon_Msg_Inform_Allies_About_Target *pxData =
                (const Axon_Msg_Inform_Allies_About_Target *)pxMessage->m_pData;
            if (pxData && pxData->m_iSenseType == AXON_SENSE_TYPE_VISION)
            {
                Simp_ServerEntity_Actor *pxSimpChar = Simp_ServerEntity_Actor::FindEntity(pxData->m_uTargetGuid);
                if (pxSimpChar && m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->IsHostileTowards(pxSimpChar->m_eAllegiance))
                    AddKnowledge(pxSimpChar);
            }
        }
        return true;
    }

    return Axon_Sense_Vision::HandleMessage(pxMessage);
}

Axon_Knowledge *Axon_Project_Sense_Vision::GetClosestThreatKnowledge(unsigned int uGuid) const
{
    if (!m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor)
    {
        return 0;
    }

    Axon_Knowledge *pxBestKnowledge = 0;
    float fClosestThreat = 1e30f;
    Asura_Vector_3 xOurPosition = *m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition();

    for (Asura_Hashed_List_It<Axon_Knowledge> xIt(&m_xVisionList); !xIt.Done(); xIt.Next())
    {
        const Axon_Knowledge *pxKnowledge = xIt.GetCurrent();
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor && pxActor->IsActive() && !pxActor->IsDead() && pxActor->GetGuid() != uGuid)
        {
            float fDistanceSquared = (pxKnowledge->m_xPosition - xOurPosition).MagnitudeSquared();

            if (fDistanceSquared < fClosestThreat)
            {
                pxBestKnowledge = (Axon_Knowledge *)pxKnowledge;
                fClosestThreat = fDistanceSquared;
            }
        }
    }

    return pxBestKnowledge;
}

Axon_Knowledge *Axon_Project_Sense_Vision::GetThreatKnowledgeOnGuid(unsigned int uGuid) const
{
    for (Asura_Hashed_List_It<Axon_Knowledge> xIt(&m_xVisionList); !xIt.Done(); xIt.Next())
    {
        const Axon_Knowledge *pxKnowledge = xIt.GetCurrent();

        if (pxKnowledge->m_uSourceGuid == uGuid)
        {
            return (Axon_Knowledge *)pxKnowledge;
        }
    }

    return 0;
}

Axon_Knowledge *Axon_Project_Sense_Vision::GetThreatKnowledgeWithID(unsigned int uKnowledgeID) const
{
    for (Asura_Hashed_List_It<Axon_Knowledge> xIt(&m_xVisionList); !xIt.Done(); xIt.Next())
    {
        const Axon_Knowledge *pxKnowledge = xIt.GetCurrent();

        if (pxKnowledge->m_uKnowledgeID == uKnowledgeID)
        {
            return (Axon_Knowledge *)pxKnowledge;
        }
    }

    return 0;
}

void Axon_Project_Sense_Vision::DestroyKnowledgeByGuid(const unsigned int uGuid)
{
    for (Asura_Hashed_List_UncountedIt<Axon_Knowledge> xIt(&m_xVisionList); !xIt.Done();) {
        Axon_Knowledge *pxKnowledge = xIt.GetCurrent();

        if (uGuid == pxKnowledge->m_uSourceGuid) {
            Asura_Hashed_List_UncountedIt<Axon_Knowledge> xItCurrent = xIt;
            xIt.Next();
            m_xVisionList.RemoveFromList(xItCurrent.GetCurrent());
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
            return;
        } else {
            xIt.Next();
        }
    }
}

void Axon_Project_Sense_Vision::AddKnowledge(const Simp_ServerEntity_Actor *const pxOnActor)
{
    if (!pxOnActor)
        return;

    const Asura_Vector_3 &xMyOwnerPosition = *m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition();
    Asura_Vector_3 xDirection = *pxOnActor->GetPosition() - xMyOwnerPosition;
    float fDistance = xDirection.Magnitude();

    Axon_Knowledge *pxKnowledge = FindVisionKnowledge(m_xVisionList, pxOnActor->GetGuid());
    if (pxKnowledge) {
        pxKnowledge->m_uTypeInformation = 0;
        pxKnowledge->m_fAge = 0.0f;
        pxKnowledge->m_xDirection = xDirection;
        pxKnowledge->m_xPosition = *pxOnActor->GetPosition();
        pxKnowledge->m_fDistance = fDistance;
        return;
    }

    pxKnowledge = m_pxKnowledgeSystem->CreateKnowledge();
    if (pxKnowledge) {
        pxKnowledge->m_uKnowledgeID = ++Axon_Knowledge_System<Axon_Knowledge>::s_uCurrentKnowledgeID;
        pxKnowledge->m_uSourceGuid = pxOnActor->GetGuid();
        pxKnowledge->m_uSourceClassification = pxOnActor->GetClassification();
        pxKnowledge->m_iSenseID = AXON_SENSE_TYPE_VISION;
        pxKnowledge->m_uTypeInformation = 0;
        pxKnowledge->m_fAge = 0.0f;
        pxKnowledge->m_xPosition = *pxOnActor->GetPosition();
        pxKnowledge->m_xDirection = xDirection;
        pxKnowledge->m_fDistance = fDistance;
        m_xVisionList.AddToList(pxKnowledge);
    }
}
