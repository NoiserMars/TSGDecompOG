#ifndef SIMP_SERVERENTITY_ADVANCEDVOLUMETRIGGER_H
#define SIMP_SERVERENTITY_ADVANCEDVOLUMETRIGGER_H
#include "Asura_ServerEntity_AdvancedVolumeTrigger.h"

class Asura_Chunk_Stream;

// Game-side advanced volume trigger. Occupied when its configured occupants are inside: human players, AI
// actors, or grounded ones only. Can also test for a player, an NPC, a buddy or one specific buddy.
class Simp_ServerEntity_AdvancedVolumeTrigger : public Asura_ServerEntity_AdvancedVolumeTrigger {
public:
    inline Simp_ServerEntity_AdvancedVolumeTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Simp_ServerEntity_AdvancedVolumeTrigger();
    virtual bool IsVolumeOccupied();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    bool ContainsPlayer() const;
    bool ContainsNPC() const;
    bool ContainsBuddy() const;
    bool ContainsSpecificBuddy(const int iSimpsonType) const;
    bool IsPlayerOnGround(const unsigned int &uGuid) const;
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void MakeClientUpdateMessage() {}
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    union {
        unsigned int m_uAllSimpAVTFlags;                                                        // 0x34
        struct {
            unsigned int m_bHumanControlled : 1;
            unsigned int m_bComputerControlled : 1;
            unsigned int m_bOnlyWhenOnGround : 1;                                               // only occupants on the floor count
            unsigned int m_uUnusedSimpAVTFlags : 29;
        };
    };
};
typedef char SimpServerAdvancedVolumeTriggerSize[sizeof(Simp_ServerEntity_AdvancedVolumeTrigger) == 56 ? 1 : -1];

#endif
