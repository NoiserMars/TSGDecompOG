#ifndef AXON_SENSE_H
#define AXON_SENSE_H

#include "Axon_Knowledge_System.h"
#include "Asura_Vector_3.h"

// Declared here instead of including Asura_Maths.h, whose definitions clash with ones some includers define.
namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
}
// AI sense base: the knowledge system it feeds, plus the position and direction it senses from.
template <class T> class Axon_Sense {
public:
    Axon_Sense(Axon_Knowledge_System<T> *pxKnowledgeSystem)
        : m_pxKnowledgeSystem(pxKnowledgeSystem), m_xPosition(Asura_Maths::ZeroVector3), m_xDirection(Asura_Maths::ZeroVector3)
    {
    }
    virtual ~Axon_Sense() {}
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint) {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream) = 0;
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const = 0;
    virtual void Update(const float fTimeslice) = 0;
    virtual bool HandleMessage(const Asura_Message *pxMessage) { return false; }

    Axon_Knowledge_System<T> *m_pxKnowledgeSystem;  // 0x04
    Asura_Vector_3 m_xPosition;                     // 0x08
    Asura_Vector_3 m_xDirection;                    // 0x14
};
typedef char AxonSenseSize[sizeof(Axon_Sense<Axon_Knowledge>) == 32 ? 1 : -1];

#endif
