#ifndef ASURA_SERVERENTITY_ADVANCEDVOLUMETRIGGER_H
#define ASURA_SERVERENTITY_ADVANCEDVOLUMETRIGGER_H

#include "Asura_ServerEntity_Trigger.h"

class Asura_OrientedVolume;
class Asura_Vector_3;

// Trigger made of one or more oriented volumes; watches for entities by list flags or a specific GUID. Can be
// set to trigger only once, or when its volumes are unoccupied.
class Asura_ServerEntity_AdvancedVolumeTrigger : public Asura_ServerEntity_Trigger {
public:
    Asura_ServerEntity_AdvancedVolumeTrigger(unsigned int uGuid, const char *&chunkBuffer);
    // NOTE: unused by the game; the linker strips it.
    Asura_ServerEntity_AdvancedVolumeTrigger(unsigned int uGuid);
    // Saved data, current + older versions. Defined in the .cpp.
    struct ChunkData;
    struct ChunkData_V1;
    struct ChunkData_V0;
    virtual ~Asura_ServerEntity_AdvancedVolumeTrigger();
protected:
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&chunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void OnUnTrigger();
    virtual bool IsTriggered();
    virtual bool IsUnTriggered();
    virtual void Reset() {}
public:
    virtual bool Contains(const Asura_Vector_3 &xPosition) const;
protected:
    virtual bool IsVolumeOccupied();

public:
    int m_iListFlags;                                                                // 0x20
    unsigned int m_uSpecificGuid;                                                    // 0x24
protected:
    int m_iNumberOfVolumes;                                                          // 0x28
    Asura_OrientedVolume *m_pxVolumes;                                               // 0x2C
    union {
        struct {
            unsigned int m_bHasAlreadyTriggered : 1;
            unsigned int m_bTriggerOnce : 1;
            unsigned int m_bTriggerOnNotOccupied : 1;
            unsigned int SpareBits : 29;
        };
        unsigned int m_uFlags;                                                       // 0x30
    };
};

typedef char AsuraServerAdvancedVolumeTriggerSize[sizeof(Asura_ServerEntity_AdvancedVolumeTrigger) == 52 ? 1 : -1];

#endif
