#ifndef ASURA_FILE_ACCESS_H
#define ASURA_FILE_ACCESS_H

// Open / read / skip / close the game's files by handle, over the Wii platform layer.

class Asura_Handle_List;
class Asura_Huffman_Decoder;

//-----------------------------------------------------------------------------
// Purpose: Static file service.
//-----------------------------------------------------------------------------
// Open by name (or from memory), read through handles; disc access is in the platform code.
class Asura_FileAccess {
public:
    static bool ReadData(int iFileHandle, void *pvDest, int iNumBytes, bool bFailureHandledExternally);
    static bool SkipData(int iFileHandle, int iNumBytes);
    static unsigned int GetFilePosition(int iFileHandle);
    static void Initialise();
    static void Shutdown();
    static int Open(const char *szFilename, bool bFlag);
    static int OpenFromMemory(const void *pvData, unsigned int uSize, bool bFlag);
    static const char *ReadString(int iFileHandle, unsigned int *puLength, unsigned int *puSizeInInts);
    static void Close(int iFileHandle, unsigned char *pucChecksum);
    static const char *GetFilename(int iFileHandle);
    // Reads and checks the Asura file header.
    static bool ProcessAsuraFileHeader(int iFileHandle);
    static Asura_Huffman_Decoder &SetCompressed(int iFileHandle);
private:
    static void Platform_Initialise();
    static void Platform_Shutdown();
    static bool Platform_SkipUncompressedData(int iFileHandle, unsigned int uNumBytes);
    static bool Platform_Open(int fileHandle, const char *filename);
    static bool Platform_Close(int fileHandle);
public:
    static bool Platform_ReadData(int iFileHandle, void *pvDestination, unsigned int uNumBytes);
    static bool Platform_FileExists(const char *pcFileName);
public:
    static unsigned int Platform_GetFileSize(int iFileHandle);
private:
    static Asura_Handle_List *HandleList;
    static bool s_abFileIsRaw[2];
};

#endif
