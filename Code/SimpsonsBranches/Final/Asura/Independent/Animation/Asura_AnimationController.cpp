// Animation controller blends. A replacement blend takes over the old blend's previous controller; with no current
// blend the new one is deleted.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_AnimationController.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_AnimationController::Asura_AnimationController(const unsigned int uControllerHash, const unsigned int uFlags,
                                                     const unsigned int uPriority)
    : m_szName(0), m_pxAsuraAnimation(0), m_uControllerHash(uControllerHash), m_uParentControllerHash(0),
      m_uFlags(uFlags), m_uPriority(uPriority), m_pxBlendToNextController(0), m_pxBlendToPreviousController(0)
{
}

Asura_AnimationController::~Asura_AnimationController()
{
    delete m_pxBlendToNextController;
}

void Asura_AnimationController::ReplaceBlendToPreviousController(Asura_AnimationBlend *pxNewBlend)
{
    if (m_pxBlendToPreviousController) {
        Asura_AnimationController *pxPreviousController = m_pxBlendToPreviousController->m_pxPreviousController;
        m_pxBlendToPreviousController->m_pxNextController = 0;
        m_pxBlendToPreviousController->m_pxPreviousController = 0;
        delete m_pxBlendToPreviousController;
        pxNewBlend->m_pxNextController = this;
        pxNewBlend->m_pxPreviousController = pxPreviousController;
        pxPreviousController->m_pxBlendToNextController = pxNewBlend;
        m_pxBlendToPreviousController = pxNewBlend;
    } else {
        delete pxNewBlend;
    }
}
