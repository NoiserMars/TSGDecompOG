#ifndef ASURA_SERVERENTITY_ADVANCEDLIGHT_H
#define ASURA_SERVERENTITY_ADVANCEDLIGHT_H
#include "Asura_ServerEntity_DestructibleLight.h"
#include "Asura_HashedList.h"
#include "Asura_Vector_3.h"

// Advanced light, a destructible light. Flickers on/off for random times; fades start -> end colour and grows
// start -> end radius, each optionally looping; can follow a master entity at an offset. All advanced lights are in
// one hashed list.
class Asura_ServerEntity_AdvancedLight : public virtual Asura_ServerEntity_DestructibleLight {
public:
    // Saved data.
    // NOTE: the chunk's flag bits are in a different order from the entity's.
    class ChunkData {
    public:
        enum { CURRENT_VERSION = 4 };
        float m_fMinTimeOff;                    // 0x0
        float m_fMaxTimeOff;                    // 0x4
        float m_fMinTimeOn;                     // 0x8
        float m_fMaxTimeOn;                     // 0xC
        float m_fEndColourR;                    // 0x10
        float m_fEndColourG;                    // 0x14
        float m_fEndColourB;                    // 0x18
        float m_fStartColourR;                  // 0x1C
        float m_fStartColourG;                  // 0x20
        float m_fStartColourB;                  // 0x24
        float m_fMaxFadeDownDuration;           // 0x28
        float m_fMinFadeDownDuration;           // 0x2C
        float m_fMaxFadeUpDuration;             // 0x30
        float m_fMinFadeUpDuration;             // 0x34
        float m_fMinStartColourTime;            // 0x38
        float m_fMaxStartColourTime;            // 0x3C
        float m_fMinEndColourTime;              // 0x40
        float m_fMaxEndColourTime;              // 0x44
        float m_fStartRadius;                   // 0x48
        float m_fEndRadius;                     // 0x4C
        float m_fMaxRadiusDownDuration;         // 0x50
        float m_fMinRadiusDownDuration;         // 0x54
        float m_fMaxRadiusUpDuration;           // 0x58
        float m_fMinRadiusUpDuration;           // 0x5C
        float m_fMinStartRadiusTime;            // 0x60
        float m_fMaxStartRadiusTime;            // 0x64
        float m_fMinEndRadiusTime;              // 0x68
        float m_fMaxEndRadiusTime;              // 0x6C
        union {                                 // 0x70
            unsigned int m_uFlags;
            struct {
                unsigned int m_uLoopFade : 1;
                unsigned int m_uLoopRadius : 1;
                unsigned int m_uUseMasterOrient : 1;
                unsigned int m_uActive : 1;
                unsigned int Unused : 28;
            };
        };
        unsigned int m_uMasterEntity;           // 0x74
        Asura_Vector_3 m_xOffsetFromMaster;     // 0x78
        unsigned int m_uMasterMarker;           // 0x84
    };

protected:
    virtual ~Asura_ServerEntity_AdvancedLight();
public:
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual int GetChunkBufferSize() { return 200; }
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
protected:
    virtual void MakeClientUpdateMessage();
    virtual void MakeCreateMessage(unsigned int uRequestingClientGUID);
public:
    Asura_ServerEntity_AdvancedLight();
private:
    static Asura_Hashed_List<Asura_ServerEntity_AdvancedLight> s_xList;

public:
    float m_fMinTimeOff;                        // 0x8
    float m_fMaxTimeOff;                        // 0xC
    float m_fMinTimeOn;                         // 0x10
    float m_fMaxTimeOn;                         // 0x14
    float m_fEndColourR;                        // 0x18
    float m_fEndColourG;                        // 0x1C
    float m_fEndColourB;                        // 0x20
    float m_fStartColourR;                      // 0x24
    float m_fStartColourG;                      // 0x28
    float m_fStartColourB;                      // 0x2C
    float m_fMaxFadeDownDuration;               // 0x30
    float m_fMinFadeDownDuration;               // 0x34
    float m_fMaxFadeUpDuration;                 // 0x38
    float m_fMinFadeUpDuration;                 // 0x3C
    float m_fMinStartColourTime;                // 0x40
    float m_fMaxStartColourTime;                // 0x44
    float m_fMinEndColourTime;                  // 0x48
    float m_fMaxEndColourTime;                  // 0x4C
    float m_fStartRadius;                       // 0x50
    float m_fEndRadius;                         // 0x54
    float m_fMaxRadiusDownDuration;             // 0x58
    float m_fMinRadiusDownDuration;             // 0x5C
    float m_fMaxRadiusUpDuration;               // 0x60
    float m_fMinRadiusUpDuration;               // 0x64
    float m_fMinStartRadiusTime;                // 0x68
    float m_fMaxStartRadiusTime;                // 0x6C
    float m_fMinEndRadiusTime;                  // 0x70
    float m_fMaxEndRadiusTime;                  // 0x74
    union {                                     // 0x78
        unsigned int m_uAdvLightFlags;
        struct {
            unsigned int m_uLoopRadius : 1;
            unsigned int m_uLoopFade : 1;
            unsigned int m_uUseMasterOrient : 1;
            unsigned int m_uActive : 1;
        };
    };
    unsigned int m_uMasterEntity;               // 0x7C
    Asura_Vector_3 m_xOffsetFromMaster;         // 0x80
    unsigned int m_uMasterMarker;               // 0x8C
};
typedef char AsuraServerAdvancedLightChunkDataSize[sizeof(Asura_ServerEntity_AdvancedLight::ChunkData) == 136 ? 1 : -1];
typedef char AsuraServerAdvancedLightMarker[
    (unsigned int)&((Asura_ServerEntity_AdvancedLight *)0)->m_uMasterMarker == 140 ? 1 : -1];

// Client update = destructible light's update + active flag.
class Asura_Message_AdvancedLight_ClientUpdate : public Asura_Message_DestructibleLight_ClientUpdate {
public:
    void FillAdvancedLight(const Asura_ServerEntity_AdvancedLight *pxObject)
    {
        FillDestructibleLight(pxObject);
        m_bActive = pxObject->m_uActive;
    }

    union {                                     // 0x79
        unsigned char m_ucAdvLightFlags;
        struct {
            unsigned char m_bActive : 1;
        };
    };
};
typedef char AsuraMessageAdvancedLightClientUpdateSize[sizeof(Asura_Message_AdvancedLight_ClientUpdate) == 124 ? 1 : -1];

// Create message = destructible light's update + all the advanced-light settings.
class Asura_Message_AdvancedLight_Create : public Asura_Message_DestructibleLight_ClientUpdate {
public:
    void FillAdvancedLight(const Asura_ServerEntity_AdvancedLight *pxObject)
    {
        FillDestructibleLight(pxObject);
        m_fMinTimeOff = pxObject->m_fMinTimeOff;
        m_fMaxTimeOff = pxObject->m_fMaxTimeOff;
        m_fMinTimeOn = pxObject->m_fMinTimeOn;
        m_fMaxTimeOn = pxObject->m_fMaxTimeOn;
        m_fEndColourR = pxObject->m_fEndColourR;
        m_fEndColourG = pxObject->m_fEndColourG;
        m_fEndColourB = pxObject->m_fEndColourB;
        m_fStartColourR = pxObject->m_fStartColourR;
        m_fStartColourG = pxObject->m_fStartColourG;
        m_fStartColourB = pxObject->m_fStartColourB;
        m_fMaxFadeDownDuration = pxObject->m_fMaxFadeDownDuration;
        m_fMinFadeDownDuration = pxObject->m_fMinFadeDownDuration;
        m_fMaxFadeUpDuration = pxObject->m_fMaxFadeUpDuration;
        m_fMinFadeUpDuration = pxObject->m_fMinFadeUpDuration;
        m_fMinStartColourTime = pxObject->m_fMinStartColourTime;
        m_fMaxStartColourTime = pxObject->m_fMaxStartColourTime;
        m_fMinEndColourTime = pxObject->m_fMinEndColourTime;
        m_fMaxEndColourTime = pxObject->m_fMaxEndColourTime;
        m_uLoopFade = pxObject->m_uLoopFade;
        m_fStartRadius = pxObject->m_fStartRadius;
        m_fEndRadius = pxObject->m_fEndRadius;
        m_fMaxRadiusDownDuration = pxObject->m_fMaxRadiusDownDuration;
        m_fMinRadiusDownDuration = pxObject->m_fMinRadiusDownDuration;
        m_fMaxRadiusUpDuration = pxObject->m_fMaxRadiusUpDuration;
        m_fMinRadiusUpDuration = pxObject->m_fMinRadiusUpDuration;
        m_fMinStartRadiusTime = pxObject->m_fMinStartRadiusTime;
        m_fMaxStartRadiusTime = pxObject->m_fMaxStartRadiusTime;
        m_fMinEndRadiusTime = pxObject->m_fMinEndRadiusTime;
        m_fMaxEndRadiusTime = pxObject->m_fMaxEndRadiusTime;
        m_uLoopRadius = pxObject->m_uLoopRadius;
        m_uMasterEntity = pxObject->m_uMasterEntity;
        m_xOffsetFromMaster = pxObject->m_xOffsetFromMaster;
        m_uUseMasterOrient = pxObject->m_uUseMasterOrient;
        m_uMasterMarker = pxObject->m_uMasterMarker;
        m_uActive = pxObject->m_uActive;
    }

    float m_fMinTimeOff;                        // 0x7C
    float m_fMaxTimeOff;                        // 0x80
    float m_fMinTimeOn;                         // 0x84
    float m_fMaxTimeOn;                         // 0x88
    float m_fEndColourR;                        // 0x8C
    float m_fEndColourG;                        // 0x90
    float m_fEndColourB;                        // 0x94
    float m_fStartColourR;                      // 0x98
    float m_fStartColourG;                      // 0x9C
    float m_fStartColourB;                      // 0xA0
    float m_fMaxFadeDownDuration;               // 0xA4
    float m_fMinFadeDownDuration;               // 0xA8
    float m_fMaxFadeUpDuration;                 // 0xAC
    float m_fMinFadeUpDuration;                 // 0xB0
    float m_fMinStartColourTime;                // 0xB4
    float m_fMaxStartColourTime;                // 0xB8
    float m_fMinEndColourTime;                  // 0xBC
    float m_fMaxEndColourTime;                  // 0xC0
    float m_fStartRadius;                       // 0xC4
    float m_fEndRadius;                         // 0xC8
    float m_fMaxRadiusDownDuration;             // 0xCC
    float m_fMinRadiusDownDuration;             // 0xD0
    float m_fMaxRadiusUpDuration;               // 0xD4
    float m_fMinRadiusUpDuration;               // 0xD8
    float m_fMinStartRadiusTime;                // 0xDC
    float m_fMaxStartRadiusTime;                // 0xE0
    float m_fMinEndRadiusTime;                  // 0xE4
    float m_fMaxEndRadiusTime;                  // 0xE8
    unsigned int m_uMasterEntity;               // 0xEC
    Asura_Vector_3 m_xOffsetFromMaster;         // 0xF0
    unsigned int m_uMasterMarker;               // 0xFC
    unsigned int m_uLoopFade : 1;               // 0x100
    unsigned int m_uLoopRadius : 1;
    unsigned int m_uUseMasterOrient : 1;
    unsigned int m_uActive : 1;
};
typedef char AsuraMessageAdvancedLightCreateSize[sizeof(Asura_Message_AdvancedLight_Create) == 260 ? 1 : -1];

#endif
