#ifndef AXON_SENSE_VISION_H
#define AXON_SENSE_VISION_H

#include "Axon_Sense.h"
#include "Asura_HashedList.h"

// AI vision. Knowledge of what the AI can see within its range and field of view.
class Axon_Sense_Vision : public Axon_Sense<Axon_Knowledge> {
public:
    Axon_Sense_Vision(Axon_Knowledge_System<Axon_Knowledge> *pxKnowledgeSystem);
    virtual ~Axon_Sense_Vision();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint) {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update(const float fTimeslice);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool ShouldCullOnRange(const float fRange, const Asura_Vector_3 &xToEntity);
    virtual bool ShouldCullOnFOV(const float fRange, const Asura_Vector_3 &xToEntity);
    virtual bool IsPointInFrustum(const Asura_Vector_3 &xPoint);
public:
    void DestroyAllKnowledge();
    const Asura_Hashed_List<Axon_Knowledge> *GetList() const { return &m_xVisionList; }

protected:
    float m_fRange;                                         // 0x20
    float m_fTanFovX;                                       // 0x24
    float m_fTanFovYUp;                                     // 0x28
    float m_fTanFovYDown;                                   // 0x2C
    float m_fRangeModifier;                                 // 0x30
    Asura_Hashed_List<Axon_Knowledge> m_xVisionList;        // 0x34
};
typedef char AxonSenseVisionSize[sizeof(Axon_Sense_Vision) == 64 ? 1 : -1];

#endif
