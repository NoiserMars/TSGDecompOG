// Project music settings: the music file list (one empty name) and the music folder.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Only the two music-system statics this file defines.
class Asura_Music_System {
public:
    static const char *const s_aszFilenames[1];
    static const char *const s_szPath;
};
const char *const Asura_Music_System::s_aszFilenames[1] = { "" };
const char *const Asura_Music_System::s_szPath = "sounds\\music\\";
