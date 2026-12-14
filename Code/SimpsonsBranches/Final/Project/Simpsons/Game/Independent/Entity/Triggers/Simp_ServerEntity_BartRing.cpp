// Server ring cloud (Bart Wings Wii moment). Trigger with pos, score (10) and orientation from its chunk. Bart
// tests each ring cloud as he moves: if his offset pos crosses the cloud's plane between two updates within 15
// units of it, the crossing point decides. Within 3.25 of the centre -> records Bart's Guid (IsTriggered reports
// it, OnTrigger scores it once). Outside -> untriggers and latches. Activate/deactivate switch it and are
// forwarded to the clients.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_BartRing.h"
#include "Simp_Bart_Message.h"
#include "Simp_Score_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the client ring cloud's.
template <> inline Asura_Hashed_List<Simp_ServerEntity_BartRing>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_BartRing> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_BartRing>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server ring cloud, in 16 buckets.
Asura_Hashed_List<Simp_ServerEntity_BartRing> Simp_ServerEntity_BartRing::s_xList(4);

// Added to Bart's positions before the plane test.
static Asura_Vector_3 xBART_RING_ENTITY_OFFSET(0.0f, -0.5f, 0.0f);

// New ring cloud: worth 10, at the origin with an identity orientation, no actor, not latched. Sets its
// classification and joins the list.
inline Simp_ServerEntity_BartRing::Simp_ServerEntity_BartRing(unsigned int uGuid)
    : Asura_ServerEntity_Trigger(uGuid), m_xPosition(0.0f, 0.0f, 0.0f), m_iScore(10),
      m_xOrientation(Asura_Maths::IdentityMatrix3x3), m_uLastActorToTrigger(999), m_bAlreadyTriggered(false)
{
    Classification = SIMP_ENTITYCLASS_BARTRING;

    s_xList.AddToList(this);
}

// Removes the ring cloud from the list.
Simp_ServerEntity_BartRing::~Simp_ServerEntity_BartRing()
{
    s_xList.RemoveFromList(this);
}

// Creates a ring cloud for the GUID, reads it from the level chunk and stops it updating its clients.
void Simp_ServerEntity_BartRing::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBfr)
{
    Simp_ServerEntity_BartRing *pxBartRing = new Simp_ServerEntity_BartRing(uGuid);
    if (pxBartRing)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxBartRing->ReadFromChunkStream(xStream);

        pxBartRing->SetNeverUpdateClient();
    }
}

// Saves version (1), the trigger's record, then position, score and orientation.
void Simp_ServerEntity_BartRing::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;

    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);

    xStream << m_xPosition;
    xStream << m_iScore;

    xStream << m_xOrientation;
}

// Reads the version word, the trigger's record, position and score, and from version 1 the orientation.
void Simp_ServerEntity_BartRing::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;

    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);

    xStream >> m_xPosition;
    xStream >> m_iScore;

    if (uVersion >= 1)
    {
        xStream >> m_xOrientation;
    }
}

// Activate/deactivate switch the ring cloud when the state changes and forward the message to the clients. The rest
// go to the trigger.
bool Simp_ServerEntity_BartRing::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage)
    {
        switch (pxMessage->m_usMsgID)
        {
        case ASURA_MSG_ACTIVATE:
            if (!IsActive())
            {
                OnActivation();
                SetInternalActiveFlag(true);
                Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            }
            return true;

        case ASURA_MSG_DEACTIVATE:
            if (IsActive())
            {
                OnDeactivation();
                SetInternalActiveFlag(false);
                Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            }
            return true;
        }
    }

    return Asura_ServerEntity_Trigger::HandleMessage(pxMessage);
}

// Clears the latch and the recorded actor.
void Simp_ServerEntity_BartRing::Reset()
{
    m_bAlreadyTriggered = false;
    m_uLastActorToTrigger = 999;
}

// An active, unlatched ring cloud is triggered once an actor has passed through it.
bool Simp_ServerEntity_BartRing::IsTriggered()
{
    if (!IsActive()) return false;

    if (m_bAlreadyTriggered) return false;

    return m_uLastActorToTrigger != 999;
}

// Scores the ring cloud for the active player and latches it.
void Simp_ServerEntity_BartRing::OnTrigger()
{
    Asura_ServerEntity_Trigger::OnTrigger();
    m_bAlreadyTriggered = true;

    Simp_Score_System::AddScoreToActivePlayer(m_iScore);
}

// Tests Bart's movement since the last update against the cloud's plane (the orientation's third column). A crossing
// within 3.25 of the centre records Bart; a crossing outside it untriggers and latches the cloud.
void Simp_ServerEntity_BartRing::TestActor(const Simp_ServerEntity_Bart *pxBart)
{
    if (!IsActive() || m_bAlreadyTriggered)
    {
        return;
    }

    if (!pxBart) return;

    Asura_Vector_3 xNormal(m_xOrientation.e13, m_xOrientation.e23, m_xOrientation.e33);

    const Asura_Vector_3 &xPosition = *pxBart->GetPosition() + xBART_RING_ENTITY_OFFSET;
    Asura_Vector_3 xDir0 = xPosition - m_xPosition;
    float fDist0 = xDir0 * xNormal;
    float fAbsDist0 = Asura_Maths::Abs(fDist0);

    if (fAbsDist0 > 15.0f) return;

    const Asura_Vector_3 &xPrevPosition = pxBart->m_xPrevPositionForBartRing + xBART_RING_ENTITY_OFFSET;
    Asura_Vector_3 xDir1 = xPrevPosition - m_xPosition;
    float fDist1 = xDir1 * xNormal;
    float fAbsDist1 = Asura_Maths::Abs(fDist1);

    if (fDist0 * fDist1 <= 0.0f && fDist0 != fDist1)
    {
        Asura_Vector_3 xDirection = xPosition - xPrevPosition;

        float fRatio = fAbsDist1 / (fAbsDist0 + fAbsDist1);

        Asura_Vector_3 xPosInPlane = xPrevPosition + xDirection * fRatio;

        float fDistance = (xPosInPlane - m_xPosition).Magnitude();

        if (fDistance <= 3.25f)
        {
            m_uLastActorToTrigger = pxBart->GetGuid();
        }
        else if (fDistance > 3.25f)
        {
            OnUnTrigger();

            m_bAlreadyTriggered = true;
        }
    }
}
