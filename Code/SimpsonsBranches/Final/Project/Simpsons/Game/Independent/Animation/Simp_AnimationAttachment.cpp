// Particle-effect anim attachment. Keeps an effect at its attachment point on the parent anim, can own and start
// the effect itself, deleted once the effect is gone.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_AnimationAttachment.h"
#include "Asura_PFX_Effect.h"

// The engine's shared constants, declared here for this file.
namespace Asura_Maths {
    extern Asura_Vector_3 ZeroVector3;
    extern Asura_Matrix_3x3 IdentityMatrix3x3;
}

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_AnimationAttachment_PFX::Simp_AnimationAttachment_PFX(unsigned int uEffectGuid, bool bDeleteEffectWithParent)
    : Asura_AnimationAttachment(), m_uEffectGuid(uEffectGuid)
{
    m_uStartOnFirstUpdate = false;
    m_uDeleteWhenFinished = true;
    m_uDeleteAttachedObjectWithParent = bDeleteEffectWithParent;
}

// Creates its own effect at the origin and starts it when first rendered.
Simp_AnimationAttachment_PFX::Simp_AnimationAttachment_PFX(unsigned int uTemplate, unsigned short usPFXFlags)
    : Asura_AnimationAttachment()
{
    m_uEffectGuid = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3, uTemplate, 0,
                                                    usPFXFlags | 0x20f);
    m_uDeleteWhenFinished = true;
    m_uStartOnFirstUpdate = true;
    m_uDeleteAttachedObjectWithParent = true;
}

Simp_AnimationAttachment_PFX::~Simp_AnimationAttachment_PFX()
{
    if (m_uDeleteAttachedObjectWithParent)
    {
        Asura_PFX_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid);

        if (pxEffect)
        {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
        }
    }
}

Asura_AnimationAttachment *Simp_AnimationAttachment_PFX::Clone(Asura_Animation *pxParent)
{
    Simp_AnimationAttachment_PFX *pxClone = new Simp_AnimationAttachment_PFX(this);

    pxClone->m_pxParentAnimation = pxParent;

    if (m_pxNextAttachment)
    {
        pxClone->m_pxNextAttachment = m_pxNextAttachment->Clone(pxParent);
    }

    return pxClone;
}

// Moves the effect to the attachment's world position and orientation.
void Simp_AnimationAttachment_PFX::Render(const Asura_Vector_3 &, const Asura_Matrix_3x3 &, unsigned int)
{
    Asura_PFX_Entity_Effect *pxEffect = static_cast<Asura_PFX_Entity_Effect *>(Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid));

    if (pxEffect)
    {
        Asura_Vector_3 xPos;
        Asura_Matrix_3x3 xOri;

        GetWorldRelativePosition(&xPos, &xOri);

        pxEffect->SetPosition(xPos, xOri, false);

        if (m_uStartOnFirstUpdate)
        {
            pxEffect->Start();
            m_uStartOnFirstUpdate = false;
        }
    }
}

// Done once its effect is gone.
// NOTE: the test is written as == 0, as the original build needs.
bool Simp_AnimationAttachment_PFX::NeedsDeleting() const
{
    if (m_uDeleteWhenFinished == 0) return false;

    return Asura_PFX_System::s_xHandler.GetEffect(m_uEffectGuid) == 0;
}
