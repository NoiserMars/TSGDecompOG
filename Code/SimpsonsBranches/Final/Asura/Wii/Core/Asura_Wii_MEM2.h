#ifndef ASURA_WII_MEM2_H
#define ASURA_WII_MEM2_H

// Pair of MEM2 heap values kept by Asura_Wii_MEM2; both start at -1.
class Asura_MEM2_State {
public:
    Asura_MEM2_State() : m_iFirst(-1), m_iSecond(-1) {}

    int m_iFirst;    // 0x00
    int m_iSecond;   // 0x04
};
// Wii MEM2 heap: alloc / free from the second main memory bank.
class Asura_Wii_MEM2 {
public:
    static void *Allocate(unsigned long uSize, bool bOutOfMemoryIsFatal);
    static void Free(void *pvData);

    static Asura_MEM2_State m_axPreviousStates[2];
    static bool s_bInitialised;
    static unsigned int s_uNumAllocations;
};

typedef char AsuraMEM2StateSize[sizeof(Asura_MEM2_State) == 8 ? 1 : -1];

#endif
