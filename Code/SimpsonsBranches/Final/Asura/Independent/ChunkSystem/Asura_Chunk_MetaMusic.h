#ifndef ASURA_CHUNK_METAMUSIC_H
#define ASURA_CHUNK_METAMUSIC_H

// The meta-music chunks: the level's music tracks and the in-game music state.
#include "Asura_Chunk_Attractors.h"   // Asura_Chunk_Header
#include "Asura_MetaMusic_System.h"   // Asura_MetaMusicState, the handler
#include "Asura_StringView.h"        // Asura_String

// A track's music file + its volume.
class Asura_MetaMusic_File {
public:
    Asura_String m_xFilename;                   // 0x00
    float m_fVolume;                            // 0x0C
};
typedef char AsuraMetaMusicFileSize[sizeof(Asura_MetaMusic_File) == 16 ? 1 : -1];

// Track music state: the range of files it plays, fade-in and fade-out times.
class Asura_MetaMusic_StateDefinition {
public:
    int m_iFirstIndex;                          // 0x00
    int m_iNumberOfFiles;                       // 0x04
    float m_fFadeInTime;                        // 0x08
    float m_fFadeOutTime;                       // 0x0C
};
typedef char AsuraMetaMusicStateDefinitionSize[sizeof(Asura_MetaMusic_StateDefinition) == 16 ? 1 : -1];

// Music track. Name and duration; tempo and loop length of its ambient, tension and action music; volume, thirteen
// state definitions, files, the intro loop state and how each state loops.
class Asura_MetaMusic {
public:
    ~Asura_MetaMusic();
    Asura_String m_xName;                             // 0x00
    unsigned int m_uNameHash;                         // 0x0C
    float m_fDuration;                                // 0x10
    float m_fAmbientBeatsPerMinute;                   // 0x14
    float m_fAmbientLoopBeats;                        // 0x18
    float m_fTensionBeatsPerMinute;                   // 0x1C
    float m_fTensionLoopBeats;                        // 0x20
    float m_fActionBeatsPerMinute;                    // 0x24
    float m_fActionLoopBeats;                         // 0x28
    float m_fVolume;                                  // 0x2C
    Asura_MetaMusic_StateDefinition m_axStates[13];   // 0x30
    int m_iNumberOfFiles;                             // 0x100
    Asura_MetaMusic_File *m_pxFiles;                  // 0x104
    Asura_MetaMusicState m_eIntroLoopState;           // 0x108
    union {                                           // 0x10C
        unsigned int m_uFlags;
        struct {
            unsigned int m_bPlayAmbientToEndOfLoop : 1;
            unsigned int m_bPlayTensionToEndOfLoop : 1;
            unsigned int m_bPlayActionToEndOfLoop : 1;
            unsigned int m_bChooseNewFileAfterEachLoop : 1;
        };
    };
};
typedef char AsuraMetaMusicSize[sizeof(Asura_MetaMusic) == 272 ? 1 : -1];



class Asura_ProtoSaveBlock;

// Meta-music chunk; track count follows the header.
class Asura_Chunk_MetaMusic : public Asura_Chunk_Header {
public:
    bool Process(int iFileHandle) const;

    int m_iNumberOfMusicTracks;                 // 0x10
};
typedef char AsuraChunkMetaMusicSize[sizeof(Asura_Chunk_MetaMusic) == 20 ? 1 : -1];

// In-game meta-music chunk; reads and writes the music handler's state.
class Asura_Chunk_MetaMusic_Ingame_State : public Asura_Chunk_Header {
public:
    bool Process(const char *pcBuffer) const;
    static void Create(Asura_ProtoSaveBlock &xSaveBlock);
};

#endif
