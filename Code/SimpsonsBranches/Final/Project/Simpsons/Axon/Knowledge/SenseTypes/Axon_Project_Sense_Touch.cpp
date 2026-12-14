// Project AI touch sense. Touches kept 5s, each with its distance from this actor.
// Ally's "inform about target" message with sense type touch -> a touch by the target, if this actor is hostile
// to it: no damage, no damage type, the target's pos, unit dir from this actor to it.
// Closest threat only counts entries whose source is an active, living actor.
// NOTE: a new touch's distance is measured from this actor's position to the direction argument, as in the original.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Messages.h"
#include "Axon_Sense_Types.h"
#include "Simp_ServerEntity_Actor.h"
#include "Asura_Message.h"
#include "Asura_HashedList.h"
#include "Asura_mempool.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Vector_3.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Live (not deleted) touch entry from a source, if there is one. No source (999) has none.
static inline Axon_Knowledge *FindTouchKnowledge(Asura_Hashed_List<Axon_Knowledge> &xList, unsigned int uSourceGuid)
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

Axon_Project_Sense_Touch::Axon_Project_Sense_Touch(Axon_Project_Knowledge_System *pxKnowledgeSystem)
    : Axon_Sense_Touch(pxKnowledgeSystem), m_pxKnowledgeSystem(pxKnowledgeSystem)
{
    m_fSensitivity = 1.0f;
}

Axon_Project_Sense_Touch::~Axon_Project_Sense_Touch()
{
}

void Axon_Project_Sense_Touch::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    s_fTouchDuration = 5.0f;
}

void Axon_Project_Sense_Touch::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;

    Axon_Sense_Touch::ReadFromChunkStream(xStream);
}

void Axon_Project_Sense_Touch::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;

    Axon_Sense_Touch::WriteToChunkStream(xStream);
}

void Axon_Project_Sense_Touch::Update(const float fTimeslice)
{
    Axon_Sense_Touch::Update(fTimeslice);
}

bool Axon_Project_Sense_Touch::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID)
    {
    case SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET:
        {
            const Axon_Msg_Inform_Allies_About_Target *pxData =
                (const Axon_Msg_Inform_Allies_About_Target *)pxMessage->m_pData;
            if (pxData && pxData->m_iSenseType == AXON_SENSE_TYPE_TOUCH)
            {
                Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxData->m_uTargetGuid);
                if (pxActor && m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->IsHostileTowards(pxActor->m_eAllegiance))
                {
                    Asura_Vector_3 xDirection =
                        *pxActor->GetPosition() - *m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition();
                    xDirection.Normalise();
                    NewTouchData(pxActor->GetGuid(), pxActor->GetClassification(), 0.0f, *pxActor->GetPosition(),
                                 xDirection, 0);
                }
            }
        }
        return true;
    }

    return Axon_Sense_Touch::HandleMessage(pxMessage);
}

void Axon_Project_Sense_Touch::NewTouchData(const unsigned int uSourceGuid, const unsigned int uClassification,
                                            const float fDamage, const Asura_Vector_3 &xPosition,
                                            const Asura_Vector_3 &xDirection, const unsigned int uDamageType)
{
    Axon_Knowledge *pxKnowledge = m_pxKnowledgeSystem->CreateKnowledge();
    if (pxKnowledge) {
        pxKnowledge->Reset();
        pxKnowledge->m_uKnowledgeID = ++Axon_Knowledge_System<Axon_Knowledge>::s_uCurrentKnowledgeID;
        pxKnowledge->m_uSourceGuid = uSourceGuid;
        pxKnowledge->m_uSourceClassification = uClassification;
        pxKnowledge->m_iSenseID = AXON_SENSE_TYPE_TOUCH;
        pxKnowledge->m_uTypeInformation = uDamageType;
        pxKnowledge->m_fAge = 0.0f;
        pxKnowledge->m_xPosition = xPosition;
        pxKnowledge->m_xDirection = xDirection;
        pxKnowledge->m_fDistance =
            (*m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition() - xDirection).Magnitude();
    }
    if (ShouldCullTouch(*pxKnowledge)) {
        m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        return;
    }
    Axon_Knowledge *pxExisting = FindTouchKnowledge(m_xTouchList, uSourceGuid);
    if (pxExisting) {
        m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        pxExisting->m_uTypeInformation = uDamageType;
        pxExisting->m_fAge = 0.0f;
        pxExisting->m_xPosition = xPosition;
        pxExisting->m_xDirection = xDirection;
        pxExisting->m_fDistance =
            (*m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition() - xDirection).Magnitude();
    } else {
        m_xTouchList.AddToList(pxKnowledge);
    }
}

void Axon_Project_Sense_Touch::DestroyKnowledgeByGuid(const unsigned int uGuid)
{
    for (Asura_Hashed_List_UncountedIt<Axon_Knowledge> xIt(&m_xTouchList); !xIt.Done();) {
        Axon_Knowledge *pxKnowledge = xIt.GetCurrent();

        if (uGuid == pxKnowledge->m_uSourceGuid) {
            Asura_Hashed_List_UncountedIt<Axon_Knowledge> xItCurrent = xIt;
            xIt.Next();
            m_xTouchList.RemoveFromList(xItCurrent.GetCurrent());
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
            return;
        } else {
            xIt.Next();
        }
    }
}

Axon_Knowledge *Axon_Project_Sense_Touch::GetClosestThreatKnowledge() const
{
    if (!m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor)
    {
        return 0;
    }

    Axon_Knowledge *pxBestKnowledge = 0;
    float fClosestThreat = 1e30f;
    Asura_Vector_3 xOurPosition = *m_pxKnowledgeSystem->m_pxBrain->m_pxMyServerActor->GetPosition();

    for (Asura_Hashed_List_ConstIt<Axon_Knowledge> xIt(&m_xTouchList); !xIt.Done(); xIt.Next())
    {
        const Axon_Knowledge *pxKnowledge = xIt.GetCurrent();
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxKnowledge->m_uSourceGuid);
        if (pxActor && pxActor->IsActive() && !pxActor->IsDead())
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

Axon_Knowledge *Axon_Project_Sense_Touch::GetThreatKnowledgeOnGuid(const unsigned int uGuid) const
{
    for (Asura_Hashed_List_ConstIt<Axon_Knowledge> xIt(&m_xTouchList); !xIt.Done(); xIt.Next())
    {
        Axon_Knowledge *pxKnowledge = (Axon_Knowledge *)xIt.GetCurrent();

        if (pxKnowledge->m_uSourceGuid == uGuid)
        {
            return pxKnowledge;
        }
    }

    return 0;
}
