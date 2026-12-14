// Meta-music chunks. The meta-music chunk (once per level; refused while tracks exist) reads every track: name, hash,
// duration, ambient (and from version 4 tension and action) tempo and loop length, volume (version 1), flags (3),
// intro loop state (5), the thirteen state definitions (before version 2 the second also fills the third and fourth)
// and the files. In-game chunk saves / restores the music state. Flag bit 0 makes a chunk report itself unprocessed.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_MetaMusic.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Chunk_Loaders.h"
#include "Asura_ResourceAllocator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates a track's files (none for count 0).
static inline void AllocateFiles(Asura_MetaMusic *pxMusic, unsigned int iNumberOfFiles)
{
    if (iNumberOfFiles == 0)
        pxMusic->m_pxFiles = 0;
    else
        pxMusic->m_pxFiles = new Asura_MetaMusic_File[iNumberOfFiles];
}

bool Asura_Chunk_MetaMusic::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    if (Asura_MetaMusic_System::s_xHandler.m_iNumberOfMusicTracks)
        return false;
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_META_MUSIC);
    {
        Asura_MetaMusic *pxMusic = Asura_MetaMusic_System::s_xHandler.Initialise(m_iNumberOfMusicTracks);
        for (int i = 0; i < m_iNumberOfMusicTracks; i++, pxMusic++) {
            xStream.ReadString(&pxMusic->m_xName);
            xStream >> pxMusic->m_uNameHash;
            xStream >> pxMusic->m_fDuration;
            xStream >> pxMusic->m_fAmbientBeatsPerMinute;
            xStream >> pxMusic->m_fAmbientLoopBeats;
            if (Version >= 4) {
                xStream >> pxMusic->m_fTensionBeatsPerMinute;
                xStream >> pxMusic->m_fTensionLoopBeats;
                xStream >> pxMusic->m_fActionBeatsPerMinute;
                xStream >> pxMusic->m_fActionLoopBeats;
            } else {
                pxMusic->m_fTensionBeatsPerMinute = pxMusic->m_fActionBeatsPerMinute = pxMusic->m_fAmbientBeatsPerMinute;
                pxMusic->m_fTensionLoopBeats = pxMusic->m_fActionLoopBeats = pxMusic->m_fAmbientLoopBeats;
            }
            if (Version >= 1)
                xStream >> pxMusic->m_fVolume;
            else
                pxMusic->m_fVolume = 1.0f;
            if (Version >= 3)
                xStream >> pxMusic->m_uFlags;
            else
                pxMusic->m_uFlags = 0;
            if (Version >= 5) {
                int iIntroLoopState;
                xStream >> iIntroLoopState;
                pxMusic->m_eIntroLoopState = (Asura_MetaMusicState)iIntroLoopState;
            } else {
                pxMusic->m_eIntroLoopState = ASURA_METAMUSIC_AMBIENT;
            }
            for (int iState = 0; iState < 13; iState++) {
                xStream >> pxMusic->m_axStates[iState].m_iFirstIndex;
                xStream >> pxMusic->m_axStates[iState].m_iNumberOfFiles;
                xStream >> pxMusic->m_axStates[iState].m_fFadeInTime;
                xStream >> pxMusic->m_axStates[iState].m_fFadeOutTime;
                if (Version < 2 && iState == 1) {
                    pxMusic->m_axStates[2] = pxMusic->m_axStates[1];
                    pxMusic->m_axStates[3] = pxMusic->m_axStates[1];
                    iState += 2;
                }
            }
            xStream >> pxMusic->m_iNumberOfFiles;
            if (pxMusic->m_iNumberOfFiles) {
                AllocateFiles(pxMusic, pxMusic->m_iNumberOfFiles);
                for (int iFile = 0; iFile < pxMusic->m_iNumberOfFiles; iFile++) {
                    xStream.ReadString(&pxMusic->m_pxFiles[iFile].m_xFilename);
                    if (Version >= 1)
                        xStream >> pxMusic->m_pxFiles[iFile].m_fVolume;
                    else
                        pxMusic->m_pxFiles[iFile].m_fVolume = 1.0f;
                }
            } else {
                pxMusic->m_pxFiles = 0;
            }
        }
    }
    Asura_ResourceAllocator::PopResource();
    if (Flags & 1)
        return false;
    return true;
}

bool Asura_Chunk_MetaMusic_Ingame_State::Process(const char *pcBuffer) const
{
    Asura_Chunk_Memory_Stream xStream((const unsigned char *)pcBuffer, Size - 4);
    Asura_MetaMusic_System::s_xHandler.ReadFromChunkStream(xStream);
    return true;
}

void Asura_Chunk_MetaMusic_Ingame_State::Create(Asura_ProtoSaveBlock &xSaveBlock)
{
    Asura_Chunk_SaveBlock_Stream xStream(&xSaveBlock);
    xStream.WriteChunk_Start(ASURA_CHUNK_METAMUSIC_INGAME, 0, 0);
    Asura_MetaMusic_System::s_xHandler.WriteToChunkStream(xStream);
    xStream.WriteChunk_End();
}
