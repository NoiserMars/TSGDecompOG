#ifndef AXON_SENSE_TOUCH_H
#define AXON_SENSE_TOUCH_H

#include "Axon_Sense.h"
#include "Asura_HashedList.h"

// AI touch. Knowledge of what has touched or hit the AI, each entry lasting a set time.
class Axon_Sense_Touch : public Axon_Sense<Axon_Knowledge> {
public:
    Axon_Sense_Touch(Axon_Knowledge_System<Axon_Knowledge> *pxKnowledgeSystem);
    virtual ~Axon_Sense_Touch();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint) {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    void DestroyAllKnowledge();
    const Asura_Hashed_List<Axon_Knowledge> *GetList() const { return &m_xTouchList; }
    virtual void NewTouchData(const unsigned int uSourceGuid, const unsigned int uClassification, const float fDamage,
                              const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection,
                              const unsigned int uDamageType);
protected:
    virtual bool ShouldCullTouch(Axon_Knowledge &xKnowledge);

    static float s_fTouchDuration;   // how long a touch is remembered

    float m_fSensitivity;                                   // 0x20
    float m_fModifier;                                      // 0x24
    Asura_Hashed_List<Axon_Knowledge> m_xTouchList;         // 0x28
};
typedef char AxonSenseTouchSize[sizeof(Axon_Sense_Touch) == 52 ? 1 : -1];

#endif
