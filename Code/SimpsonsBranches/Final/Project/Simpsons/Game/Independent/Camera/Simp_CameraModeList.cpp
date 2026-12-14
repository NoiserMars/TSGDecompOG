// TSG camera mode list. Up to five camera modes, blended by weight.
// Hand of Buddha camera special case: swapping to/from it, or blending across the half-way weight, fades the
// player's camera in over 0.5 s; module linking is off while the current mode is the Hand of Buddha camera (Reset
// turns it back on). While either of the first two modes is the Hand of Buddha camera, the three interpolated
// getters return the dominant mode unblended (the current one if its weight is > 0.5 or there's no second mode).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_CameraModeList.h"
#include "Simp_GameCamera.h"
#include "Simp_CameraMode.h"            // Simp_CameraMode, Simp_CameraMode_DebugFlyCam, TYPE_HOB_CAM
#include "Simp_ClientEntity_Player.h"   // Asura_Entity::GetGuid through the client chain
#include "Simp_Game_Core.h"             // FadeIn, GetCameraIDFromGuid
#include "Asura_Module.h"               // Asura_Module_System::s_xHandler
#include "Asura_Timers.h"               // GetGameTimeSlice

Simp_CameraModeList::Simp_CameraModeList()
    : m_pxParent(0), m_iNumActiveBlendedModes(0)
{
    for (int i = 0; i < 5; i++) m_apxMode[i] = 0;
}

Simp_CameraModeList::~Simp_CameraModeList()
{
    Reset();
}

// Deletes every mode. Turns module linking back on if it's off.
void Simp_CameraModeList::Reset()
{
    for (int i = 0; i < 5; i++)
    {
        delete m_apxMode[i];
        m_apxMode[i] = 0;
    }
    m_iNumActiveBlendedModes = 0;
    if (!Asura_Module_System::s_xHandler.m_bUseModLinks)
        Asura_Module_System::s_xHandler.m_bUseModLinks = true;
}

// Deletes the blended modes, keeping the current one if asked.
void Simp_CameraModeList::ResetBlended(bool bKeepCurrent)
{
    for (int i = bKeepCurrent != false; i < 4; i++)
    {
        delete m_apxMode[i];
        m_apxMode[i] = 0;
    }
    m_iNumActiveBlendedModes = 0;
    if (m_apxMode[0])
    {
        m_iNumActiveBlendedModes = 1;
        m_apxMode[0]->m_fInterpolationWeight = 1.0f;
    }
}

void Simp_CameraModeList::Update()
{
    for (int i = 0; i < 5; i++)
    {
        if (m_apxMode[i])
        {
            m_apxMode[i]->UpdateTargetPosOrient();
            m_apxMode[i]->Update();
        }
    }
}

void Simp_CameraModeList::ToggleDebugFlyCam()
{
    if (m_apxMode[4])
    {
        delete m_apxMode[4];
        m_apxMode[4] = 0;
    }
    else
    {
        m_apxMode[4] = new Simp_CameraMode_DebugFlyCam(*m_pxParent);
    }
}

// While blending, swaps the given camera volume's blended mode back to current. Returns whether it found one.
bool Simp_CameraModeList::TrySwapModes(const unsigned int uMode, const bool bBlend)
{
    Simp_CameraMode *pxCurrent = m_apxMode[0];
    if (bBlend && m_iNumActiveBlendedModes > 1 && pxCurrent)
    {
        for (int i = 1; i < m_iNumActiveBlendedModes; i++)
        {
            Simp_CameraMode *pxPrevious = m_apxMode[i];
            if (pxPrevious && uMode == pxPrevious->GetCameraVolumeGuid())
            {
                m_apxMode[0] = pxPrevious;
                m_apxMode[i] = pxCurrent;
                if (pxPrevious->GetType() == TYPE_HOB_CAM ||
                    (pxCurrent && pxCurrent->GetType() == TYPE_HOB_CAM))
                {
                    Simp_Game_Core::FadeIn(Simp_Game_Core::GetCameraIDFromGuid(m_pxParent->m_xPlayer->GetGuid()), 0.5f);
                    bool bHandOfBuddhaCam = pxPrevious && pxPrevious->GetType() == TYPE_HOB_CAM;
                    Asura_Module_System::s_xHandler.m_bUseModLinks = !bHandOfBuddhaCam;
                }
                return true;
            }
        }
    }
    return false;
}

// Adds a mode, blending onto a non-empty list if asked.
// NOTE: the inner pxMode shadows the parameter, as in the original.
void Simp_CameraModeList::AddNewMode(Simp_CameraMode *pxMode, const bool bBlend)
{
    if (!pxMode)
        return;
    if (!bBlend || m_iNumActiveBlendedModes == 0)
    {
        ResetBlended(false);
        m_apxMode[0] = pxMode;
        m_iNumActiveBlendedModes++;
        return;
    }
    float fWeight = 0.0f;
    if (m_iNumActiveBlendedModes >= 4)
    {
        Simp_CameraMode *pxMode = m_apxMode[3];
        if (pxMode) fWeight = pxMode->m_fInterpolationWeight;
        delete pxMode;
        m_apxMode[3] = 0;
        m_iNumActiveBlendedModes = 3;
    }
    for (int i = 3; i > 0; i--) m_apxMode[i] = m_apxMode[i - 1];
    m_apxMode[0] = pxMode;
    pxMode->m_fInterpolationWeight = fWeight;
    m_iNumActiveBlendedModes++;
}

// Steps the blend weight by the game time step.
void Simp_CameraModeList::UpdateInterpolation(const float fTime)
{
    Simp_CameraMode *pxCurrent = m_apxMode[0];
    if (!pxCurrent)
        return;
    float fOldWeight = pxCurrent->m_fInterpolationWeight;
    if (fOldWeight < 1.0f)
    {
        float fDelta = Asura_Timers::GetGameTimeSlice() / fTime;
        float fNewWeight = fOldWeight + fDelta;
        if ((pxCurrent && pxCurrent->GetType() == TYPE_HOB_CAM) ||
            (m_apxMode[1] && m_apxMode[1]->GetType() == TYPE_HOB_CAM))
        {
            if (fNewWeight >= 0.5f && fOldWeight < 0.5f)
            {
                Simp_Game_Core::FadeIn(Simp_Game_Core::GetCameraIDFromGuid(m_pxParent->m_xPlayer->GetGuid()), 0.5f);
                bool bHandOfBuddhaCam = m_apxMode[0] && m_apxMode[0]->GetType() == TYPE_HOB_CAM;
                Asura_Module_System::s_xHandler.m_bUseModLinks = !bHandOfBuddhaCam;
            }
        }
        if (fNewWeight >= 1.0f)
        {
            ResetBlended(true);
        }
        else
        {
            float fFactor = (1.0f - fNewWeight) / (1.0f - fOldWeight);
            for (int i = 1; i < 4; i++)
            {
                if (m_apxMode[i])
                {
                    float fWeight = fFactor * m_apxMode[i]->m_fInterpolationWeight;
                    m_apxMode[i]->m_fInterpolationWeight = fWeight;
                }
            }
            pxCurrent->m_fInterpolationWeight = fNewWeight;
        }
    }
}

// Blended camera position.
void Simp_CameraModeList::GetInterpolatedPosition(Asura_Vector_3 &xPosition) const
{
    xPosition.Zero();
    if ((m_apxMode[0] && m_apxMode[0]->GetType() == TYPE_HOB_CAM) ||
        (m_apxMode[1] && m_apxMode[1]->GetType() == TYPE_HOB_CAM))
    {
        if (m_apxMode[0]->m_fInterpolationWeight > 0.5f || !m_apxMode[1])
            xPosition = m_apxMode[0]->m_xCameraPosition;
        else
            xPosition = m_apxMode[1]->m_xCameraPosition;
        return;
    }
    for (int i = 0; i < 4; i++)
    {
        if (m_apxMode[i])
            xPosition += m_apxMode[i]->m_xCameraPosition * m_apxMode[i]->m_fInterpolationWeight;
    }
}

// Blended look-at point (target position + target offset).
// NOTE: fTotalWeight is accumulated and never read, as in the original.
void Simp_CameraModeList::GetInterpolatedLookAtPosition(Asura_Vector_3 &xPosition) const
{
    xPosition.Zero();
    float fTotalWeight = 0.0f;
    if ((m_apxMode[0] && m_apxMode[0]->GetType() == TYPE_HOB_CAM) ||
        (m_apxMode[1] && m_apxMode[1]->GetType() == TYPE_HOB_CAM))
    {
        if (m_apxMode[0]->m_fInterpolationWeight > 0.5f || !m_apxMode[1])
            xPosition = m_apxMode[0]->m_xTargetPosition + m_apxMode[0]->m_xTargetOffset;
        else
            xPosition = m_apxMode[1]->m_xTargetPosition + m_apxMode[1]->m_xTargetOffset;
        return;
    }
    for (int i = 0; i < 4; i++)
    {
        if (m_apxMode[i])
        {
            float fWeight = m_apxMode[i]->m_fInterpolationWeight;
            fTotalWeight += fWeight;
            xPosition += (m_apxMode[i]->m_xTargetPosition + m_apxMode[i]->m_xTargetOffset) * fWeight;
        }
    }
}

// Blended field of view.
void Simp_CameraModeList::GetInterpolatedFOV(float &fFOV, bool &bForceFOV) const
{
    fFOV = 0.0f;
    bForceFOV = false;
    if ((m_apxMode[0] && m_apxMode[0]->GetType() == TYPE_HOB_CAM) ||
        (m_apxMode[1] && m_apxMode[1]->GetType() == TYPE_HOB_CAM))
    {
        if (m_apxMode[0]->m_fInterpolationWeight > 0.5f || !m_apxMode[1])
            fFOV = m_apxMode[0]->GetFOV();
        else
            fFOV = m_apxMode[1]->GetFOV();
        return;
    }
    float fCurrentFOV = m_apxMode[0] ? m_apxMode[0]->GetFOV() : 0.0f;
    for (int i = 0; i < 4; i++)
    {
        Simp_CameraMode *pxMode = m_apxMode[i];
        if (pxMode)
        {
            float fThisFOV = pxMode->GetFOV();
            float fWeight = pxMode->m_fInterpolationWeight;
            fFOV += fThisFOV * fWeight;
            if (fThisFOV != fCurrentFOV && fWeight > 0.0f)
                bForceFOV = true;
        }
    }
}
