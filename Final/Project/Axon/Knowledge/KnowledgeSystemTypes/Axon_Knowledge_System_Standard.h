#ifndef AXON_KNOWLEDGE_SYSTEM_STANDARD_H
#define AXON_KNOWLEDGE_SYSTEM_STANDARD_H

#include "Axon_Knowledge_System.h"

// Standard AI knowledge system, fed by vision, hearing and touch.
class Axon_Knowledge_System_Standard : public Axon_Knowledge_System<Axon_Knowledge> {
public:
    Axon_Knowledge_System_Standard();
    virtual ~Axon_Knowledge_System_Standard();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Initialise();
    virtual void Update(const float fTimeslice);
    virtual void Shutdown();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual Axon_Sense_Vision *CreateVisionSense();
    virtual void DestroyVisionSense(Axon_Sense_Vision *&pxSense);
    virtual Axon_Sense_Hearing *CreateHearingSense();
    virtual void DestroyHearingSense(Axon_Sense_Hearing *&pxSense);
    virtual Axon_Sense_Touch *CreateTouchSense();
    virtual void DestroyTouchSense(Axon_Sense_Touch *&pxSense);

    Axon_Sense_Vision *m_pxVision;                  // 0x04
    Axon_Sense_Hearing *m_pxHearing;                // 0x08
    Axon_Sense_Touch *m_pxTouch;                    // 0x0C
};
typedef char AxonKnowledgeSystemStandardSize[sizeof(Axon_Knowledge_System_Standard) == 16 ? 1 : -1];

#endif
