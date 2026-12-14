#ifndef ASURA_SERVERENTITY_DESTRUCTIBLELIGHT_H
#define ASURA_SERVERENTITY_DESTRUCTIBLELIGHT_H
#include "Axon_PickupViews.h"
#include "Asura_ServerEntity_PhysicsObject.h"
#include "Asura_Bounding_Box.h"
#include "Asura_HashedList.h"

class Asura_ServerEntity_DestructibleLight;

// Destructible light client update = physics object update + light range, colour, brightness, bounding box,
// corona, flags.
class Asura_Message_DestructibleLight_ClientUpdate : public Asura_MsgData_PhysicsObject_ClientUpdate {
public:
    void FillDestructibleLight(const Asura_ServerEntity_DestructibleLight *pxObject);

    float m_fRange;                             // 0x44
    float m_fR;                                 // 0x48
    float m_fG;                                 // 0x4C
    float m_fB;                                 // 0x50
    float m_fBrightness;                        // 0x54
    Asura_Bounding_Box m_xBoundingBox;          // 0x58
    float m_fCoronaRadius;                      // 0x70
    unsigned int m_uCoronaTexture;              // 0x74
    union {                                     // 0x78
        unsigned char m_ucDestLightFlags;
        struct {
            unsigned char m_bHasCorona : 1;
            unsigned char m_bUseBoundingBox : 1;
            unsigned char m_bCorona_DontFadeWithDistance : 1;
            unsigned char m_bDontLightEnv : 1;
        };
    };
};
typedef char AsuraMessageDestructibleLightSize[sizeof(Asura_Message_DestructibleLight_ClientUpdate) == 124 ? 1 : -1];
typedef char AsuraMessageDestructibleLightFlags[
    (unsigned int)&((Asura_Message_DestructibleLight_ClientUpdate *)0)->m_ucDestLightFlags == 120 ? 1 : -1];

// Destroyable light on a physics object. Range, colour, brightness, optional bounding box, corona; flags for no
// corona fade with distance and no environment lighting. Kept in one hashed list.
class Asura_ServerEntity_DestructibleLight : public virtual Asura_ServerEntity_PhysicsObject {
public:
    // The saved data.
    class ChunkData {
    public:
        float m_fR;                             // 0x0
        float m_fG;                             // 0x4
        float m_fB;                             // 0x8
        float m_fRange;                         // 0xC
        float m_fBrightness;                    // 0x10
        Asura_Bounding_Box m_xBoundingBox;      // 0x14
        float m_fCoronaRadius;                  // 0x2C
        unsigned int m_uCoronaTexture;          // 0x30
        union {                                 // 0x34
            unsigned int m_uFlags;
            struct {
                unsigned int m_bHasCorona : 1;
                unsigned int m_bUseBoundingBox : 1;
                unsigned int m_bCorona_DontFadeWithDistance : 1;
                unsigned int m_bDontLightEnv : 1;
            };
        };
    };

    virtual bool HandleMessage(const Asura_Message *pxMessage) { return false; }
    virtual void Update() {}
    virtual int GetChunkBufferSize() { return 60; }
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    Asura_ServerEntity_DestructibleLight();
protected:
    virtual ~Asura_ServerEntity_DestructibleLight();
    virtual void MakeClientUpdateMessage();
private:
    static Asura_Hashed_List<Asura_ServerEntity_DestructibleLight> s_xList;

public:
    float m_fRange;                             // 0x8
    float m_fR;                                 // 0xC
    float m_fG;                                 // 0x10
    float m_fB;                                 // 0x14
    float m_fBrightness;                        // 0x18
    Asura_Bounding_Box m_xBoundingBox;          // 0x1C
    float m_fCoronaRadius;                      // 0x34
    unsigned int m_uCoronaTexture;              // 0x38
    union {                                     // 0x3C
        unsigned int m_uDestructibleLightFlags;
        struct {
            unsigned int m_bHasCorona : 1;
            unsigned int m_bUseBoundingBox : 1;
            unsigned int m_bCorona_DontFadeWithDistance : 1;
            unsigned int m_bDontLightEnv : 1;
        };
    };
};
typedef char AsuraServerDestructibleLightChunkDataSize[sizeof(Asura_ServerEntity_DestructibleLight::ChunkData) == 56 ? 1 : -1];
typedef char AsuraServerDestructibleLightFlags[
    (unsigned int)&((Asura_ServerEntity_DestructibleLight *)0)->m_uDestructibleLightFlags == 60 ? 1 : -1];

#endif
