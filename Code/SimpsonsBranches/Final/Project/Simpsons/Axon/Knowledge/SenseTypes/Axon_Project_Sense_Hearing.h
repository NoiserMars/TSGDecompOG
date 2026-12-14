#ifndef AXON_PROJECT_SENSE_HEARING_H
#define AXON_PROJECT_SENSE_HEARING_H
#include "Axon_Sense_Hearing.h"

class Axon_Project_Knowledge_System;
class Simp_ServerEntity_Actor;

// Game hearing sense. Turns sounds the AI hears into knowledge in the project knowledge system.
class Axon_Project_Sense_Hearing : public Axon_Sense_Hearing {
public:
    Axon_Project_Sense_Hearing(Axon_Project_Knowledge_System *pxKnowledgeSystem);
    virtual ~Axon_Project_Sense_Hearing();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    Axon_Knowledge *GetThreatKnowledgeWithID(unsigned int uKnowledgeID) const;
    Axon_Knowledge *GetThreatKnowledgeOnGuid(unsigned int uGuid) const;
    void DestroyKnowledgeByGuid(const unsigned int uGuid);
    // Closest threat, skipping the actor with the given guid.
    Axon_Knowledge *GetClosestThreatKnowledge(unsigned int uGuid) const;
    virtual bool ShouldCullSound(const Axon_Sound_Registry::SoundEntry *pxEntry);
    void AddKnowledge(const Simp_ServerEntity_Actor *const pxOnActor);

    Axon_Project_Knowledge_System *m_pxKnowledgeSystem;    // 0x3C
};
typedef char AxonProjectSenseHearingSize[sizeof(Axon_Project_Sense_Hearing) == 64 ? 1 : -1];

#endif
