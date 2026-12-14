#ifndef ASURA_CHUNKLOADING_SYSTEM_H
#define ASURA_CHUNKLOADING_SYSTEM_H

// Chunk loading system. Loads Asura chunk files, hands each chunk to its loader, drives the loading bar.

class Asura_Chunk_File_Stream;
#include "Asura_Chunk_Loaders.h"   // ASURA_CHUNKID

class Asura_ProgressDisplay;

// Loads an Asura chunk file by name.
bool LoadAsuraFile(const char *pcFileName);

//-----------------------------------------------------------------------------
// Purpose: Static chunk-file loader.
//-----------------------------------------------------------------------------
// Reads a file's chunks one by one (recursing for nested files), updates the loading bar from the file pos and
// yields to background processing while loading.
class Asura_ChunkLoading_System {
public:
    static bool LoadAsuraFile(const char *szName, unsigned char *pucChecksumOutput = 0);
    static bool ProcessChunk(Asura_Chunk_File_Stream &xStream);
private:
    static bool LoadAsuraFileMain(int iHandle);
public:
    static void UpdateLoadingBarWithForcedFilePosition(unsigned int uForcedFilePos);
    static void SetFileSize(unsigned int uSize);
    static void YieldBackgroundProcessing();
    static char *Platform_GetTempChunkMemory(unsigned int size);
    static void Platform_ReturnTempChunkMemory(char *memory);

private:
    static Asura_ProgressDisplay *s_pxProgressDisplay;
    static float s_fLoadingBarInitialValue;
    static float s_fLoadingBarEndValue;
    static void (*s_pfnRender)();
    static float s_fUncompressedFileSize;
public:
    static int s_iRecursionLevel;
    static ASURA_CHUNKID s_eCurrentChunkID;
};

#endif
