// State trigger. Fires once, on the first test where player 1's profile matches: named levels/tutorials complete,
// excluded ones incomplete, last completed level matches (999 = any), named cliches collected, excluded ones not.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_StateTrigger.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_Settings.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the other entity lists.
template <> inline Asura_Hashed_List<Simp_ServerEntity_StateTrigger>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_StateTrigger> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_StateTrigger>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every state trigger.
Asura_Hashed_List<Simp_ServerEntity_StateTrigger> Simp_ServerEntity_StateTrigger::s_xList;

// Clears the two cliche sets and removes the trigger from the list.
Simp_ServerEntity_StateTrigger::~Simp_ServerEntity_StateTrigger()
{
    memset(m_aucClichesCollected, 0, sizeof(m_aucClichesCollected));
    memset(m_aucClichesUncollected, 0, sizeof(m_aucClichesUncollected));
    s_xList.RemoveFromList(this);
}

// Saves chunk version (2), the trigger's record, the fired flag and the five words, then the two cliche sets
// interleaved byte by byte, padding the chunk to four bytes.
void Simp_ServerEntity_StateTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2u;

    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);

    xStream << (unsigned int)m_bFired;
    xStream << m_uLevelsComplete;
    xStream << m_uLevelsIncomplete;
    xStream << m_uLastLevel;
    xStream << m_uTutorialsComplete;
    xStream << m_uTutorialsIncomplete;

    for (unsigned int i = 0; i < 5; ++i)
    {
        xStream << m_aucClichesCollected[i];
        xStream << m_aucClichesUncollected[i];
    }

    xStream.WritePadding((4 - xStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
}

// Creates a state trigger for the GUID and reads it from the level chunk.
void Simp_ServerEntity_StateTrigger::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_StateTrigger *pxStateTrigger = new Simp_ServerEntity_StateTrigger(uGUID);
    if (pxStateTrigger)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxStateTrigger->ReadFromChunkStream(xStream);
    }
}

// Reads the version word, the trigger's record, the fired flag (stored as a word equal to 1) and the five words.
// Cliche sets from version 1 on; the chunk padding is skipped from version 2 on.
void Simp_ServerEntity_StateTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;

    xStream >> uVersion;

    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);

    unsigned int uFired;
    xStream >> uFired;
    m_bFired = uFired == 1;
    xStream >> m_uLevelsComplete;
    xStream >> m_uLevelsIncomplete;
    xStream >> m_uLastLevel;
    xStream >> m_uTutorialsComplete;
    xStream >> m_uTutorialsIncomplete;

    if (uVersion >= 1)
    {
        for (unsigned int i = 0; i < 5; ++i)
        {
            xStream >> m_aucClichesCollected[i];
            xStream >> m_aucClichesUncollected[i];
        }
    }
    if (uVersion >= 2)
    {
        xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
    }
}

// True once (flag set on the first test). Required sets must be wholly present in the profile's bit fields,
// excluded sets wholly absent. Cliche sets cover the profile's 40 cliches.
bool Simp_ServerEntity_StateTrigger::IsTriggered()
{
    bool bHadFired = m_bFired;
    m_bFired = true;
    if (bHadFired)
    {
        return false;
    }

    Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
    if ((m_uLevelsComplete & xProfile->GetLevelCompleteBitField()) != m_uLevelsComplete)
    {
        return false;
    }
    if (xProfile->GetLevelCompleteBitField() & m_uLevelsIncomplete)
    {
        return false;
    }
    if (m_uLastLevel != 999 && m_uLastLevel != xProfile->GetLastCompletedLevel())
    {
        return false;
    }
    if ((m_uTutorialsComplete & xProfile->GetTutorialCompleteBitField()) != m_uTutorialsComplete)
    {
        return false;
    }
    if (xProfile->GetTutorialCompleteBitField() & m_uTutorialsIncomplete)
    {
        return false;
    }

    const unsigned char *pucCliches = xProfile->GetClichesCollectedBitField();
    for (unsigned int i = 0; i < 40; ++i)
    {
        if ((m_aucClichesCollected[i >> 3] & pucCliches[i >> 3]) != m_aucClichesCollected[i >> 3])
        {
            return false;
        }
        if (pucCliches[i >> 3] & m_aucClichesUncollected[i >> 3])
        {
            return false;
        }
    }

    return true;
}
