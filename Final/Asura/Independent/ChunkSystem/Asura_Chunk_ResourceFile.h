#ifndef ASURA_CHUNK_RESOURCEFILE_H
#define ASURA_CHUNK_RESOURCEFILE_H

// Resource file chunk: a file embedded in the level, with type, subtype and size.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header

// Resource file chunk; the platform code processes the embedded file.
class Asura_Chunk_ResourceFile : public Asura_Chunk_Header {
public:
    bool Process(int fileHandle);

protected:
    bool LoadSoundPropertiesFromResource(int iFileHandle);
    bool LoadSoundMappingsFromResource(int iFileHandle);
    bool Platform_Process(int iFileHandle, const char *pcBuffer);

public:
    unsigned int Type;     // 0x10
    unsigned int SubType;  // 0x14
    unsigned int FileSize; // 0x18
};

// Wii streamed-sound resource file. The Wii Platform_Process hands it the chunk.
class Asura_Chunk_ResourceFile_Wii_StreamedSounds : public Asura_Chunk_ResourceFile {
public:
    bool Process(int iFileHandle);
};

typedef char AsuraChunkResourceFileSize[sizeof(Asura_Chunk_ResourceFile) == 28 ? 1 : -1];

#endif
