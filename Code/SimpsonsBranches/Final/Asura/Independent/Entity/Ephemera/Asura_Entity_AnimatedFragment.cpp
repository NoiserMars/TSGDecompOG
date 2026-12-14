// Animated fragment. Plays its skin's animation once at its spawn position, fades out over one second of game time,
// then destroys itself. No animation: destroyed at once.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Entity_Fragment.h"
#include "Asura_Animation.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Entity_AnimatedFragment::Asura_Entity_AnimatedFragment(unsigned int uSkinHash, unsigned int uAnimHash,
                                                             const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient)
    : m_fFadeTimer(1.0f)
{
    m_xShapeInstance.SetSkinAndAnimID(uSkinHash, uAnimHash, 0, 0.0f);
    m_xShapeInstance.SetNewPosAndOri(xPos, xOrient);
    AddToUpdateableList();
}

Asura_Entity_AnimatedFragment::~Asura_Entity_AnimatedFragment()
{
    RemoveFromUpdateableList(true);
}

void Asura_Entity_AnimatedFragment::Update()
{
    Asura_Animation *pxAnimation = m_xShapeInstance.m_pxAnimation;
    if (pxAnimation && pxAnimation->m_xPrimaryWrapper.GetPrimaryAnimHashID()) {
        if (pxAnimation->m_xPrimaryWrapper.GetTimer(0) == 1.0f) {
            m_fFadeTimer -= Asura_Timers::GetGameTimeSlice();
            if (m_fFadeTimer < 0.0f)
                m_fFadeTimer = 0.0f;
        }
    } else {
        m_fFadeTimer = 0.0f;
    }
    if (m_fFadeTimer > 0.0f)
        m_xShapeInstance.m_fAlpha = Asura_Maths::Min(1.0f, m_fFadeTimer);
    else
        SetAsDestroyed();
}

void Asura_Entity_AnimatedFragment::Render()
{
    m_xShapeInstance.Render(0);
}
