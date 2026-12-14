#ifndef AXON_PROJECT_KNOWLEDGE_SYSTEM_H
#define AXON_PROJECT_KNOWLEDGE_SYSTEM_H
#include "Axon_Knowledge_System_Standard.h"

class Axon_Project_Brain;
class Axon_Project_Sense_Hearing;
class Axon_Project_Sense_Touch;
class Axon_Project_Sense_Vision;
// Game AI knowledge system: the standard one plus the game's vision, hearing and touch senses. Owned by a
// project brain.
class Axon_Project_Knowledge_System : public Axon_Knowledge_System_Standard {
public:
    Axon_Project_Knowledge_System(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Knowledge_System();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Initialise();
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual Axon_Sense_Vision *CreateVisionSense();
    virtual void DestroyVisionSense(Axon_Sense_Vision *&pxSense);
    virtual Axon_Sense_Hearing *CreateHearingSense();
    virtual void DestroyHearingSense(Axon_Sense_Hearing *&pxSense);
    virtual Axon_Sense_Touch *CreateTouchSense();
    virtual void DestroyTouchSense(Axon_Sense_Touch *&pxSense);
    void CreateTouchKnowledge(const unsigned int uSourceGuid, const unsigned int uClassification, const float fDamage,
                              const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection,
                              const unsigned int uDamageType);
    void DestroyKnowledgeByGuid(const unsigned int uGuid);
    void DestroyAllKnowledge();
    Axon_Project_Brain *GetBrain() const { return m_pxBrain; }

    Axon_Project_Brain *m_pxBrain;                          // 0x10
    Axon_Project_Sense_Hearing *m_pxProjectHearing;         // 0x14
    Axon_Project_Sense_Touch *m_pxProjectTouch;             // 0x18
    Axon_Project_Sense_Vision *m_pxProjectVision;           // 0x1C
};
typedef char AxonProjectKnowledgeSystemSize[sizeof(Axon_Project_Knowledge_System) == 32 ? 1 : -1];

#endif
