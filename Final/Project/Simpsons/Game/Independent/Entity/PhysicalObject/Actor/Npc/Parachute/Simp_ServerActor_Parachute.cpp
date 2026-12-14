// Server-side parachute crate (Bart Wings Wii moment only). Waits for the first active player to get within 3 units
// of its position on all three axes, then sends its event messages and plays the "bwing_crate_pickup_E" particle effect.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerActor_Parachute.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_PFX_Effect.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Hash.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The crate list uses a specialised ctor and dtor.
template <> inline Asura_Hashed_List<Simp_ServerActor_Parachute>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerActor_Parachute> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerActor_Parachute>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Collection effect's template hash.
// NOTE: defined before the list so it gets set up first, as in the original.
static unsigned int uPARACHUTE_COLLECT_PFX_TEMPLATE = Asura_GetHashID("bwing_crate_pickup_E");

// Crate list, 32 buckets.
Asura_Hashed_List<Simp_ServerActor_Parachute> Simp_ServerActor_Parachute::s_xList(5);

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999).
Simp_ServerActor_Parachute::Simp_ServerActor_Parachute(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999),
      m_fParachuteGroundDistance(0.0f)
{
    Classification = SIMP_ENTITYCLASS_PARACHUTE;

    s_xList.AddToList(this);
}

Simp_ServerActor_Parachute::~Simp_ServerActor_Parachute()
{
    s_xList.RemoveFromList(this);
}

// Checks the first active client player (or, if none are active, the last one in the list) against the crate's
// position. The effect plays at the crate's position minus 5 on x.
// NOTE: m_fParachuteGroundDistance is set to the position's x plus 900 and isn't read in this file.
void Simp_ServerActor_Parachute::Update()
{
    m_fParachuteGroundDistance = GetPosition()->x + 900.0f;

    Simp_ClientEntity_Player *pxPlayer = 0;
    for (Asura_Hashed_List_It<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done(); xIt.Next())
    {
        pxPlayer = xIt.GetCurrent();
        if (pxPlayer->IsActive())
        {
            break;
        }
    }

    if (pxPlayer)
    {
        if (Asura_Maths::Abs(pxPlayer->GetPlayerPosition().x - GetPosition()->x) <= 3.0f &&
            Asura_Maths::Abs(pxPlayer->GetPlayerPosition().y - GetPosition()->y) <= 3.0f &&
            Asura_Maths::Abs(pxPlayer->GetPlayerPosition().z - GetPosition()->z) <= 3.0f)
        {
            SendMessagesForEvent(10134);

            Asura_Vector_3 xPosition = *GetPosition();
            xPosition.x -= 5.0f;
            Simp_PFX_Effect::Create(xPosition, Asura_Maths::IdentityMatrix3x3, uPARACHUTE_COLLECT_PFX_TEMPLATE, 0, 15);
        }
    }

    Simp_ServerActor_NPC::Update();
}

// Version 0, then the NPC's record.
void Simp_ServerActor_Parachute::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;

    Simp_ServerActor_NPC::WriteToChunkStream(xStream);
}

// Reads the version word, then the NPC's record.
// NOTE: uVersion is declared after the stream, as the original build needs.
void Simp_ServerActor_Parachute::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);

    unsigned int uVersion;
    xStream >> uVersion;

    Simp_ServerActor_NPC::InitialiseFromChunkBuffer(pcChunkBfr);
}

void Simp_ServerActor_Parachute::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_Parachute *pxParachute = new Simp_ServerActor_Parachute(uGUID);
    if (pxParachute)
    {
        pxParachute->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}
