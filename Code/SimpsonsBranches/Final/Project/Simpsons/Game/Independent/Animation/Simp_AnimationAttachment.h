#ifndef SIMP_ANIMATIONATTACHMENT_H
#define SIMP_ANIMATIONATTACHMENT_H

#include "Asura_AnimationAttachment.h"
// Animation attachment that plays a particle effect on its animation. Can create its own effect from a template,
// and can delete the effect along with its parent.
class Simp_AnimationAttachment_PFX : public Asura_AnimationAttachment {
public:
    Simp_AnimationAttachment_PFX(unsigned int uEffectGuid, bool bDeleteEffectWithParent);
    Simp_AnimationAttachment_PFX(unsigned int uTemplate, unsigned short usPFXFlags);   // creates its own effect
    Simp_AnimationAttachment_PFX(const Simp_AnimationAttachment_PFX *pxOther)
        : Asura_AnimationAttachment(pxOther), m_uEffectGuid(pxOther->m_uEffectGuid)
    {
        m_uStartOnFirstUpdate = false;
        m_uDeleteWhenFinished = true;
    }
    virtual ~Simp_AnimationAttachment_PFX();
    virtual bool NeedsDeleting() const;
    virtual Asura_AnimationAttachment *Clone(Asura_Animation *pxParent);
    virtual void Render(const Asura_Vector_3 &, const Asura_Matrix_3x3 &, unsigned int);

    unsigned int m_uEffectGuid;                              // 0x40
    unsigned int m_uDeleteWhenFinished:1, m_uStartOnFirstUpdate:1;   // 0x44
};

typedef char SimpAnimationAttachmentPFXSize[sizeof(Simp_AnimationAttachment_PFX) == 0x48 ? 1 : -1];

#endif
