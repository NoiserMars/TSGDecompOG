// Particle system. Effect handler holds every live effect, found by ID through a randomised tree. Updates and renders
// each render pass's effects; heat-haze sources; queue of particle draws sorted by template.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_HashTree.h"
#include "Asura_RandTree.h"
#include "Asura_RGBA.h"
#include "Asura_Render.h"
#include "Asura_PFX_Effect.h"
#include "Asura_PFX_Source.h"
#include "Asura_PFX_Templates.h"
#include "Asura_PFX_Classes.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Queued draw: a source's particles, count, light colour, the effect drawing them, and the next command for the same
// template.
class Asura_PFX_QueuedRenderCommand {
public:
    const Asura_PFX_Particle *m_pxParticles;            // 0x00
    unsigned int m_uNumParticles;                       // 0x04
    Asura_RGBA m_xLightColour;                          // 0x08
    Asura_PFX_Effect *m_pxEffect;                       // 0x18
    Asura_PFX_QueuedRenderCommand *m_pxNext;            // 0x1C
};

inline void Asura_PFX_Handler::Reset()
{
    m_xEffectTree.Reset();
    m_uNumHeatHazeSources = 0;
}

inline void Asura_PFX_Handler::ClearAllEffects()
{
    while (m_uNumEffects) {
        m_uNumEffects--;
        delete m_ppxEffects[m_uNumEffects];
        m_ppxEffects[m_uNumEffects] = 0;
    }
    Reset();
}

Asura_PFX_Handler::Asura_PFX_Handler()
{
    m_uNumEffects = 0;
    m_ppxEffects = new Asura_PFX_Effect *[1024];
    Reset();
}

inline void Asura_PFX_Handler::Update()
{
    for (unsigned int uEffect = 0; uEffect < m_uNumEffects; uEffect++) {
        if (m_ppxEffects[uEffect]->m_eState <= ASURA_PFX_EFFECT_STOPPING)
            m_ppxEffects[uEffect]->Update();
    }
}

inline bool Asura_PFX_Handler::AddHeatHazeSource(Asura_PFX_Source *pxHeatHazeSource)
{
    if (Asura_PFX_System::s_bIsRenderingHeatHazeSources)
        return false;
    if (m_uNumHeatHazeSources < 16) {
        m_apxHeatHazeSources[m_uNumHeatHazeSources] = pxHeatHazeSource;
        m_uNumHeatHazeSources++;
    }
    return true;
}

inline void Asura_PFX_Handler::RenderHeatHaze()
{
    Asura_PFX_System::s_bIsRenderingHeatHazeSources = true;
    if (m_uNumHeatHazeSources) {
        Asura_PFX_System::Platform_BeginRender();
        for (unsigned int u = 0; u < m_uNumHeatHazeSources; u++)
            m_apxHeatHazeSources[u]->Render(false);
        Asura_PFX_System::FlushQueue();
        Asura_PFX_System::Platform_EndRender();
    }
    m_uNumHeatHazeSources = 0;
    Asura_PFX_System::s_bIsRenderingHeatHazeSources = false;
}

Asura_PFX_Handler Asura_PFX_System::s_xHandler;
unsigned int Asura_PFX_System::s_uNextEffectID;
Asura_HashTree Asura_PFX_System::s_xParticleTempTree;
Asura_HashTree Asura_PFX_System::s_xSourceTempTree;
Asura_HashTree Asura_PFX_System::s_xEffectTempTree;
Asura_PFX_Particle_Template **Asura_PFX_System::s_ppxParticleTempStorage;
Asura_PFX_Source_Template **Asura_PFX_System::s_ppxSourceTempStorage;
Asura_PFX_Effect_Template **Asura_PFX_System::s_ppxEffectTempStorage;
Asura_PFX_Particle_Template **Asura_PFX_System::s_ppxParticleTempStorageSorted;
unsigned int Asura_PFX_System::s_uFirstSortedTranslucentTemp;
unsigned int Asura_PFX_System::s_uNumParticleTemps;
unsigned int Asura_PFX_System::s_uNumSourceTemps;
unsigned int Asura_PFX_System::s_uNumEffectTemps;
bool Asura_PFX_System::s_bIsRenderingHeatHazeSources;
ASURA_PFX_RENDER_TYPE Asura_PFX_System::s_eCurrentRenderType = ASURA_PFX_RENDER_TYPE_INVALID;
unsigned int Asura_PFX_System::s_uNumPFXSounds;
int Asura_PFX_System::s_iNumRenderQueueEntries;
Asura_PFX_QueuedRenderCommand *Asura_PFX_System::s_pxRenderQueue;

Asura_PFX_Handler::~Asura_PFX_Handler()
{
    ClearAllEffects();
    delete[] m_ppxEffects;
}

void Asura_PFX_Handler::Render(ASURA_PFX_RENDER_TYPE eRenderType)
{
    Asura_PFX_System::s_eCurrentRenderType = eRenderType;
    Asura_PFX_System::Platform_BeginRender();
    unsigned int uEffect = 0;
    while (uEffect < m_uNumEffects) {
        if (m_ppxEffects[uEffect]->GetRenderType() == eRenderType) {
            if (m_ppxEffects[uEffect]->m_eState == ASURA_PFX_EFFECT_DESTROYED) {
                int iIndex;
                m_xEffectTree.DeleteNodeByKey(m_ppxEffects[uEffect]->m_uEffectID, iIndex);
                delete m_ppxEffects[uEffect];
                m_uNumEffects--;
                m_ppxEffects[uEffect] = m_ppxEffects[m_uNumEffects];
                m_ppxEffects[m_uNumEffects] = 0;
                continue;
            }
            m_ppxEffects[uEffect]->Render();
        }
        uEffect++;
    }
    Asura_PFX_System::FlushQueue();
    Asura_PFX_System::Platform_EndRender();
    Asura_PFX_System::RenderHeatHaze();
    Asura_PFX_System::s_eCurrentRenderType = ASURA_PFX_RENDER_TYPE_INVALID;
}

Asura_PFX_Effect *Asura_PFX_Handler::GetEffect(unsigned int uEffectID)
{
    if (!uEffectID)
        return 0;
    int iIndex = m_xEffectTree.FindNodeIndexByKey(uEffectID);
    if (iIndex >= 0)
        return m_ppxEffects[iIndex];
    return 0;
}

Asura_PFX_Entity_Effect *Asura_PFX_Handler::GetEntityEffect(unsigned int uEffectID)
{
    if (!uEffectID)
        return 0;
    int iIndex = m_xEffectTree.FindNodeIndexByKey(uEffectID);
    if (iIndex >= 0) {
        Asura_PFX_Effect *pxEffect = m_ppxEffects[iIndex];
        if (pxEffect->IsEntityEffect())
            return static_cast<Asura_PFX_Entity_Effect *>(pxEffect);
    }
    return 0;
}

bool Asura_PFX_Handler::StopEntityEffect(unsigned int uEffectID, bool bImmediate)
{
    Asura_PFX_Entity_Effect *pxEffect = GetEntityEffect(uEffectID);
    if (pxEffect) {
        pxEffect->Stop(bImmediate);
        return true;
    }
    return false;
}

void Asura_PFX_Handler::DestroyEffect(unsigned int &uEffectID)
{
    Asura_PFX_Effect *pxEffect = GetEffect(uEffectID);
    if (pxEffect)
        pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
    uEffectID = 0;
}

void Asura_PFX_Handler::RegisterEffect(Asura_PFX_Effect *pxEffect, unsigned int uEffectID)
{
    pxEffect->m_uEffectID = uEffectID;
    int iIndex;
    m_xEffectTree.InsertKey(uEffectID, iIndex);
    m_ppxEffects[iIndex] = pxEffect;
    m_uNumEffects++;
}

void Asura_PFX_System::Initialise()
{
    s_uNextEffectID = 1;
    s_bIsRenderingHeatHazeSources = false;
    s_uNumParticleTemps = 0;
    s_uNumSourceTemps = 0;
    s_uNumEffectTemps = 0;
    s_ppxParticleTempStorage = new Asura_PFX_Particle_Template *[1024];
    s_ppxSourceTempStorage = new Asura_PFX_Source_Template *[1024];
    s_ppxEffectTempStorage = new Asura_PFX_Effect_Template *[512];
    s_ppxParticleTempStorageSorted = new Asura_PFX_Particle_Template *[1024];
    s_xParticleTempTree.Reset();
    s_xSourceTempTree.Reset();
    s_xEffectTempTree.Reset();
    s_pxRenderQueue = new Asura_PFX_QueuedRenderCommand[128];
    s_iNumRenderQueueEntries = 0;
    Platform_Initialise();
}

void Asura_PFX_System::Shutdown()
{
    Platform_Shutdown();
    ClearAllEffects();
    Asura_PFX_Handler &xHandler = s_xHandler;
    xHandler.ClearAllEffects();
    ClearAllTemplates();
    delete[] s_ppxParticleTempStorage;
    delete[] s_ppxSourceTempStorage;
    delete[] s_ppxEffectTempStorage;
    delete[] s_ppxParticleTempStorageSorted;
    delete[] s_pxRenderQueue;
}

void Asura_PFX_System::Reset()
{
    Platform_Reset();
    Asura_PFX_Handler &xHandler = s_xHandler;
    xHandler.ClearAllEffects();
    ClearAllTemplates();
}

void Asura_PFX_System::Update()
{
    s_uNumPFXSounds = 0;
    s_xHandler.Update();
}

void Asura_PFX_System::Render(ASURA_PFX_RENDER_TYPE eRenderType)
{
    if (Asura_Render::IsSystemEnabled(ASURA_RENDER_SYSTEM_PFX))
        s_xHandler.Render(eRenderType);
}

void Asura_PFX_System::ClearAllEffects()
{
    s_bIsRenderingHeatHazeSources = false;
    s_xHandler.ClearAllEffects();
}

bool Asura_PFX_System::CanCreateEffect()
{
    return s_xHandler.CanCreateEffect();
}

bool Asura_PFX_System::AddHeatHazeSource(Asura_PFX_Source *pxHeatHazeSource)
{
    if (!Platform_SupportsHeatHaze())
        return true;
    return s_xHandler.AddHeatHazeSource(pxHeatHazeSource);
}

void Asura_PFX_System::RenderHeatHaze()
{
    s_xHandler.RenderHeatHaze();
}

void Asura_PFX_System::QueueParticles(Asura_PFX_Particle_Template *pxParticleTemp, const Asura_PFX_Particle *pxParticles,
                                      unsigned int uNumParticles, const Asura_RGBA &xLightColour,
                                      Asura_PFX_Effect *pxEffect, void *pPlatformRenderData)
{
    if (s_iNumRenderQueueEntries == 128)
        FlushQueue();
    Asura_PFX_QueuedRenderCommand *pxQRC = &s_pxRenderQueue[s_iNumRenderQueueEntries++];
    pxQRC->m_pxNext = pxParticleTemp->m_pxRenderCommand;
    pxParticleTemp->m_pxRenderCommand = pxQRC;
    pxQRC->m_pxParticles = pxParticles;
    pxQRC->m_uNumParticles = uNumParticles;
    pxQRC->m_xLightColour = xLightColour;
    pxQRC->m_pxEffect = pxEffect;
}

void Asura_PFX_System::FlushQueue()
{
    if (s_iNumRenderQueueEntries) {
        for (unsigned int uParticles = 0; uParticles < s_uNumParticleTemps; uParticles++) {
            Asura_PFX_Particle_Template *pxParticleTemp = s_ppxParticleTempStorageSorted[uParticles];
            if (pxParticleTemp && pxParticleTemp->m_pxRenderCommand) {
                for (Asura_PFX_QueuedRenderCommand *pxQRC = pxParticleTemp->m_pxRenderCommand; pxQRC;
                     pxQRC = pxQRC->m_pxNext)
                    pxQRC->m_pxEffect->RenderParticles(pxQRC->m_pxParticles, pxQRC->m_uNumParticles, pxParticleTemp,
                                                       pxQRC->m_xLightColour, 0);
                pxParticleTemp->m_pxRenderCommand = 0;
            }
        }
        s_iNumRenderQueueEntries = 0;
    }
}

const char *Asura_PFX_System::GetParticleTextureName()
{
    return "\\specialfx\\partclfx.tga";
}
