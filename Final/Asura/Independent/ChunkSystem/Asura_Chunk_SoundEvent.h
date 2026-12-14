#ifndef ASURA_CHUNK_SOUNDEVENT_H
#define ASURA_CHUNK_SOUNDEVENT_H

// Sound-event chunk loaders: samples, events, mappings, mixers, phonons, global settings. Each chunk is just the
// chunk header.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

class Asura_Chunk_Stream;
class Asura_Phonon;

// Sound sample chunk.
class Asura_Chunk_SoundEvent_Sample : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int iFileHandle) const;
};

// Sound event chunk.
class Asura_Chunk_SoundEvent_Event : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int iFileHandle) const;
};

// Sound event mapping chunk.
class Asura_Chunk_SoundEvent_Mapping : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

// Sound mixer chunk.
class Asura_Chunk_SoundEvent_Mixer : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &xStream) const;
    bool Process(int iFileHandle) const;
};

// Phonon chunk; reads each phonon in turn.
class Asura_Chunk_SoundEvent_Phonon : public Asura_Chunk_Header {
    void ProcessSinglePhonon(Asura_Phonon *pxPhonon, Asura_Chunk_Stream &xStream) const;
public:
    bool Process(int iFileHandle) const;
};

// Sound-event global settings chunk.
class Asura_Chunk_SoundEvent_GlobalSettings : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;
};

#endif
