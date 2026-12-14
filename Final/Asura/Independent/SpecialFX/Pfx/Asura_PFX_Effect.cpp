// Base particle effect. Construction / registration, bounding box, which cameras can see the effect (module linking
// + frustum, recomputed once per frame), and the particle render and update passes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Templates.h"
#include "Asura_PFX_Classes.h"
#include "Asura_Module_System.h"
#include "Asura_Camera.h"
#include "Asura_Timers.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The frame counter, read through a reference.
static inline const unsigned int &CurrentFrameNumber()
{
    return Asura_Timers::s_uFrameNumber;
}

Asura_PFX_Effect::Asura_PFX_Effect(unsigned short usPFXFlags)
    : m_eState(ASURA_PFX_EFFECT_RUNNING), m_usPFXFlags(usPFXFlags), m_ucCameraFlags(255),
      m_ucCameraFlagsIgnoringFrustum(255)
{
    Asura_PFX_System::s_xHandler.RegisterEffect(this, Asura_PFX_System::s_uNextEffectID++);
    for (int i = 0; i < 4; ++i)
        m_iLastKnownModule[i] = -1;
    m_bAbandonModuleList = false;
    m_bModuleListValid = false;
    m_uPrevCalcFrameNumber = 0;
    m_uCalcInSuccession = 0;
    m_uRestartFrameNumber = 0;
    m_uCameraFlagsFrameStamp = 0;
    m_xBB.Zero();
    m_fBoundingRadius = 0.0f;
    m_xDelta.Zero();
    m_bBoundingBoxValid = false;
    m_fSpeedScale = 1.0f;
    m_fSizeScale = 1.0f;
    m_fReleaseRateScale = 1.0f;
}

Asura_PFX_Effect::~Asura_PFX_Effect()
{
}

void Asura_PFX_Effect::RenderParticles(const Asura_PFX_Particle *const pxParticles, unsigned int uNumParticles,
                                       const Asura_PFX_Particle_Template *pxTemplate, const Asura_RGBA &xLightColour,
                                       void *)
{
    if (!GetCameraFlags(true))
        return;
    if (pxTemplate->m_iTextureHandle == -1)
        return;
    Platform_RenderParticles(pxParticles, uNumParticles, pxTemplate, xLightColour);
}

void Asura_PFX_Effect::UpdateParticles(Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                                       const Asura_PFX_Source_Template *pxSourceTemplate,
                                       const Asura_PFX_Particle_Template *pxParticleTemplate) const
{
    if (!uNumParticles)
        return;
    Asura_Vector_3 xCollisionPosition;
    Asura_Vector_3 xCollisionDirection;
    Asura_Vector_3 xGravityPosition;
    bool bUseCollisionPlane = false;
    bool bUsePointGravity = false;
    if (pxSourceTemplate->m_bUseParticleDynamics)
        bUseCollisionPlane = GetCollisionPlane(&xCollisionPosition, &xCollisionDirection);
    if (pxSourceTemplate->m_bPointGravity)
        bUsePointGravity = GetGravityPosition(&xGravityPosition);
    UpdateParticles(pxParticles, uNumParticles, pxSourceTemplate, bUseCollisionPlane, xCollisionPosition,
                    xCollisionDirection, bUsePointGravity, xGravityPosition, GetSizeScale(),
                    Asura_Timers::GetGameTimeSlice(), Asura_Timers::GetLocalScaledTime(), pxParticleTemplate);
}

void Asura_PFX_Effect::SetBoundingBox(const Asura_Bounding_Box &xBB)
{
    if (xBB == m_xBB && m_bBoundingBoxValid)
        return;
    m_xBB = xBB;
    m_fBoundingRadius = m_xBB.CalculateRadius();
    m_bModuleListValid = false;
    m_bBoundingBoxValid = true;
    m_uCameraFlagsFrameStamp = 0;
}

// Finds the modules the effect's box touches (no caller in this game; the linker removes it).
void Asura_PFX_Effect::UpdateModuleList()
{
    Asura_Module_System::s_xHandler.TestModuleTree(m_xBB, Asura_Module_System::VariableLengthCullingListCallback);
}

unsigned int Asura_PFX_Effect::GetCameraFlags(bool bFrustumTest)
{
    const unsigned int uFrameNumber = Asura_Timers::GetFrameNumber();

    if (m_uCameraFlagsFrameStamp != CurrentFrameNumber()) {
        if (!m_bBoundingBoxValid)
            return 0;

        if (uFrameNumber == m_uRestartFrameNumber) {
            m_uRestartFrameNumber = 0;
            m_bAbandonModuleList = false;
        }

        if (m_bAbandonModuleList) {
            m_bModuleListValid = false;
        } else if (!(m_usPFXFlags & 0x20) && !IsModuleListValid()) {
            Asura_Module_System::s_xHandler.SetLengthOfVariableLengthCullingList(16);
            Asura_Module_System::s_xHandler.TestModuleTree(m_xBB, Asura_Module_System::VariableLengthCullingListCallback);
            m_bModuleListValid = Asura_Module_System::s_xHandler.FillVariableLengthModuleList(m_ausModuleList);
            if (uFrameNumber == m_uPrevCalcFrameNumber + 1) {
                if (++m_uCalcInSuccession == 30) {
                    m_uCalcInSuccession = 0;
                    m_uRestartFrameNumber = uFrameNumber + 1200;
                    m_bAbandonModuleList = true;
                }
            }
            m_uPrevCalcFrameNumber = uFrameNumber;
        }

        unsigned char ucOldFlags = m_ucCameraFlagsIgnoringFrustum;
        m_ucCameraFlags = 0;
        m_ucCameraFlagsIgnoringFrustum = 0;

        for (int i = 0; i < Asura_Camera::GetNumberOfCameras(); ++i) {
            Asura_Camera::SetCameraIndex(i);
            bool bVisible;
            if (Asura_Camera::IsCameraActive() && (m_usPFXFlags & (1 << i))) {
                if (m_usPFXFlags & 0x20) {
                    bVisible = true;
                } else if (m_bModuleListValid) {
                    bVisible = false;
                    const unsigned char ucCameraBit = Asura_Camera::s_ucCameraIndexBitFlag;
                    for (int j = 0; j < 16; ++j) {
                        if (m_ausModuleList[j] == 0xffff)
                            break;
                        if (Asura_Module_System::s_xHandler.IsModuleVisible(m_ausModuleList[j], ucCameraBit)) {
                            bVisible = true;
                            break;
                        }
                    }
                } else if ((uFrameNumber & 7) == (m_uEffectID & 7)) {
                    bVisible = Asura_Module_System::s_xHandler.DoesBBIntersectVisibleModule(m_xBB, &m_iLastKnownModule[i]);
                } else {
                    bVisible = (ucOldFlags & (1 << i)) != 0;
                }

                if (bVisible) {
                    m_ucCameraFlagsIgnoringFrustum = m_ucCameraFlagsIgnoringFrustum | (1 << i);
                    Asura_Vector_3 xCentre = m_xBB.CalculateCentre();
                    if (m_usPFXFlags & 0x400)
                        xCentre += Asura_Camera::GetPosition();
                    if (Asura_Camera::IsSphereInFrustum(xCentre, m_fBoundingRadius))
                        m_ucCameraFlags = m_ucCameraFlags | (1 << i);
                }
            }
        }
        m_uCameraFlagsFrameStamp = uFrameNumber;
    }
    return bFrustumTest ? m_ucCameraFlags : m_ucCameraFlagsIgnoringFrustum;
}

void Asura_PFX_Effect::SetIgnoreModuleLinking(bool bIgnore)
{
    if (bIgnore) {
        m_usPFXFlags |= 0x20;
    } else {
        m_usPFXFlags = (unsigned short)(m_usPFXFlags & ~0x20);
    }
}

ASURA_PFX_RENDER_TYPE Asura_PFX_Effect::GetRenderType() const
{
    if (m_usPFXFlags & 0x10)
        return ASURA_PFX_RENDER_HUD;
    if (m_usPFXFlags & 0x400)
        return ASURA_PFX_RENDER_SKYBOX;
    if (m_usPFXFlags & 0x2000)
        return ASURA_PFX_RENDER_PROJECT;
    if (m_usPFXFlags & 0x4000)
        return ASURA_PFX_RENDER_WATER_DISTORTER;
    return ASURA_PFX_RENDER_NORMAL;
}

void Asura_PFX_Effect::SetSkyboxEffect(bool bSkybox)
{
    if (bSkybox) {
        m_usPFXFlags |= 0x400;
    } else {
        m_usPFXFlags = (unsigned short)(m_usPFXFlags & ~0x400);
    }
}

void Asura_PFX_Effect::SetWaterDistorterEffect(bool bWaterDistorter)
{
    if (bWaterDistorter) {
        m_usPFXFlags |= 0x4000;
    } else {
        m_usPFXFlags = (unsigned short)(m_usPFXFlags & ~0x4000);
    }
}
