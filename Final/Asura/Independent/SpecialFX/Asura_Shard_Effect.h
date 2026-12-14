#ifndef ASURA_SHARD_EFFECT_H
#define ASURA_SHARD_EFFECT_H

#include "Asura_Bounding_Box.h"

class Asura_Shard;

// Shard effect: up to 64 shards, one texture and colour, fading out over a set time.
class Asura_Shard_Effect {
public:
    // Updated and rendered from the shard system's callbacks.
    friend class Asura_Shard_System;
    Asura_Shard_Effect();
    ~Asura_Shard_Effect();
private:
    void Render();
    void Update();
    void Platform_Render(unsigned int uCamVisFlags);

    unsigned int m_uFlags;                 // 0x00
    Asura_Bounding_Box m_xBB;              // 0x04
    float m_fAlphaOutTime;                 // 0x1C
    float m_fTimeSinceLastUpdate;          // 0x20
    Asura_Shard *m_apxShards[64];          // 0x24
    int m_iNumberOfActiveShards;           // 0x124
    unsigned int m_uColour;                // 0x128
    int m_iTextureIndex;                   // 0x12C
    float m_fAlpha;                        // 0x130
    int m_iHandle;                         // 0x134
};
typedef char AsuraShardEffectSize[sizeof(Asura_Shard_Effect) == 312 ? 1 : -1];

#endif
