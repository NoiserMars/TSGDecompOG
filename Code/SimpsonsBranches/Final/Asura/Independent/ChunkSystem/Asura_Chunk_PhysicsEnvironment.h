#ifndef ASURA_CHUNK_PHYSICSENVIRONMENT_H
#define ASURA_CHUNK_PHYSICSENVIRONMENT_H

// The physics environment chunk: the level's collision zones.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// Physics environment chunk; the record counts the zone loader allocates follow the header.
class Asura_Chunk_PhysicsEnvironment : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;

    unsigned int m_uNumberOfSectors;                                      // 0x10
    unsigned int m_uNumberOfVertices;                                     // 0x14
    unsigned int m_uNumberOfFaces;                                        // 0x18
    unsigned int m_uNumberOfPolyFlags;                                    // 0x1C
    unsigned int m_uNumberOfMaterialIDs;                                  // 0x20
    unsigned int m_uNumberOfDoubleNodes;                                  // 0x24
};
typedef char AsuraChunkPhysicsEnvironmentSize[sizeof(Asura_Chunk_PhysicsEnvironment) == 40 ? 1 : -1];

#endif
