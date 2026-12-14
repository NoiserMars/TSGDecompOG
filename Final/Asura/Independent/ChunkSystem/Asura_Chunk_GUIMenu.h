#ifndef ASURA_CHUNK_GUIMENU_H
#define ASURA_CHUNK_GUIMENU_H

// The GUI menu, menu animator sequence and menu audio chunks.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Stream;

class Asura_Chunk_GUIMenu : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle) const;
};

class Asura_Chunk_GUIMenu_AnimatorSequences : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int fileHandle) const;
};

class Asura_Chunk_GUIMenu_Audio : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
