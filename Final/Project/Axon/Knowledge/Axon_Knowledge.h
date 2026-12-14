#ifndef AXON_KNOWLEDGE_H
#define AXON_KNOWLEDGE_H

#include "Asura_Vector_3.h"
#include "Asura_Guid.h"

// Declared here, as in Axon_Sense.h and Axon_Knowledge_System.h (Reset reads it).
namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
}
// One piece of AI knowledge: what was sensed, by which sense, its age, threat level and position.
class Axon_Knowledge {
public:
    void Reset()
    {
        m_uKnowledgeID = 0;
        m_uSourceGuid = ASURA_GUID_UNREGISTERED;
        m_uSourceClassification = 0;
        m_iSenseID = -1;
        m_uTypeInformation = 0;
        m_fAge = 0.0f;
        m_fThreatValue = 0.0f;
        m_xPosition = Asura_Maths::ZeroVector3;
        m_xDirection = Asura_Maths::ZeroVector3;
        m_fDistance = 0.0f;
    }
    // Declared only; named by the hashed-list iterator.
    bool IsDestroyed() const;

    unsigned int m_uKnowledgeID;                // 0x00
    unsigned int m_uSourceGuid;                 // 0x04
    unsigned int GetGuid() const { return m_uSourceGuid; }
    unsigned int m_uSourceClassification;       // 0x08
    int m_iSenseID;                             // 0x0C the Axon_Sense_Type that reported it
    unsigned int m_uTypeInformation;            // 0x10
    float m_fAge;                               // 0x14
    float m_fThreatValue;                       // 0x18
    Asura_Vector_3 m_xPosition;                 // 0x1C
    Asura_Vector_3 m_xDirection;                // 0x28
    float m_fDistance;                          // 0x34
};
typedef char AxonKnowledgeSize[sizeof(Axon_Knowledge) == 56 ? 1 : -1];

#endif
