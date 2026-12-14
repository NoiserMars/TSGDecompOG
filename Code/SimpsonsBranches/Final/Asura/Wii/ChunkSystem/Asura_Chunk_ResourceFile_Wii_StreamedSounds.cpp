// Wii streamed sounds chunk: the sound file's streamed sounds, each with hash, offset and size. Every sound goes
// into the last slot. Version word is read, never used.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_ResourceFile.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_FileAccess.h"
#include "Asura_Wii_Sound.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ResourceFile_Wii_StreamedSounds::Process(int iFileHandle)
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    int aiSoundData[3];
    int iVersion;
    int iNumberOfSounds;
    xStream >> iVersion;
    xStream >> iNumberOfSounds;
    if (iNumberOfSounds > 0) {
        Asura_Wii_Sound::InitStreamedSounds(Asura_FileAccess::GetFilename(iFileHandle));
        for (int i = 0; i < iNumberOfSounds; i++) {
            xStream >> aiSoundData[0];
            xStream >> aiSoundData[1];
            xStream >> aiSoundData[2];
            Asura_Wii_Sound::AddStreamingSoundData(0x7FFFFFFF, aiSoundData[1], aiSoundData[2], aiSoundData[0]);
        }
    }
    return false;
}
