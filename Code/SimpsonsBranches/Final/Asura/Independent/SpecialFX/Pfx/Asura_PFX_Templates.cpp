// Particle template frames. Either advance at the template's FPS over its lifetime (looping or clamped), or follow
// the frames' own times and cross-fade between neighbours.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Maths.h"
#include "Asura_PFX_Templates.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_PFX_Particle_Template::GetTextureFramesForCrossfadeAtTime(float fTime, const Asura_PFX_TextureFrame *&pxFrame0,
                                                                     const Asura_PFX_TextureFrame *&pxFrame1,
                                                                     float &fWeight) const
{
    if (m_bUseFPS) {
        float fFrame = m_fFPS * (m_fMinLifetime * fTime);
        int iFrame = (int)fFrame;
        fWeight = 1.0f - (fFrame - iFrame);
        if (m_bLoopAnimation) {
            pxFrame0 = &m_pxTextureFrames[iFrame % m_uNumTextureFrames];
            pxFrame1 = &m_pxTextureFrames[(iFrame + 1) % m_uNumTextureFrames];
        } else {
            int iMaxFrame = m_uNumTextureFrames - 1;
            int iClamped0 = Asura_Maths::ClampToRange(iFrame, 0, iMaxFrame);
            int iClamped1 = Asura_Maths::ClampToRange(iFrame + 1, 0, iMaxFrame);
            pxFrame0 = &m_pxTextureFrames[iClamped0];
            pxFrame1 = &m_pxTextureFrames[iClamped1];
        }
    } else {
        float fLastFrameTime = m_pxTextureFrames[m_uNumTextureFrames - 1].m_fTime;
        if (fTime >= fLastFrameTime) {
            fWeight = 0.0f;
            pxFrame1 = &m_pxTextureFrames[m_uNumTextureFrames - 1];
            pxFrame0 = &m_pxTextureFrames[m_uNumTextureFrames - 1];
        } else {
            fWeight = 1.0f;
            int iFrame0 = 0;
            int iFrame1;
            for (iFrame1 = m_uNumTextureFrames - 1; iFrame1 >= 1; iFrame1--) {
                iFrame0 = iFrame1 - 1;
                float fThisFrameTime = m_pxTextureFrames[iFrame0].m_fTime;
                float fNextFrameTime = m_pxTextureFrames[iFrame1].m_fTime;
                if (fTime > fThisFrameTime) {
                    float fCrossfadeDuration = fNextFrameTime - fThisFrameTime;
                    float fCrossfadeTime = fTime - fThisFrameTime;
                    fWeight = (fCrossfadeDuration - fCrossfadeTime) / fCrossfadeDuration;
                    break;
                }
            }
            pxFrame0 = &m_pxTextureFrames[iFrame0];
            pxFrame1 = &m_pxTextureFrames[iFrame1];
        }
    }
}
