// Streaming background sound chunks. The level chunk loads the default sound, the sounds and their volume tree into
// Asura_StreamingBackgroundSound_System; the in-game chunk saves / restores each sound's flag word.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_StreamingBackgroundSound.h"
#include "Asura_StreamingBackgroundSound_System.h"
#include "Asura_AABB_Tree.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_FileAccess.h"
#include "Asura_Hash.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates iCount objects, or none for a zero count.
template <class T> static inline void NewArray(T *&rpxArray, int iCount)
{
    if (iCount == 0)
        rpxArray = 0;
    else
        rpxArray = new T[iCount];
}

bool Asura_Chunk_StreamingBackgroundSound::Process(int iFileHandle) const
{
    if (Asura_StreamingBackgroundSound_System::s_iNumberOfSounds)
        return false;
    if (Version >= 6)
        Asura_FileAccess::ReadData(iFileHandle, &Asura_StreamingBackgroundSound_System::s_uNextID, sizeof(unsigned int),
                                   false);
    int iNumDefaultSounds = 1;
    if (Version >= 5) {
        Asura_FileAccess::ReadData(iFileHandle, &iNumDefaultSounds, sizeof(int), false);
        if (iNumDefaultSounds != 1)
            return false;
    }
    Asura_DefaultStreamingBackgroundSound *pxDefaultSound = &Asura_StreamingBackgroundSound_System::s_xDefaultSound;
    for (int i = 0; i < iNumDefaultSounds; i++, pxDefaultSound++) {
        Asura_FileAccess::ReadData(iFileHandle, &pxDefaultSound->m_fVolume, sizeof(float), false);
        const char *pszFilename = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        if (pszFilename && *pszFilename) {
            pxDefaultSound->m_xFilename = pszFilename;
            pxDefaultSound->m_uFilenameHash = Asura_GetHashID(pszFilename);
        }
        if (Version >= 4)
            Asura_FileAccess::ReadData(iFileHandle, &pxDefaultSound->m_uMixer, sizeof(unsigned int), false);
    }
    Asura_StreamingBackgroundSound_System::s_uFlags = Version < 3 ? 0 : m_uSBSFlags;
    Asura_StreamingBackgroundSound_System::s_iNumberOfSounds = m_iNumberOfSounds;
    if (m_iNumberOfSounds) {
        Asura_StreamingBackgroundSound *pxSound;
        NewArray(pxSound, m_iNumberOfSounds);
        Asura_StreamingBackgroundSound_System::s_pxSounds = pxSound;
        for (int i = 0; i < m_iNumberOfSounds; i++, pxSound++) {
            if (Version == 0)
                Asura_FileAccess::SkipData(iFileHandle, 4);
            Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fVolume, sizeof(float), false);
            Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_xInnerBox, sizeof(Asura_Bounding_Box), false);
            Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_xOuterBox, sizeof(Asura_Bounding_Box), false);
            if (Version < 2) {
                pxSound->m_xOrient.x = 0.0f;
                pxSound->m_xOrient.y = 0.0f;
                pxSound->m_xOrient.z = 0.0f;
                pxSound->m_xOrient.w = 1.0f;
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_xOrient, sizeof(Asura_Quat), false);
            }
            if (Version < 4)
                pxSound->m_uMixer = 0;
            else
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_uMixer, sizeof(unsigned int), false);
            if (Version >= 5)
                Asura_FileAccess::SkipData(iFileHandle, 4);
            const char *pszFilename = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
            if (pszFilename && *pszFilename) {
                pxSound->m_xFilename = pszFilename;
                pxSound->m_uFilenameHash = Asura_GetHashID(pszFilename);
            } else {
                pxSound->m_uFilenameHash = 0;
            }
            if (Version < 6) {
                pxSound->m_uFlags = 1;
                pxSound->m_uID = Asura_StreamingBackgroundSound_System::GenerateID();
                pxSound->m_uGuid = ASURA_GUID_UNREGISTERED;
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_uFlags, sizeof(unsigned int), false);
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_uID, sizeof(unsigned int), false);
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_uGuid, sizeof(unsigned int), false);
            }
            if (Version < 7) {
                pxSound->m_fInnerRadius = 5.0f;
                pxSound->m_fOuterRadius = 20.0f;
                pxSound->m_xPosition = pxSound->m_xInnerBox.CalculateCentre();
            } else {
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fInnerRadius, sizeof(float), false);
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_fOuterRadius, sizeof(float), false);
                Asura_FileAccess::ReadData(iFileHandle, &pxSound->m_xPosition, sizeof(Asura_Vector_3), false);
            }
        }
        Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_AABB_TREE);
        Asura_AABB_Tree *pxTree = new Asura_AABB_Tree;
        Asura_StreamingBackgroundSound_System::s_pxVolumeTree = pxTree;
        if (m_iNumberOfSounds > 1)
            NewArray(pxTree->Nodes, m_iNumberOfSounds - 1);
        else
            pxTree->Nodes = 0;
        Asura_FileAccess::ReadData(iFileHandle, &pxTree->RootBoundingBox, sizeof(Asura_Bounding_Box), false);
        {
            Asura_AABB_Tree_Node *pxNode = pxTree->Nodes;
            for (int i = 0; i < m_iNumberOfSounds - 1; i++, pxNode++)
                Asura_FileAccess::ReadData(iFileHandle, pxNode, sizeof(Asura_AABB_Tree_Node), false);
        }
        Asura_ResourceAllocator::PopResource();
    }
    return true;
}

bool Asura_Chunk_StreamingBackgroundSound_InGame::Process(const char *pcChunkBuffer) const
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    if (Version > 0)
        return false;
    int iNumberOfSounds;
    xStream >> iNumberOfSounds;
    if (iNumberOfSounds != Asura_StreamingBackgroundSound_System::s_iNumberOfSounds)
        return false;
    int i;
    Asura_StreamingBackgroundSound *pxSound = Asura_StreamingBackgroundSound_System::s_pxSounds;
    for (i = 0; i < iNumberOfSounds; i++, pxSound++)
        xStream >> pxSound->m_uFlags;
    return true;
}

// Returns a count read through a reference.
static inline int GetCount(const int &iCount)
{
    return iCount;
}

void Asura_Chunk_StreamingBackgroundSound_InGame::Create(Asura_ProtoSaveBlock *pxSaveBlock)
{
    Asura_Chunk_SaveBlock_Stream xStream(pxSaveBlock);
    if (Asura_StreamingBackgroundSound_System::s_iNumberOfSounds) {
        xStream.WriteChunk_Start(0x47494253, 0, 0);
        int i;
        Asura_StreamingBackgroundSound *pxSound;
        int iNumberOfSounds = GetCount(Asura_StreamingBackgroundSound_System::s_iNumberOfSounds);
        xStream << Asura_StreamingBackgroundSound_System::s_iNumberOfSounds;
        pxSound = Asura_StreamingBackgroundSound_System::s_pxSounds;
        for (i = 0; i < iNumberOfSounds; i++, pxSound++)
            xStream << pxSound->m_uFlags;
        xStream.WriteChunk_End();
    }
}
