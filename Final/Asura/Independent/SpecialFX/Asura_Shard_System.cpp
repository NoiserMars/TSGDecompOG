// Shard system. Owns a 64-shard resizing pool and an eight-effect tracking handle pool. Finished effects release
// their handles when the render pass gets to them.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Shard_System.h"
#include "Asura_Corona_System.h"   // Asura_TrackingHandlePool
#include "Asura_mempool.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node()
{
    delete[] m_pxElementPool;
    delete m_pxHandleList;
    delete m_pxNextNode;
}

inline void Asura_Shard_System::UpdateCallback(Asura_Shard_Effect *pxShardEffect)
{
    if (!(pxShardEffect->m_uFlags & 1))
        pxShardEffect->Update();
}

int Asura_Shard_System::s_iNumberOfActiveShards;
Asura_ResizingMempool *Asura_Shard_System::s_pxShardPool;
Asura_TrackingHandlePool<Asura_Shard_Effect> *Asura_Shard_System::s_pxShardEffectList;

void Asura_Shard_System::Initialise()
{
    s_iNumberOfActiveShards = 0;
    s_pxShardPool = new Asura_ResizingMempool(64, sizeof(Asura_Shard));
    s_pxShardEffectList = new Asura_TrackingHandlePool<Asura_Shard_Effect>(8);
}

void Asura_Shard_System::Shutdown()
{
    delete s_pxShardEffectList;
    s_pxShardEffectList = 0;

    s_iNumberOfActiveShards = 0;

    delete s_pxShardPool;
    s_pxShardPool = 0;
}

void Asura_Shard_System::Reset()
{
    s_pxShardEffectList->Reset();
    s_iNumberOfActiveShards = 0;
    s_pxShardPool->Reset();
}

void Asura_Shard_System::Render()
{
    Platform_BeginRender();
    s_pxShardEffectList->Traverse(RenderCallback);
    Platform_EndRender();
}

void Asura_Shard_System::RenderCallback(Asura_Shard_Effect *pxShardEffect)
{
    if (pxShardEffect->m_uFlags & 1) {
        s_pxShardEffectList->Deallocate(pxShardEffect->m_iHandle);
    } else {
        pxShardEffect->Render();
    }
}

void Asura_Shard_System::Update()
{
    s_pxShardEffectList->Traverse(UpdateCallback);
}

void Asura_Shard_System::DeallocateShard(Asura_Shard *pxShard)
{
    s_pxShardPool->Deallocate(pxShard);
    s_iNumberOfActiveShards--;
}
