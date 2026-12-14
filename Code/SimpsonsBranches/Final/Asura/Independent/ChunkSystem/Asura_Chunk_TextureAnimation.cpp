// Texture animation chunk: named texture animations, each with sequences of frames. Version 1 adds each frame's added /
// removed material flags (cleared before version 2). Names the handler already holds are refused.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_TextureAnimation.h"
#include "Asura_FileAccess.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_TextureAnimation.h"

extern "C" int stricmp(const char *pcA, const char *pcB);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocates the animation's sequences.
static inline void AllocateSequences(Asura_TextureAnimation *pxThis)
{
    if (pxThis->m_uNumberOfSequences == 0)
        pxThis->m_pxSequences = 0;
    else
        pxThis->m_pxSequences = new Asura_TextureAnimationSequence[pxThis->m_uNumberOfSequences];
}

bool Asura_Chunk_TextureAnimation::Process(int iFileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_TEXTURE_ANIMATION);
    {
        Asura_TextureAnimationSequence *pxSeq;
        Asura_TextureAnimation *pxAnim;
        const char *pszAnimName;
        pszAnimName = Asura_FileAccess::ReadString(iFileHandle, 0, 0);
        if (!Asura_TextureAnimation_System::s_xHandler.NewAnimation(pszAnimName, pxAnim)) {
            if (!pxAnim) {
                Asura_ResourceAllocator::PopResource();
                return false;
            }
            stricmp(pszAnimName, pxAnim->m_xName.Buffer);
            Asura_ResourceAllocator::PopResource();
            return false;
        }
        Asura_FileAccess::ReadData(iFileHandle, &pxAnim->m_uNumberOfSequences, 4, false);
        AllocateSequences(pxAnim);
        pxSeq = pxAnim->m_pxSequences;
        for (unsigned int uSeq = 0; uSeq < pxAnim->m_uNumberOfSequences; uSeq++, pxSeq++) {
            Asura_FileAccess::ReadData(iFileHandle, &pxSeq->m_fDuration, 4, false);
            Asura_FileAccess::ReadData(iFileHandle, &pxSeq->m_uFlags, 4, false);
            Asura_FileAccess::ReadData(iFileHandle, &pxSeq->m_uNumberOfFrames, 4, false);
            if (pxSeq->m_uNumberOfFrames == 0)
                pxSeq->m_pxFrames = 0;
            else
                pxSeq->m_pxFrames = new Asura_TextureAnimationFrame[pxSeq->m_uNumberOfFrames];
            Asura_TextureAnimationFrame *pxFrame = pxSeq->m_pxFrames;
            for (unsigned int uFrame = 0; uFrame < pxSeq->m_uNumberOfFrames; uFrame++, pxFrame++) {
                Asura_FileAccess::ReadData(iFileHandle, &pxFrame->m_fU, 4, false);
                Asura_FileAccess::ReadData(iFileHandle, &pxFrame->m_fV, 4, false);
                Asura_FileAccess::ReadData(iFileHandle, &pxFrame->m_fTime, 4, false);
                if (Version >= 1) {
                    Asura_FileAccess::ReadData(iFileHandle, &pxFrame->m_uAddedMaterialFlags, 4, false);
                    Asura_FileAccess::ReadData(iFileHandle, &pxFrame->m_uRemovedMaterialFlags, 4, false);
                }
                if (Version < 2) {
                    pxFrame->m_uAddedMaterialFlags = 0;
                    pxFrame->m_uRemovedMaterialFlags = 0;
                }
            }
        }
    }
    Asura_ResourceAllocator::PopResource();
    return true;
}
