// Project AI hearing. Besides registered sounds: a player-alert message adds the four players and their four
// buddies as heard; an ally's "inform about target" message (sense type hearing) adds the target if this actor is
// hostile to it.
// Registered sound culled if its source isn't a live actor, is this actor, isn't hostile, is outside this actor's
// guard zone, is too far outside its waypoints, or is rejected for too many attackers. Else the engine's range
// test decides.
// NOTE: HandleMessage calls even the trivial header inlines out of line in the original, unlike the rest of this file.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Messages.h"
#include "Axon_Sense_Types.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Asura_Message.h"
#include "Asura_Blueprint.h"
#include "Asura_mempool.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Messages.h"
#include "Simp_GUIDs.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The shared knowledge pool and knowledge identifier counter.
template <class T> Asura_ResizingMempool *Axon_Knowledge_System<T>::s_pxKnowledgeMempool;
template <class T> unsigned int Axon_Knowledge_System<T>::s_uCurrentKnowledgeID;

Axon_Project_Sense_Hearing::Axon_Project_Sense_Hearing(Axon_Project_Knowledge_System *pxKnowledgeSystem)
    : Axon_Sense_Hearing(pxKnowledgeSystem), m_pxKnowledgeSystem(pxKnowledgeSystem)
{
    m_fSensitivity = 1.0f;
}

Axon_Project_Sense_Hearing::~Axon_Project_Sense_Hearing()
{
}

void Axon_Project_Sense_Hearing::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    Asura_Value xValue;
    // 0x14f377b3 is Asura_GetHashID("Hearing Sensitivity").
    if (xBlueprint.GetParameterValue(0x14f377b3, xValue))    // "Hearing Sensitivity"
    {
        m_fSensitivity = xValue.GetFloatValue();
    }
}

void Axon_Project_Sense_Hearing::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;

    Axon_Sense_Hearing::ReadFromChunkStream(xStream);
}

void Axon_Project_Sense_Hearing::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;

    Axon_Sense_Hearing::WriteToChunkStream(xStream);
}

void Axon_Project_Sense_Hearing::Update(const float fTimeslice)
{
    Axon_Sense_Hearing::Update(fTimeslice);
}

bool Axon_Project_Sense_Hearing::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID())
    {
    case SIMP_MSGID_ALERT_TO_PLAYERS:
        {
            Simp_ServerEntity_Actor *pxPlayerChar = Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_HOMER);
            AddKnowledge(pxPlayerChar);
            pxPlayerChar = Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_BART);
            AddKnowledge(pxPlayerChar);
            pxPlayerChar = Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_LISA);
            AddKnowledge(pxPlayerChar);
            pxPlayerChar = Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_MARGE);
            AddKnowledge(pxPlayerChar);

            pxPlayerChar = Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_HOMER);
            AddKnowledge(pxPlayerChar);
            pxPlayerChar = Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_BART);
            AddKnowledge(pxPlayerChar);
            pxPlayerChar = Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_LISA);
            AddKnowledge(pxPlayerChar);
            pxPlayerChar = Simp_ServerActor_NPC::FindBuddyForMetaGUID(SIMP_GUID_MARGE);
            AddKnowledge(pxPlayerChar);
        }
        return true;

    case SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET:
        {
            const Axon_Msg_Inform_Allies_About_Target *pxData =
                (const Axon_Msg_Inform_Allies_About_Target *)pxMessage->GetData();
            if (pxData && pxData->m_iSenseType == AXON_SENSE_TYPE_HEARING)
            {
                Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxData->m_uTargetGuid);
                if (pxActor && m_pxKnowledgeSystem->GetBrain()->GetActor()->IsHostileTowards(pxActor->GetAllegiance()))
                {
                    AddKnowledge(pxActor);
                }
            }
        }
        return true;
    }

    return Axon_Sense_Hearing::HandleMessage(pxMessage);
}

Axon_Knowledge *Axon_Project_Sense_Hearing::GetClosestThreatKnowledge(unsigned int uGuid) const
{
    if (!m_pxKnowledgeSystem->GetBrain()->GetActor())
    {
        return 0;
    }

    Axon_Knowledge *pxBestKnowledge = 0;
    float fClosestThreat = 1e30f;

    Asura_List_ConstIt<Axon_Knowledge> xIterator(m_xSoundList);
    while (!xIterator.Done())
    {
        const Axon_Knowledge *pxKnowledge = xIterator.GetCurrent();
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor && pxActor->IsActive() && !pxActor->IsDead() && uGuid != pxActor->GetGuid())
        {
            float fDistanceSquared =
                (pxKnowledge->m_xPosition - *m_pxKnowledgeSystem->GetBrain()->GetActor()->GetPosition()).MagnitudeSquared();
            if (fDistanceSquared < fClosestThreat)
            {
                pxBestKnowledge = (Axon_Knowledge *)pxKnowledge;
                fClosestThreat = fDistanceSquared;
            }
        }
        xIterator.Next();
    }

    return pxBestKnowledge;
}

Axon_Knowledge *Axon_Project_Sense_Hearing::GetThreatKnowledgeWithID(unsigned int uKnowledgeID) const
{
    Asura_List_ConstIt<Axon_Knowledge> xIterator(m_xSoundList);
    while (!xIterator.Done())
    {
        const Axon_Knowledge *pxKnowledge = xIterator.GetCurrent();
        if (pxKnowledge->m_uKnowledgeID == uKnowledgeID)
        {
            return (Axon_Knowledge *)pxKnowledge;
        }
        xIterator.Next();
    }

    return 0;
}

Axon_Knowledge *Axon_Project_Sense_Hearing::GetThreatKnowledgeOnGuid(unsigned int uGuid) const
{
    Asura_List_ConstIt<Axon_Knowledge> xIterator(m_xSoundList);
    while (!xIterator.Done())
    {
        const Axon_Knowledge *pxKnowledge = xIterator.GetCurrent();
        if (pxKnowledge->m_uSourceGuid == uGuid)
        {
            return (Axon_Knowledge *)pxKnowledge;
        }
        xIterator.Next();
    }

    return 0;
}

bool Axon_Project_Sense_Hearing::ShouldCullSound(const Axon_Sound_Registry::SoundEntry *pxEntry)
{
    Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxEntry->m_uSourceGuid);
    if (!pxActor)
    {
        return true;
    }

    Axon_Project_Brain *pxBrain = m_pxKnowledgeSystem->GetBrain();
    Simp_ServerEntity_Actor *pxMe = pxBrain->GetActor();
    if (pxEntry->m_uSourceGuid == pxMe->GetGuid())
    {
        return true;
    }

    if (!pxMe->IsHostileTowards(pxActor->GetAllegiance()))
    {
        return true;
    }

    if (pxBrain->m_uCurrentGuardZone != 999)
    {
        Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(pxBrain->m_uCurrentGuardZone);
        if (pxGuardZone && !pxGuardZone->IsPointInsideGuardZone(pxEntry->m_xPosition))
        {
            return true;
        }
    }

    if (pxActor->IsTooFarOutsideWaypoints())
    {
        return true;
    }

    if (pxActor->TooManyAttackersRejection(pxMe))
    {
        return true;
    }

    return Axon_Sense_Hearing::ShouldCullSound(pxEntry);
}

void Axon_Project_Sense_Hearing::DestroyKnowledgeByGuid(const unsigned int uGuid)
{
    Asura_List_It<Axon_Knowledge> xIterator(m_xSoundList);
    while (!xIterator.Done())
    {
        Axon_Knowledge *pxKnowledge = xIterator.GetCurrent();
        if (pxKnowledge && uGuid == pxKnowledge->m_uSourceGuid)
        {
            xIterator.DeleteCurrent();
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        }
        else
        {
            xIterator.Next();
        }
    }
}

void Axon_Project_Sense_Hearing::AddKnowledge(const Simp_ServerEntity_Actor *const pxOnActor)
{
    if (!pxOnActor)
        return;

    Axon_Knowledge *pxKnowledge = m_pxKnowledgeSystem->CreateKnowledge();
    if (pxKnowledge)
    {
        pxKnowledge->m_uKnowledgeID = ++Axon_Knowledge_System<Axon_Knowledge>::s_uCurrentKnowledgeID;
        pxKnowledge->m_uSourceGuid = pxOnActor->GetGuid();
        pxKnowledge->m_uSourceClassification = pxOnActor->GetClassification();
        pxKnowledge->m_iSenseID = AXON_SENSE_TYPE_HEARING;
        pxKnowledge->m_uTypeInformation = 0;
        pxKnowledge->m_fAge = 0.0f;
        pxKnowledge->m_xPosition = *pxOnActor->GetPosition();
        pxKnowledge->m_xDirection = *pxOnActor->GetPosition() - m_xPosition;
        pxKnowledge->m_fDistance = pxKnowledge->m_xDirection.Magnitude();

        m_xSoundList.PushHead(pxKnowledge);
    }
}
