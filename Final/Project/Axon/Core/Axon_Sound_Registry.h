#ifndef AXON_SOUND_REGISTRY_H
#define AXON_SOUND_REGISTRY_H

#include "Axon_NativeSupport.h"
#include "Asura_List.h"

class Asura_ResizingMempool;

//-----------------------------------------------------------------------------
// Purpose: Sounds made in the world, recorded for AI hearing, each for a set duration.
//-----------------------------------------------------------------------------
class Axon_Sound_Registry {
public:
    // Registered sound: who made it, where, how far it carries, type, time left.
    class SoundEntry {
    public:
        unsigned int m_uSourceGuid, m_uClassification;   // 0x00, 0x04
        Asura_Vector_3 m_xPosition;                      // 0x08
        float m_fRange;                                  // 0x14
        unsigned int m_uSoundType;                       // 0x18
        float m_fLifeTime;                               // 0x1C
    };

    Axon_Sound_Registry();
    virtual ~Axon_Sound_Registry();
    virtual void Initialise();
    virtual void Update();
    virtual void Shutdown();
    virtual void RegisterSound(unsigned int uSourceGuid, unsigned int uClassification, const Asura_Vector_3 &xPosition, float fRange, unsigned int uSoundType);
    void Clear();
    const Asura_List<SoundEntry> &GetEntryList() const { return m_xEntryList; }
    Asura_ResizingMempool *m_pxEntryMempool, *m_pxListEntryMempool;   // 0x04, 0x08
    Asura_List<SoundEntry> m_xEntryList;                              // 0x0C
protected:
    static float s_fSoundDuration;
    static int s_iMempoolPageSize;
};
typedef char AxonSoundEntrySize[sizeof(Axon_Sound_Registry::SoundEntry) == 32 ? 1 : -1];

#endif
