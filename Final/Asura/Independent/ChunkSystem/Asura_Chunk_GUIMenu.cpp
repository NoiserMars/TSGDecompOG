// Menu chunks (version 0 only). A menu chunk carries a version and a root type; type 1 = menu page, read through the
// page. The audio chunk reports false whether it reads or not. Known animator sequences are skipped; new ones are
// created and read.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_GUIMenu.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Hash.h"
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_Allocators.h"
#include "Asura_GUIMenu_Animator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_GUIMenu::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    bool bResult;
    if (Version > 0) {
        bResult = false;
    } else {
        unsigned int uRootType = 0;
        unsigned int uVersion;
        bResult = false;
        xStream >> uVersion;
        xStream >> uRootType;
        if (uRootType == 1) {
            Asura_GUIMenu_CreateMenuPage()->ReadFromChunkStream(xStream, 0, uVersion);
            bResult = true;
        }
    }
    return bResult;
}

bool Asura_Chunk_GUIMenu_Audio::Process(int iFileHandle) const
{
    Asura_Chunk_File_Stream xStream(iFileHandle);
    if (Version > 0)
        return false;
    Asura_GUIMenu_Audio::ReadFromChunkStream(xStream);
    return false;
}

bool Asura_Chunk_GUIMenu_AnimatorSequences::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version > 0)
        return false;
    unsigned int uNumSequences;
    xStream >> uNumSequences;
    char acName[256];
    for (unsigned int u = 0; u < uNumSequences; u++) {
        xStream.ReadString(acName, 256);
        if (Asura_GUIMenu_Animator_Storage::FindSequence(Asura_GetHashID(acName))) {
            if (!Asura_GUIMenu_Animator_Sequence::SkipChunkData(xStream))
                return false;
        } else {
            Asura_GUIMenu_Animator_Sequence *pxSequence = new Asura_GUIMenu_Animator_Sequence(acName);
            if (!pxSequence->ReadFromChunkStream(xStream))
                return false;
        }
    }
    return true;
}

bool Asura_Chunk_GUIMenu_AnimatorSequences::Process(int fileHandle) const
{
    Asura_Chunk_File_Stream xStream(fileHandle);
    return Process(xStream);
}
