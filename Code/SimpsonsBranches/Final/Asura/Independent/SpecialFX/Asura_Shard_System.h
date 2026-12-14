#ifndef ASURA_SHARD_SYSTEM_H
#define ASURA_SHARD_SYSTEM_H

#include "Asura_Vector_3.h"
#include "Asura_Bounding_Box.h"
// Triangular shard. Three vertices + velocities, texture coords, edge lengths, still time, time left.
class Asura_Shard {
public:
    float m_fLifeTimeRemaining;                 // 0x00
    Asura_Vector_3 m_axVertices[3];             // 0x04
    Asura_Vector_3 m_axVelocities[3];           // 0x28
    float m_fTimeToStayStill;                   // 0x4C
    float m_afU[3];                             // 0x50
    float m_afV[3];                             // 0x5C
    float m_afEdgeLengths[3];                   // 0x68
};
typedef char AsuraShardSize[sizeof(Asura_Shard) == 116 ? 1 : -1];

#include "Asura_Shard_Effect.h"
class Asura_Shard_Effect;
class Asura_ResizingMempool;
template <class T> class Asura_TrackingHandlePool;

//-----------------------------------------------------------------------------
// Purpose: Shard system. Shard pool + active shard effects list, updated and rendered each frame.
//-----------------------------------------------------------------------------
class Asura_Shard_System {
    static void Platform_BeginRender();
    static void Platform_EndRender();
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Render();
    static void RenderCallback(Asura_Shard_Effect *pxShardEffect);
    static void UpdateCallback(Asura_Shard_Effect *pxShardEffect);
    static void Update();
    static void DeallocateShard(Asura_Shard *pxShard);

private:
    static int s_iNumberOfActiveShards;
    static Asura_ResizingMempool *s_pxShardPool;
    static Asura_TrackingHandlePool<Asura_Shard_Effect> *s_pxShardEffectList;
};

#endif
