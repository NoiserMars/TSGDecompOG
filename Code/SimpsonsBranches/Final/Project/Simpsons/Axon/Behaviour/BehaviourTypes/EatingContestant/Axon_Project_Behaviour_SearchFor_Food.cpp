// 80 Bites search-for-food. Activate scores each active food pickup: squared distance from the NPC (x 1/400,
// clamped to 0..2) + a seeded random offset in [-0.35, 0.35). Best one gets a get-to-position request to the brain
// (type 1003), dropped if there's no route. Ends when the food is gone or the NPC has reached it.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Project_Behaviour_SearchFor_Food.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Messages.h"
#include "Asura_Network.h"
#include "Asura_Random.h"
#include "Asura_Maths.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// A get-to behaviour that stops half a unit from the pickup.
static inline Axon_Behaviour *CreateGetToPickupBehaviour(Axon_Project_Behaviour *pxOwner, Simp_ServerEntity_PickupObject *pxPickupObject)
{
    Axon_Msg_Create_Movement_Behaviour *pxData;
    if (!pxPickupObject)
        return 0;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_MOVEMENT_BEHAVIOUR, sizeof(Axon_Msg_Create_Movement_Behaviour), 0, 0);
    if (pxMessage) {
        pxData = (Axon_Msg_Create_Movement_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uAllFlags = 0;
            pxData->m_xPosition = *pxPickupObject->GetPosition();
            pxData->m_uTargetGuid = pxPickupObject->Guid;
            pxData->m_bStopAtEnd = true;
            pxData->m_fRange = 0.5f;
        }
    }
    Axon_Behaviour *pxBehaviour = pxOwner->m_pxBrain->CreateBehaviour(1003, pxMessage);
    Asura_Network::DestroyMessage(pxMessage);
    return pxBehaviour;
}

Axon_Project_Behaviour_SearchFor_Food::Axon_Project_Behaviour_SearchFor_Food(Axon_Project_Brain *pxBrain)
    : Axon_Project_Behaviour(pxBrain, 1010)
{
    m_pxCurrentPickupObject = 0;
}

Axon_Project_Behaviour_SearchFor_Food::~Axon_Project_Behaviour_SearchFor_Food()
{
}

bool Axon_Project_Behaviour_SearchFor_Food::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Project_Behaviour_SearchFor_Food::Activate()
{
    Simp_ServerEntity_PickupObject *pxPickupObject = 0;
    float fBestPickupObjectScore = 1e30f;
    {
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PickupObject> xIt(&Simp_ServerEntity_PickupObject::s_xList); !xIt.Done();
             xIt.Next()) {
            Simp_ServerEntity_PickupObject *pxObjectToTest = (Simp_ServerEntity_PickupObject *)xIt.GetCurrent();
            if (pxObjectToTest->m_bActive && pxObjectToTest->m_eType == SIMP_PU_FOOD) {
                float fDistanceFromNPC =
                    (*m_pxBrain->m_pxMyServerActor->GetPosition() - *pxObjectToTest->GetPosition()).MagnitudeSquared();
                float fScore = Asura_Maths::ClampToRange(fDistanceFromNPC / 400.0f, 0.0f, 2.0f);
                fScore += Asura_Random::GetSeededFloat(-0.35f, 0.35f);
                if (fScore < fBestPickupObjectScore) {
                    fBestPickupObjectScore = fScore;
                    pxPickupObject = (Simp_ServerEntity_PickupObject *)xIt.GetCurrent();
                }
            }
        }
    }
    while (pxPickupObject) {
        Axon_Behaviour *pxNewBehaviour = (Axon_Behaviour *)CreateGetToPickupBehaviour(this, pxPickupObject);
        if (pxNewBehaviour && !((Axon_Project_Behaviour_Shared_GetToPosition *)pxNewBehaviour)->SetRoute()) {
            Axon_Behaviour *pxBehaviourToDestroy = pxNewBehaviour;
            m_pxBrain->DestroyBehaviour(pxBehaviourToDestroy);
            pxPickupObject = 0;
        } else {
            LinkChild(pxNewBehaviour);
            m_pxCurrentPickupObject = pxPickupObject;
            return true;
        }
    }
    return false;
}

void Axon_Project_Behaviour_SearchFor_Food::Deactivate()
{
    Axon_Behaviour *pxNextChild = m_pxChild;
    Axon_Behaviour *pxChild = pxNextChild;
    while (pxChild) {
        pxNextChild = pxNextChild->m_pxSibling;
        UnlinkChild(pxChild);
        m_pxBrain->DestroyBehaviour(pxChild);
        pxChild = pxNextChild;
    }
}

void Axon_Project_Behaviour_SearchFor_Food::Update(const float fTimeslice)
{
    if (!m_bIsFinished) {
        if (!m_pxCurrentPickupObject->m_bActive) {
            m_bIsFinished = true;
        } else if (m_pxChild) {
            Axon_Behaviour *pxChild = GetChildWithType(this, 1003, false);
            if (pxChild && (pxChild->m_bIsFinished || pxChild->m_bIsInError)) {
                m_bIsFinished = true;
                m_pxBrain->StandStill();
            }
        }
    }
}
