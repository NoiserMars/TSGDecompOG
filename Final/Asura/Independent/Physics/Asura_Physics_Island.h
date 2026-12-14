#ifndef ASURA_PHYSICS_ISLAND_H
#define ASURA_PHYSICS_ISLAND_H

// Physics islands: groups of touching bodies solved together, allocated each step from one fixed buffer.
extern "C" void *memalign(unsigned long, unsigned long);
extern "C" void free(void *);

class Asura_Physics_RigidBodyInstance;
class Asura_Physics_Pairing;

// Buffer handed out front to back, released all at once.
class Asura_Physics_MemoryPool {
public:
    Asura_Physics_MemoryPool(unsigned int uSizeInBytes)
    {
        m_pucBuffer = (unsigned char *)memalign(16, uSizeInBytes);
        m_pucFreeMem = m_pucBuffer;
        m_pucEndOfBuffer = m_pucBuffer + uSizeInBytes;
    }
    void Reset() { m_pucFreeMem = m_pucBuffer; }
    ~Asura_Physics_MemoryPool() { free(m_pucBuffer); }
    // Next uNumBytes bytes, or 0 once the buffer is used up.
    unsigned char *AllocateBytes(unsigned int uNumBytes)
    {
        unsigned char *pucMem = m_pucFreeMem;
        m_pucFreeMem += uNumBytes;
        if (m_pucFreeMem <= m_pucEndOfBuffer)
            return pucMem;
        return 0;
    }

private:
    unsigned char *m_pucFreeMem;                         // +0
    unsigned char *m_pucBuffer;                          // +4
    unsigned char *m_pucEndOfBuffer;                     // +8
};

// Body in an island's list.
class Asura_Physics_Island_ObjectNode {
public:
    Asura_Physics_RigidBodyInstance *m_pxObject;         // +0
    Asura_Physics_Island_ObjectNode *m_pxNextObjectNode; // +4
};

// Pairing in an island's list.
class Asura_Physics_Island_PairingNode {
public:
    Asura_Physics_Pairing *m_pxPairing;                  // +0
    Asura_Physics_Island_PairingNode *m_pxNextPairingNode; // +4
};

// Island: a group of bodies and the pairings between them. A step's islands form one list.
class Asura_Physics_Island {
public:
    static void ResetAllIslands()
    {
        s_xMemory.Reset();
        s_pxFirstIsland = 0;
    }
    static Asura_Physics_Island *GetFirstIsland() { return s_pxFirstIsland; }
    // New empty island at the head of the list; 0 once island memory is used up.
    static Asura_Physics_Island *Create()
    {
        Asura_Physics_Island *pxIsland =
            (Asura_Physics_Island *)s_xMemory.AllocateBytes(sizeof(Asura_Physics_Island));
        if (pxIsland) {
            pxIsland->m_pxObjectNode = 0;
            pxIsland->m_pxPairingNode = 0;
            pxIsland->m_pxNextIsland = s_pxFirstIsland;
            s_pxFirstIsland = pxIsland;
        }
        return pxIsland;
    }
    static void AssignSameIsland(Asura_Physics_RigidBodyInstance *pxInstanceA,
                                 Asura_Physics_RigidBodyInstance *pxInstanceB, Asura_Physics_Pairing *pxPairing);
    void MergeIsland(Asura_Physics_Island *pxIsland);
    // Puts a body at the head of the island's list.
    void AddObject(Asura_Physics_RigidBodyInstance *pxObject)
    {
        Asura_Physics_Island_ObjectNode *pxNode =
            (Asura_Physics_Island_ObjectNode *)s_xMemory.AllocateBytes(sizeof(Asura_Physics_Island_ObjectNode));
        if (pxNode) {
            pxNode->m_pxNextObjectNode = m_pxObjectNode;
            pxNode->m_pxObject = pxObject;
            m_pxObjectNode = pxNode;
        }
    }
    bool IsPairingPresent(const Asura_Physics_Pairing *pxPairing) const;
    void AddPairing(Asura_Physics_Pairing *pxPairing);
    void AddPairingIfNotAlreadyPresent(Asura_Physics_Pairing *pxPairing);
    Asura_Physics_Island *GetNextIsland() { return m_pxNextIsland; }

    Asura_Physics_Island_ObjectNode *m_pxObjectNode;     // +0
    Asura_Physics_Island_PairingNode *m_pxPairingNode;   // +4

private:
    Asura_Physics_Island *m_pxNextIsland;                // +8

    static Asura_Physics_Island *s_pxFirstIsland;
    static Asura_Physics_MemoryPool s_xMemory;
};
typedef char AsuraPhysicsIslandSize[sizeof(Asura_Physics_Island) == 12 ? 1 : -1];

#endif
