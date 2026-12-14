#ifndef ASURA_SERVERENTITY_PFX_EFFECT_H
#define ASURA_SERVERENTITY_PFX_EFFECT_H

#include "Asura_Entity_Server.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_PFX_Volume.h"
// PFX effect entity saved state, chunk versions 8 and 9.
class Asura_Entity_PFX_Effect_ChunkData {
public:
    Asura_Vector_3 m_xPosition;                 // 0x00
    Asura_Comp_Quat_Fast m_xOrientation;        // 0x0C
    unsigned int m_uEffectTemplateHash;         // 0x10
    Asura_Vector_3 m_xCollisionPosition;        // 0x14
    Asura_Vector_3 m_xCollisionDirection;       // 0x20
    float m_fTimeSinceLastActivateMessage;      // 0x2C
    float m_fMinRetriggerTime;                  // 0x30
    float m_fMaxRetriggerTime;                  // 0x34
    union {                                     // 0x38
        unsigned int m_uFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bIgnoreModuleLinking : 1;
            unsigned int m_bSkyboxEffect : 1;
            unsigned int m_bWaterDistorterEffect : 1;
        };
    };
};
typedef char AsuraPFXEffectChunkDataSize[sizeof(Asura_Entity_PFX_Effect_ChunkData) == 60 ? 1 : -1];
// Same, chunk version 7.
class Asura_Entity_PFX_Effect_ChunkData_V7 {
public:
    Asura_Vector_3 m_xPosition;                 // 0x00
    Asura_Comp_Quat_Fast m_xOrientation;        // 0x0C
    unsigned int m_uEffectTemplateHash;         // 0x10
    Asura_Vector_3 m_xCollisionPosition;        // 0x14
    Asura_Vector_3 m_xCollisionDirection;       // 0x20
    float m_fTimeSinceLastActivateMessage;      // 0x2C
    union {                                     // 0x30
        unsigned int m_uFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bIgnoreModuleLinking : 1;
            unsigned int m_bSkyboxEffect : 1;
        };
    };
};
typedef char AsuraPFXEffectChunkDataV7Size[sizeof(Asura_Entity_PFX_Effect_ChunkData_V7) == 52 ? 1 : -1];

// PFX effect entity. Plays an effect template at a position (optionally from a source volume, with a collision
// position); retriggers after a random time between a min and a max.
class Asura_ServerEntity_PFX_Effect : public Asura_Entity_Server {
public:
    Asura_ServerEntity_PFX_Effect(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_PFX_Effect();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void MakeClientUpdateMessage() {}

    unsigned int m_uEffectTemplateHash;         // 0x14
private:
    Asura_Vector_3 m_xPosition;                 // 0x18
    Asura_Matrix_3x3 m_xOrientation;            // 0x24
public:
    Asura_Vector_3 m_xCollisionPosition;        // 0x48
    Asura_Vector_3 m_xCollisionDirection;       // 0x54
    Asura_PFX_Volume m_xSourceVolume;           // 0x60
    float m_fMinRetriggerTime;                  // 0x80
    float m_fMaxRetriggerTime;                  // 0x84
private:
    float m_fTimeOfLastActivateMessage;         // 0x88
public:
    union {                                     // 0x8C
        unsigned int m_uFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bIgnoreModuleLinking : 1;
            unsigned int m_bSkyboxEffect : 1;
            unsigned int m_bWaterDistorterEffect : 1;
        };
    };
};
typedef char AsuraServerEntityPFXEffectSize[sizeof(Asura_ServerEntity_PFX_Effect) == 144 ? 1 : -1];

#endif
