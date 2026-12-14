#ifndef AXON_PROJECT_SENSE_VISION_H
#define AXON_PROJECT_SENSE_VISION_H

#include "Axon_Sense_Vision.h"

class Axon_Project_Knowledge_System;
class Simp_ServerEntity_Actor;
// Game vision sense. Adds threat lookups over what the AI has seen (kept in the project knowledge system).
class Axon_Project_Sense_Vision : public Axon_Sense_Vision {
public:
    Axon_Project_Sense_Vision(Axon_Project_Knowledge_System *pxKnowledgeSystem);
    virtual ~Axon_Project_Sense_Vision();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    static void AddConsoleCommands();
    Axon_Knowledge *GetThreatKnowledgeOnGuid(unsigned int uGuid) const;
    Axon_Knowledge *GetThreatKnowledgeWithID(unsigned int uKnowledgeID) const;
    // Closest threat. 999 = no guid to exclude.
    Axon_Knowledge *GetClosestThreatKnowledge(unsigned int uGuid) const;
    void DestroyKnowledgeByGuid(const unsigned int uGuid);
    void AddKnowledge(const Simp_ServerEntity_Actor *const pxOnActor);
    static float s_fVisionDuration;
    static float s_fDialogueTauntRange;
    static float s_fDialogueTauntResetRange;

    Axon_Project_Knowledge_System *m_pxKnowledgeSystem;    // 0x40
};
typedef char AxonProjectSenseVisionSize[sizeof(Axon_Project_Sense_Vision) == 68 ? 1 : -1];

#endif
