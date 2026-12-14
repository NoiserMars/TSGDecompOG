// Beams: created from templates, moved and coloured over their lifetime, rendered glowing.
// SetTimesliceForBeam returns before searching for beam id 0.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Beam_System.h"
#include "Asura_Beam.h"
#include "Asura_RGBA.h"
#include "Asura_Message.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_Texture_Management.h"
#include "Asura_TiledTextureManagement.h"
#include "RVL_Mtx.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Beam Asura_Beam_System::s_axBeams[64];
Asura_Beam *Asura_Beam_System::s_apxBeamPtrs[64];
unsigned int Asura_Beam_System::s_uNumActiveBeams;
unsigned int Asura_Beam_System::s_uNextBeamID;
int Asura_Beam_System::s_iTiledTextureTextureID;

static inline int GetBeamIndex(unsigned int uID)
{
    if (!uID)
        return -1;
    for (unsigned int u = 0; u < Asura_Beam_System::s_uNumActiveBeams; u++) {
        if (Asura_Beam_System::s_apxBeamPtrs[u]->m_uID == uID)
            return u;
    }
    return -1;
}

// Whether a beam is too short to draw, and a lerp taking the start value first.
static inline bool IsBeamTooShort(const Asura_Vector_3 &xFar, const Asura_Vector_3 &xNear)
{
    return PSVECSquareDistance((const Vec *)&xFar, (const Vec *)&xNear) < 1e-6f;
}

static inline float BeamLerp(float fInitial, float fEnd, float fT)
{
    return fEnd + fT * (fInitial - fEnd);
}

void Asura_Beam_System::Initialise()
{
    s_iTiledTextureTextureID = Asura_Texture_Management::LoadAsuraFileUsingResetGroup("graphics\\beams.asrBE", 1)
                                   ? Asura_Texture_Management::GetLastAddedTexID()
                                   : -1;
    Reset();
    Platform_Initialise();
    Project_Initialise();
}

void Asura_Beam_System::Shutdown()
{
    Project_Shutdown();
    Platform_Shutdown();
    for (unsigned int u = 0; u < 64; u++) {
        s_axBeams[u].m_uID = 0;
        s_apxBeamPtrs[u] = &s_axBeams[u];
    }
    s_uNumActiveBeams = 0;
    s_uNextBeamID = 1;
}

void Asura_Beam_System::Reset()
{
    Project_Reset();
    for (unsigned int u = 0; u < 64; u++) {
        s_axBeams[u].m_uID = 0;
        s_apxBeamPtrs[u] = &s_axBeams[u];
    }
    s_uNumActiveBeams = 0;
    s_uNextBeamID = 1;
}

void Asura_Beam_System::SetupTemplates(Asura_Beam_Template *pxTemplates, unsigned int uCount)
{
    for (unsigned int u = 0; u < uCount; u++)
        pxTemplates[u].iTileHandle = Asura_TiledTextureManagement::GetHandleOfTile(pxTemplates[u].uTileHashID);
}

void Asura_Beam_System::DeallocateBeam(unsigned int uBeamID)
{
    if (!uBeamID)
        return;
    int iIndex = GetBeamIndex(uBeamID);
    if (iIndex == -1)
        return;
    s_uNumActiveBeams--;
    Asura_Beam *pxBeam = s_apxBeamPtrs[iIndex];
    s_apxBeamPtrs[iIndex] = s_apxBeamPtrs[s_uNumActiveBeams];
    s_apxBeamPtrs[s_uNumActiveBeams] = pxBeam;
}

void Asura_Beam_System::Render()
{
    if (s_uNumActiveBeams && Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_BEAMS]) {
        Platform_RenderStart();
        Platform_Render();
        Platform_RenderEnd();
    }
}

void Asura_Beam_System::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CREATE_BEAM: {
        const Asura_Msg_Create_Beam *pxData = (const Asura_Msg_Create_Beam *)pxMessage->m_pData;
        Asura_Beam *pxBeam = CreateBeam(pxData->m_xInitialNearPos, pxData->m_xInitialFarPos, pxData->m_xTemplate);
        if (pxBeam && pxData->m_fDecayRate > 0.0f)
            pxBeam->m_fDecayRate = pxData->m_fDecayRate;
        break;
    }
    }
}

Asura_Beam *Asura_Beam_System::CreateBeam(const Asura_Vector_3 &xInitialNearPos, const Asura_Vector_3 &xInitialFarPos,
                                          const Asura_Beam_Template &xTemplate)
{
    if (s_uNumActiveBeams >= 64)
        return 0;
    if (xTemplate.iTileHandle == -1)
        return 0;
    if (IsBeamTooShort(xInitialFarPos, xInitialNearPos))
        return 0;
    Asura_Beam *pxBeam = s_apxBeamPtrs[s_uNumActiveBeams++];
    pxBeam->m_xNearPosition = xInitialNearPos;
    pxBeam->m_xDirection = xInitialFarPos - xInitialNearPos;
    pxBeam->m_fLength = pxBeam->m_xDirection.Normalise();
    pxBeam->m_fNearRadiusScale = 1.0f;
    pxBeam->m_fFarRadiusScale = 1.0f;
    pxBeam->m_fSpeedScale = 1.0f;
    pxBeam->m_fNearAlphaScale = 1.0f;
    pxBeam->m_fFarAlphaScale = 1.0f;
    pxBeam->m_fLifeTime = 1.0f;
    pxBeam->m_fDecayRate = xTemplate.fDecayRate;
    pxBeam->m_fTimesliceOverride = -1.0f;
    pxBeam->m_eTranslucencyMode = ASURA_TRANSLUCENCY_GLOWING;
    pxBeam->m_pxTemplate = (Asura_Beam_Template *)&xTemplate;
    pxBeam->m_uID = s_uNextBeamID++;
    pxBeam->m_bInvisible = 0;
    pxBeam->m_bDontUpdateUntilRenderedOnce = 0;
    return pxBeam;
}

void Asura_Beam_System::Update()
{
    float fGameTimeslice = Asura_Timers::GetGameTimeSlice();
    for (unsigned int u = 0; u < s_uNumActiveBeams;) {
        Asura_Beam *pxBeam = s_apxBeamPtrs[u];
        if (pxBeam->m_bDontUpdateUntilRenderedOnce) {
            u++;
            continue;
        }
        float fTimeslice = fGameTimeslice;
        if (pxBeam->m_fTimesliceOverride >= 0.0f) {
            fTimeslice = pxBeam->m_fTimesliceOverride;
            pxBeam->m_fTimesliceOverride = -1.0f;
        }
        pxBeam->m_fLifeTime -= pxBeam->m_fDecayRate * fTimeslice;
        if (pxBeam->m_fLifeTime <= 0.0f) {
            s_uNumActiveBeams--;
            Asura_Beam *pxRemoved = s_apxBeamPtrs[u];
            s_apxBeamPtrs[u] = s_apxBeamPtrs[s_uNumActiveBeams];
            s_apxBeamPtrs[s_uNumActiveBeams] = pxRemoved;
            continue;
        }
        const Asura_Beam_Template *pxTemplate = pxBeam->m_pxTemplate;
        float fSpeedScale = pxBeam->m_fSpeedScale;
        float fNearMove = fSpeedScale * (fTimeslice * pxTemplate->fNearSpeed);
        float fFarMove = fSpeedScale * (fTimeslice * pxTemplate->fFarSpeed);
        pxBeam->m_xNearPosition += pxBeam->m_xDirection * fNearMove;
        pxBeam->m_fLength += fFarMove - fNearMove;
        u++;
    }
}

void Asura_Beam_System::SetTimesliceForBeam(unsigned int uBeamID, float fTimeslice)
{
    if (!uBeamID)
        return;
    Asura_Beam *pxBeam = GetBeamByID(uBeamID);
    if (pxBeam) {
        if (pxBeam->m_fTimesliceOverride < 0.0f)
            pxBeam->m_fTimesliceOverride = 0.0f;
        pxBeam->m_fTimesliceOverride += fTimeslice;
    }
}

Asura_Beam *Asura_Beam_System::GetBeamByID(unsigned int uBeamID)
{
    int iIndex = GetBeamIndex(uBeamID);
    if (iIndex == -1)
        return 0;
    return s_apxBeamPtrs[iIndex];
}

void Asura_Beam::CalcCurColours(Asura_RGBA *pxNear, Asura_RGBA *pxFar) const
{
    float fLifetime = m_fLifeTime;
    {
        const float *pfInitialNear = m_pxTemplate->xInitialNearColour.m_afChannels;
        const float *pfEndNear = m_pxTemplate->xEndNearColour.m_afChannels;
        for (unsigned int u = 0; u < 4; u++)
            (&pxNear->m_fR)[u] = BeamLerp(pfInitialNear[u], pfEndNear[u], fLifetime);
        pxNear->m_fA *= m_fNearAlphaScale;
    }
    {
        const float *pfInitialFar = m_pxTemplate->xInitialFarColour.m_afChannels;
        const float *pfEndFar = m_pxTemplate->xEndFarColour.m_afChannels;
        for (unsigned int u = 0; u < 4; u++)
            (&pxFar->m_fR)[u] = BeamLerp(pfInitialFar[u], pfEndFar[u], fLifetime);
        pxFar->m_fA *= m_fFarAlphaScale;
    }
}

Asura_Vector_3 Asura_Beam::CalcCurFarPos() const
{
    return m_xNearPosition + m_xDirection * m_fLength;
}

void Asura_Beam::CalcCurRadii(float *pfNear, float *pfFar) const
{
    float fCurRadius = BeamLerp(m_pxTemplate->fInitialRadius, m_pxTemplate->fEndRadius, m_fLifeTime);
    *pfNear = fCurRadius * m_fNearRadiusScale;
    *pfFar = fCurRadius * m_fFarRadiusScale;
}

void Asura_Beam::SetPositions(const Asura_Vector_3 &xNearPos, const Asura_Vector_3 &xFarPos)
{
    m_xNearPosition = xNearPos;
    m_xDirection = xFarPos - xNearPos;
    m_fLength = m_xDirection.Normalise();
}
