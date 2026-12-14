#ifndef ASURA_SERVERNODE_GAMESCENEATTRACTOR_H
#define ASURA_SERVERNODE_GAMESCENEATTRACTOR_H
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_Random.h"
#include "Asura_Guid.h"

class Asura_ServerEntity_PhysicalObject;

// Attraction pulse from a gamescene attractor: attractor, its pos, condition, approach speed.
class Axon_Msg_Gamescene_Attractor_Node_Pulse {
public:
    unsigned int m_uVersion;                     // 0x00
    unsigned int m_uAttractorGuid;               // 0x04
    Asura_Vector_3 m_xAttractorPosition;         // 0x08
    unsigned int m_uAttractorCondition;          // 0x14
    float m_fSpeed;                              // 0x18
};
typedef char AxonMsgGamesceneAttractorNodePulseSize[sizeof(Axon_Msg_Gamescene_Attractor_Node_Pulse) == 28 ? 1 : -1];

// Cancels a gamescene attractor's attraction.
class Axon_Msg_Gamescene_Attractor_Node_Cancel {
public:
    unsigned int m_uVersion;                     // 0x00
    unsigned int m_uAttractorGuid;               // 0x04
};
// Gamescene node pulling in AI actors by target type, guid or condition within a range; sends attraction pulses on
// a timer. One entity can lock it. Can stay active after an arrival.
class Asura_ServerNode_GamesceneAttractor : public Asura_ServerNode_GamesceneNode {
public:
    Asura_ServerNode_GamesceneAttractor(unsigned int uGuid);
    virtual ~Asura_ServerNode_GamesceneAttractor();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void Update();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
protected:
    virtual void SendAttractionPulse();
    virtual void CancelAttraction();
    virtual void SendAttractionPulseToEntity(const Asura_ServerEntity_PhysicalObject *const pxPhysicalObject) const;
public:
    // Locked by another entity? NOTE: the original spells it "Attactor".
    bool IsAttactorLocked() const { return m_uLockedByGuid != ASURA_GUID_UNREGISTERED; }
    unsigned int GetLockedByGuid() const { return m_uLockedByGuid; }
    bool IsAttractorLockedBy(unsigned int uGuid) const { return m_uLockedByGuid == uGuid; }
    void SetAttractorLockedByGuid(unsigned int uGuid) { m_uLockedByGuid = uGuid; }
    unsigned int GetTargetCondition() const;
    float GetTargetRange() const;

protected:
    unsigned int m_uTargetType;                                     // 0x80
    unsigned int m_uTargetGuid;                                     // 0x84
    unsigned int m_uTargetCondition;                                // 0x88
    float m_fTargetRange;                                           // 0x8C
    float m_fAttractionSpeed;                                       // 0x90
    union {
        unsigned int m_uAttractorFlags;                             // 0x94
        struct {
            unsigned int m_bRemainActiveAfterArrival : 1;
            unsigned int SpareBits_AttractorFlags : 31;
        };
    };
    float m_fCheckTimer;                                            // 0x98
    unsigned int m_uEntityMaskingCount;                             // 0x9C
    unsigned int m_uLockedByGuid;                                   // 0xA0 999 when not locked
public:
    // Game-specific hook for attracting a server entity.
    static bool (*s_pfnProjectAttractServerEntity)(const unsigned int uGuidToAttract,
                                                   const Asura_ServerNode_GamesceneAttractor *pxAttractor);
};
typedef char AsuraServerNodeGamesceneAttractorSize[sizeof(Asura_ServerNode_GamesceneAttractor) == 164 ? 1 : -1];

#endif
