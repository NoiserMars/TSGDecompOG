// Game-stats chunk of a checkpoint save: level timer, death count and HUD trigger (guid and counter type).
// Timer and death count only get restored while a saved checkpoint is loading. A saved HUD trigger is set up again
// unless its guid is 0 or 999.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: it is defined before the HUD tables of Simp_Platform_HUD_IDs.h so that it is constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Chunk_GameStats.h"
#include "Simp_Game_Core.h"
#include "Simp_LoadAndSave.h"
#include "Simp_Player_HUD.h"
#include "Asura_Guid.h"

// Writes a version-2 chunk.
void Simp_Chunk_GameStats::WriteToChunkStream(Asura_Chunk_Stream &xChunkStream)
{
    xChunkStream.WriteChunk_Start(SIMP_CHUNK_GAMESTATS, 2, 0);

    float fLevelTimer = Simp_Game_Core::s_fLevelTimer;
    xChunkStream << fLevelTimer;

    xChunkStream << Simp_Game_Core::s_uNumDeaths;

    xChunkStream << Simp_Player_HUD::s_uTriggerGUID;
    xChunkStream << Simp_Player_HUD::s_eCounterType;

    xChunkStream.WriteChunk_End();
}

// Reads versions 1 and 2. Only version 2 has the HUD trigger.
// NOTE: the locals are declared in this order, as the original build needs.
void Simp_Chunk_GameStats::ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const
{
    if (Version >= 1 && Version <= 2) {
        float fLevelTimer;
        xChunkStream >> fLevelTimer;
        if (Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint) {
            Simp_Game_Core::s_fLevelTimer = fLevelTimer;
        }

        unsigned int uNumDeaths;
        xChunkStream >> uNumDeaths;
        if (Simp_LoadAndSave::s_bIsLoadingSavedCheckpoint) {
            Simp_Game_Core::s_uNumDeaths = uNumDeaths;
        }

        if (Version >= 2) {
            unsigned int uTriggerGUID;
            xChunkStream >> uTriggerGUID;
            int iWidgetStyle;
            xChunkStream >> iWidgetStyle;
            if (uTriggerGUID != 0 && uTriggerGUID != ASURA_GUID_UNREGISTERED) {
                Simp_Player_HUD::SetupHUDTrigger(uTriggerGUID, iWidgetStyle);
            }
        }
    }
}
