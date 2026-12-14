#ifndef ASURA_CHUNK_NAVIGATION_H
#define ASURA_CHUNK_NAVIGATION_H

// The navigation chunk: the waypoint and cover point counts.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Stream;

// Level navigation data: waypoint mesh, its connections and coverpoints, waypoint tree.
class Asura_Chunk_Navigation : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int fileHandle) const;

    int m_iNumWaypoints;                        // 0x10
    int m_iNumCoverpoints;                      // 0x14
};

#endif
