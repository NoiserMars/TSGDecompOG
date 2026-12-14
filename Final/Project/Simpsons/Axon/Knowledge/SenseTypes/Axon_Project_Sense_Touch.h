#ifndef AXON_PROJECT_SENSE_TOUCH_H
#define AXON_PROJECT_SENSE_TOUCH_H
#include "Axon_Sense_Touch.h"

class Axon_Project_Knowledge_System;
// Game touch sense. Turns hits on the AI into knowledge in the project knowledge system.
class Axon_Project_Sense_Touch : public Axon_Sense_Touch {
public:
    Axon_Project_Sense_Touch(Axon_Project_Knowledge_System *pxKnowledgeSystem);
    virtual ~Axon_Project_Sense_Touch();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void NewTouchData(const unsigned int uSourceGuid, const unsigned int uClassification, const float fDamage,
                              const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection,
                              const unsigned int uDamageType);
    void DestroyKnowledgeByGuid(const unsigned int uGuid);
    Axon_Knowledge *GetThreatKnowledgeOnGuid(const unsigned int uGuid) const;
    Axon_Knowledge *GetClosestThreatKnowledge() const;

    Axon_Project_Knowledge_System *m_pxKnowledgeSystem;    // 0x34
};
typedef char AxonProjectSenseTouchSize[sizeof(Axon_Project_Sense_Touch) == 56 ? 1 : -1];

#endif
