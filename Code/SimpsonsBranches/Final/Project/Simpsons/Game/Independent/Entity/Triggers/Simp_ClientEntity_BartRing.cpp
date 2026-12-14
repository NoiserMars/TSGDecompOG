// Client ring cloud (Bart Wings Wii moment). Trigger; pos, score and orientation come from the server chunk.
// Shows the "bwing_ring_01_E" particle effect once while active: activate starts it, deactivate destroys it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_BartRing.h"
#include "Simp_PFX_Effect.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Maths.h"
#include "Asura_Hash.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ClientEntity_BartRing>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_BartRing> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_BartRing>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client ring cloud, in 16 buckets.
Asura_Hashed_List<Simp_ClientEntity_BartRing> Simp_ClientEntity_BartRing::s_xList(4);

// The ring cloud's particle effect.
static const unsigned int uBART_RING_PFX_TEMPLATE = Asura_GetHashID("bwing_ring_01_E");

// New ring cloud: worth 10, at the origin, no effect yet. Sets its classification and joins the list.
Simp_ClientEntity_BartRing::Simp_ClientEntity_BartRing(unsigned int uGuid)
    : Asura_ClientEntity_Trigger(uGuid), m_xPosition(0.0f, 0.0f, 0.0f), m_iScore(10),
      m_xOrientation(Asura_Maths::IdentityMatrix3x3), m_uPFXEffectID(0), m_bInitialised(false)
{
    Classification = SIMP_ENTITYCLASS_BARTRING;

    s_xList.AddToList(this);
}

// Removes the ring cloud from the list and destroys its effect.
Simp_ClientEntity_BartRing::~Simp_ClientEntity_BartRing()
{
    s_xList.RemoveFromList(this);

    if (m_uPFXEffectID) Asura_PFX_System::s_xHandler.DestroyEffect(m_uPFXEffectID);
}

// Marks the ring cloud set up, and starts its effect if it's active and doesn't have one yet.
inline void Simp_ClientEntity_BartRing::StartPFXEffect()
{
    m_bInitialised = true;
    if (!m_uPFXEffectID && m_bActive)
        m_uPFXEffectID = Simp_PFX_Effect::Create(m_xPosition, m_xOrientation, uBART_RING_PFX_TEMPLATE, 0, 15);
}

// Creates a ring cloud for the GUID and reads it from the level chunk.
void Simp_ClientEntity_BartRing::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBfr)
{
    Simp_ClientEntity_BartRing *pxBartRing = new Simp_ClientEntity_BartRing(uGuid);
    if (pxBartRing) {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxBartRing->ReadFromChunkStream(xStream);
    }
}

// Reads the version word, the trigger's record, position and score, and from version 1 the orientation.
void Simp_ClientEntity_BartRing::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;

    Asura_ClientEntity_Trigger::ReadFromChunkStream(xStream);

    xStream >> m_xPosition;
    xStream >> m_iScore;

    if (uVersion >= 1) {
        xStream >> m_xOrientation;
    }
}

// Starts the effect on the first update.
void Simp_ClientEntity_BartRing::Update()
{
    if (!m_bInitialised) {
        StartPFXEffect();
    }
}

// Activate starts the effect, deactivate destroys it. Everything else goes to the trigger.
bool Simp_ClientEntity_BartRing::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && pxMessage->m_usMsgID) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_ACTIVATE:
            m_bActive = true;
            StartPFXEffect();
            return true;

        case ASURA_MSG_DEACTIVATE:
            m_bActive = false;
            if (m_uPFXEffectID) Asura_PFX_System::s_xHandler.DestroyEffect(m_uPFXEffectID);
            return true;
        }
    }

    return Asura_ClientEntity_Trigger::HandleMessage(pxMessage);
}
