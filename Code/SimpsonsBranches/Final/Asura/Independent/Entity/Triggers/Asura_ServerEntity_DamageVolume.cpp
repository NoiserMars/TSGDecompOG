// Damage volume (classification 22). Box that hurts the object types in m_uObjectTypeFlags while active (3 / 4 switch
// it); applied by the game's Simp_ServerEntity_DamageVolume.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_DamageVolume.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Chunk buffer layout (40 bytes; both writers store version 4).
// NOTE: the empty constructor is what makes the record copy member by member, as the original does.
struct Asura_ServerEntity_DamageVolume::ChunkData {
    enum { CURRENT_VERSION = 4 };
    ChunkData() {}
    Asura_Bounding_Box m_xVolume;
    float m_fDamagePerSec;
    union {
        struct {
            unsigned int m_bInstantKill : 1;
            unsigned int m_bActive : 1;
            unsigned int m_bSilentKill : 1;
            unsigned int m_uUnusedDVFlags_ : 29;
        };
        unsigned int m_uFlags;
    };
    unsigned int m_uObjectTypeFlags;
    unsigned int m_uDamageTypeFlags;
};

template <> inline Asura_Hashed_List<Asura_ServerEntity_DamageVolume>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_DamageVolume> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_DamageVolume>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_DamageVolume> Asura_ServerEntity_DamageVolume::s_xList;

Asura_ServerEntity_DamageVolume::Asura_ServerEntity_DamageVolume(unsigned int uGuid)
    : Asura_Entity_Server(uGuid)
{
    Classification = AsuraEntityClass_DamageVolume;
    m_xVolume.Reset();
    m_fDamagePerSec = 0.0f;
    m_uObjectTypeFlags = 0;
    m_uDamageTypeFlags = 0;
    m_uDVFlags = 0;
    s_xList.AddToList(this);
    SetNeverUpdateClient();
}

Asura_ServerEntity_DamageVolume::~Asura_ServerEntity_DamageVolume()
{
    s_xList.RemoveFromList(this);
}

int Asura_ServerEntity_DamageVolume::GetChunkBufferSize()
{
    return Asura_Entity_Server::GetChunkBufferSize() + 44;
}

void Asura_ServerEntity_DamageVolume::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = ChunkData::CURRENT_VERSION;
    pcChunkBuffer += sizeof(int);
    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);
    ChunkData xChunkData;
    xChunkData.m_xVolume = m_xVolume;
    xChunkData.m_fDamagePerSec = m_fDamagePerSec;
    xChunkData.m_bInstantKill = m_bInstantKill;
    xChunkData.m_bActive = m_bActive;
    xChunkData.m_bSilentKill = m_bSilentKill;
    xChunkData.m_uObjectTypeFlags = m_uObjectTypeFlags;
    xChunkData.m_uDamageTypeFlags = m_uDamageTypeFlags;
    *(ChunkData *)pcChunkBuffer = xChunkData;
    pcChunkBuffer += sizeof(ChunkData);
}

void Asura_ServerEntity_DamageVolume::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << ChunkData::CURRENT_VERSION;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_xVolume;
    xStream << m_fDamagePerSec;
    xStream << m_uDVFlags;
    xStream << m_uObjectTypeFlags;
    xStream << m_uDamageTypeFlags;
}

void Asura_ServerEntity_DamageVolume::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion >= 4)
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
    {
        ChunkData xChunkData = *(const ChunkData *)pcChunkBuffer;
        pcChunkBuffer += sizeof(ChunkData);
        m_xVolume = xChunkData.m_xVolume;
        m_fDamagePerSec = xChunkData.m_fDamagePerSec;
        m_bInstantKill = xChunkData.m_bInstantKill;
        m_bActive = xChunkData.m_bActive;
        m_uObjectTypeFlags = xChunkData.m_uObjectTypeFlags;
        m_uDamageTypeFlags = xChunkData.m_uDamageTypeFlags;
        if (iVersion >= 3)
            m_bSilentKill = xChunkData.m_bSilentKill;
    }
}

bool Asura_ServerEntity_DamageVolume::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage->m_usMsgID == ASURA_MSG_ACTIVATE) {
        m_bActive = true;
        return true;
    }
    if (pxMessage->m_usMsgID == ASURA_MSG_DEACTIVATE) {
        m_bActive = false;
        return true;
    }
    return Asura_Entity_Server::HandleMessage(pxMessage);
}
