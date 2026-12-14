#ifndef AXON_SENSE_HEARING_H
#define AXON_SENSE_HEARING_H

#include "Axon_Sense.h"
#include "Asura_List.h"
#include "Axon_Sound_Registry.h"

// AI hearing. Turns sound registry entries into knowledge, skipping sounds it shouldn't hear.
class Axon_Sense_Hearing : public Axon_Sense<Axon_Knowledge> {
public:
    // Saved chunk data; version 0 holds the modifier.
    struct ChunkData {
        enum { CURRENT_VERSION = 0 };
        float m_fModifier;                                  // 0x00
    };

    Axon_Sense_Hearing(Axon_Knowledge_System<Axon_Knowledge> *pxKnowledgeSystem);
    virtual ~Axon_Sense_Hearing();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint) {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool ShouldCullSound(const Axon_Sound_Registry::SoundEntry *pxEntry);
public:
    void DestroyAllKnowledge();
    const Asura_List<Axon_Knowledge> *GetList() const { return &m_xSoundList; }

protected:
    float m_fSensitivity;                                   // 0x20
    float m_fModifier;                                      // 0x24
    Asura_List<Axon_Knowledge> m_xSoundList;                // 0x28
};
typedef char AxonSenseHearingSize[sizeof(Axon_Sense_Hearing) == 60 ? 1 : -1];

#endif
