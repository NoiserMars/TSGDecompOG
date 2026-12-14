// Player-upgrades chunk. Saves and loads the upgrade flags plus the Marge mob, Bart slingshot, Bart glide and
// Lisa saxophone stun levels.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Chunk_PlayerUpgrades.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Writes a version-1 chunk of the five upgrade values.
void Simp_Chunk_PlayerUpgrades::WriteToChunkStream(Asura_Chunk_Stream &xChunkStream)
{
    xChunkStream.WriteChunk_Start(SIMP_CHUNK_PLAYERUPGRADES, 1, 0);
    xChunkStream << Simp_PlayerUpgrades::m_xFlags.m_uAllFlags;
    xChunkStream << Simp_PlayerUpgrades::m_uMargeMobLevel;
    xChunkStream << Simp_PlayerUpgrades::m_uBartSlingshotLevel;
    xChunkStream << Simp_PlayerUpgrades::m_uBartGlideLevel;
    xChunkStream << Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel;
    xChunkStream.WriteChunk_End();
}

// Reads the five upgrade values. Only understands version 1.
void Simp_Chunk_PlayerUpgrades::ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const
{
    if (Version == 1) {
        xChunkStream >> Simp_PlayerUpgrades::m_xFlags.m_uAllFlags;
        xChunkStream >> Simp_PlayerUpgrades::m_uMargeMobLevel;
        xChunkStream >> Simp_PlayerUpgrades::m_uBartSlingshotLevel;
        xChunkStream >> Simp_PlayerUpgrades::m_uBartGlideLevel;
        xChunkStream >> Simp_PlayerUpgrades::m_uLisaSaxaphoneStunLevel;
    }
}
