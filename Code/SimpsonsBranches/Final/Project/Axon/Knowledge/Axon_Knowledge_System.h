#ifndef AXON_KNOWLEDGE_SYSTEM_H
#define AXON_KNOWLEDGE_SYSTEM_H

#include "Asura_Vector_3.h"

// Declared here as in Axon_Sense.h.
namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
}

class Asura_Blueprint;
class Asura_Chunk_Stream;
class Asura_Message;
class Axon_Sense_Vision;
class Axon_Sense_Hearing;
class Axon_Sense_Touch;

#include "Axon_Knowledge.h"

class Asura_ResizingMempool;
//-----------------------------------------------------------------------------
// Purpose: AI knowledge system base. Creates and destroys the senses that feed it. Knowledge entries come from one
//          shared pool, each taking the next knowledge ID.
//-----------------------------------------------------------------------------
template <class T> class Axon_Knowledge_System {
public:
    static int s_iMempoolPageSize;
    static Asura_ResizingMempool *s_pxKnowledgeMempool;
    static unsigned int s_uCurrentKnowledgeID;
    virtual ~Axon_Knowledge_System() {}
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint) = 0;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream) = 0;
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const = 0;
    virtual void Initialise() = 0;
    virtual void Update(const float fTimeslice) = 0;
    virtual void Shutdown() = 0;
    virtual bool HandleMessage(const Asura_Message *pxMessage) = 0;
    virtual Axon_Sense_Vision *CreateVisionSense() = 0;
    virtual void DestroyVisionSense(Axon_Sense_Vision *&pxSense) = 0;
    virtual Axon_Sense_Hearing *CreateHearingSense() = 0;
    virtual void DestroyHearingSense(Axon_Sense_Hearing *&pxSense) = 0;
    virtual Axon_Sense_Touch *CreateTouchSense() = 0;
    virtual void DestroyTouchSense(Axon_Sense_Touch *&pxSense) = 0;

    // Takes an entry from the shared pool (0 if the pool can't grow) / returns one to it.
    T *CreateKnowledge() { return (T *)s_pxKnowledgeMempool->Allocate(); }
    void DestroyKnowledge(T *&pxKnowledge) { s_pxKnowledgeMempool->Deallocate(pxKnowledge); }
};

#endif
