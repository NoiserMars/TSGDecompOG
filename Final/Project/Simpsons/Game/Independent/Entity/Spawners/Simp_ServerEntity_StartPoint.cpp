// TSG start point (player character creation). CreatePlayers has the server player create one at every start
// point, then activates every active buddy NPC. Each point stores player index, character classification and
// player blueprint.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Simp_ServerEntity_Player.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the engine logic trigger's.
template <> inline Asura_Hashed_List<Simp_ServerEntity_StartPoint>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_StartPoint> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_StartPoint>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every start point, in two buckets.
Asura_Hashed_List<Simp_ServerEntity_StartPoint> Simp_ServerEntity_StartPoint::s_xList(1);

// New point is for player 0, Bart and his blueprint ("Player Bart"). Sets its classification and joins the list.
inline Simp_ServerEntity_StartPoint::Simp_ServerEntity_StartPoint(unsigned int uGUID)
    : Asura_ServerEntity_StartPoint(uGUID), m_usPlayerIndex(0), m_usCharacterClassification(SIMP_ENTITYCLASS_BART),
      m_uPlayerBlueprintHashID(0x1db500a0)    // "Player Bart"
{
    Classification = SIMP_ENTITYCLASS_STARTPOINT;
    s_xList.AddToList(this);
}

// Removes the point from the list.
Simp_ServerEntity_StartPoint::~Simp_ServerEntity_StartPoint()
{
    s_xList.RemoveFromList(this);
}

// Creates a start point for the GUID and fills it from the level chunk.
void Simp_ServerEntity_StartPoint::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_StartPoint *pxStartPoint = new Simp_ServerEntity_StartPoint(uGUID);
    if (pxStartPoint)
    {
        pxStartPoint->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Reads the chunk version and the start point's record, then either version 7's player index, classification and
// blueprint, or version 6's classification word, player-index word and blueprint word.
void Simp_ServerEntity_StartPoint::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    uVersion = *(const unsigned int *)pcChunkBfr;
    pcChunkBfr += sizeof(unsigned int);

    Asura_ServerEntity_StartPoint::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion >= 7)
    {
        m_usPlayerIndex = *(const unsigned short *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned short);
        m_usCharacterClassification = *(const unsigned short *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned short);
        m_uPlayerBlueprintHashID = *(const unsigned int *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned int);
    }
    else if (uVersion == 6)
    {
        unsigned int uTemp;
        uTemp = *(const unsigned int *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned int);
        m_usCharacterClassification = (unsigned short)uTemp;

        uTemp = *(const unsigned int *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned int);
        m_usPlayerIndex = (uTemp >> 31) ? 0 : 1;

        m_uPlayerBlueprintHashID = *(const unsigned int *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned int);
    }
}

// Saves chunk version (7), the start point's record, then the three members.
void Simp_ServerEntity_StartPoint::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 7u;

    Asura_ServerEntity_StartPoint::WriteToChunkStream(xStream);

    xStream << m_usPlayerIndex;
    xStream << m_usCharacterClassification;
    xStream << m_uPlayerBlueprintHashID;
}

bool Simp_ServerEntity_StartPoint::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_StartPoint::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_StartPoint::GetChunkBufferSize()
{
    return 0;
}

// Creates a player at every start point, then sends every active buddy NPC an activate message from and to itself.
void Simp_ServerEntity_StartPoint::CreatePlayers()
{
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_StartPoint> xIt(&s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_Player::CreateAtStartPoint(xIt.GetCurrent());
    }

    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done(); xIt.Next())
    {
        const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
        if (pxBuddy->IsActive())
        {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
            if (pxMessage)
            {
                pxMessage->To = pxBuddy->Guid;
                pxMessage->From = pxBuddy->Guid;
                pxMessage->m_bGuaranteed = true;
                Asura_Network::Send(pxMessage, true, true);
            }
        }
    }
}
